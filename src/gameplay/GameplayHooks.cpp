#ifdef GDER_GEODE_BUILD
#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include "gder/Core.hpp"
#include "gder/Classic.hpp"
#include "gder/Platformer.hpp"
#include "gder/UI.hpp"
#include "gder/Utils.hpp"
#include <algorithm>

using namespace geode::prelude;

namespace {
gder::ui::HudOverlayNode* g_activeHud = nullptr;
} // namespace

class $modify(GderBaseGameLayer, GJBaseGameLayer) {
    void update(float dt) {
        float effectiveDt = dt;
        if (typeinfo_cast<PlayLayer*>(this) != nullptr) {
            gder::core::GderEngine::instance().withActiveProfile([&](const gder::GderProfile& prof) {
                if (prof.gameplay.speedhackEnabled && prof.gameplay.gameSpeed > 0.05f) {
                    effectiveDt = dt * std::clamp(prof.gameplay.gameSpeed, 0.1f, 5.0f);
                }
            });
        }
        GJBaseGameLayer::update(effectiveDt);
    }
};

class $modify(GderPlayLayer, PlayLayer) {
    struct Fields {
        bool isPlatformer = false;
        double runTimeAccum = 0.0;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        m_fields->isPlatformer = level && level->isPlatformer();

        auto* hud = gder::ui::HudOverlayNode::create();
        this->addChild(hud, 100);
        g_activeHud = hud;

        gder::core::GderEngine::instance().withActiveProfile([&](gder::GderProfile& prof) {
            if (m_fields->isPlatformer) {
                gder::platformer::PlatformerProgressTracker::recordAttempt(
                    prof, level ? level->m_levelID.value() : 0, level ? level->m_levelName : "Level");
                gder::core::GderEngine::instance().autosaveWorker().setInterval(prof.gameplay.platformerAutosave);
                gder::core::GderEngine::instance().autosaveWorker().resetTimer();
            }

            if (prof.gameplay.hideBackground && m_background) m_background->setVisible(false);
            if (prof.gameplay.hideGround && m_groundLayer) m_groundLayer->setVisible(false);
            if (prof.gameplay.hideAttemptText && m_attemptLabel) m_attemptLabel->setVisible(false);
        });

        return true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        m_fields->runTimeAccum += dt;

        if (m_fields->isPlatformer && !m_isPaused) {
            gder::AutosaveInterval interval = gder::AutosaveInterval::Sec30;
            gder::core::GderEngine::instance().withActiveProfile([&](const gder::GderProfile& prof) {
                interval = prof.gameplay.platformerAutosave;
            });
            auto& worker = gder::core::GderEngine::instance().autosaveWorker();
            worker.setInterval(interval);
            if (worker.shouldTriggerPeriodic(dt)) {
                auto snap = gder::ui::captureCurrentPlayLayerSlot(this, 1, "Autosave");
                worker.enqueueSnapshot(std::move(snap), false);
                if (g_activeHud) g_activeHud->showAutosaveToast("Platformer Autosaved");
            }
        }
    }

    CheckpointObject* markCheckpoint() {
        auto* cpObj = PlayLayer::markCheckpoint();
        if (m_fields->isPlatformer && this->m_level) {
            auto snap = gder::ui::captureCurrentPlayLayerSlot(this, 1, "Checkpoint Autosave");
            gder::core::GderEngine::instance().enqueuePlatformerAutosave(snap, true);

            gder::PlatformerCheckpointData cpData;
            cpData.createdAtEpoch = gder::utils::currentEpochSeconds();
            cpData.elapsedSeconds = this->m_timePlayed;
            cpData.progressPercent = this->getCurrentPercent();
            cpData.attemptsAtCreation = static_cast<uint32_t>(this->m_attempts);
            cpData.player1 = snap.player1;
            cpData.camera = snap.camera;
            cpData.itemCounters = snap.itemCounters;

            gder::core::GderEngine::instance().withActiveProfile([&](gder::GderProfile& prof) {
                gder::platformer::PlatformerCheckpointService::addCheckpoint(
                    prof, this->m_level->m_levelID.value(), this->m_level->m_levelName, cpData);
            });
        } else if (this->m_level && this->m_isPracticeMode && this->m_player1) {
            gder::ClassicCheckpointData ccp;
            ccp.percent = this->getCurrentPercent();
            ccp.posX = this->m_player1->getPositionX();
            ccp.posY = this->m_player1->getPositionY();
            ccp.velY = this->m_player1->m_yVelocity;
            ccp.gravityFlipped = this->m_player1->m_isUpsideDown;
            gder::core::GderEngine::instance().withActiveProfile([&](gder::GderProfile& prof) {
                gder::classic::ClassicSaveService::addPracticeCheckpoint(
                    prof, this->m_level->m_levelID.value(), this->m_level->m_levelName, ccp);
            });
        }
        return cpObj;
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        if (!this->m_level) return;
        gder::core::GderEngine::instance().withActiveProfile([&](gder::GderProfile& prof) {
            if (m_fields->isPlatformer) {
                gder::platformer::PlatformerProgressTracker::recordRunProgress(
                    prof, this->m_level->m_levelID.value(), this->m_level->m_levelName,
                    100.0f, this->m_timePlayed, true);
            } else {
                gder::classic::ClassicSaveService::recordAttempt(
                    prof, this->m_level->m_levelID.value(), this->m_level->m_levelName,
                    100.0f, this->m_isPracticeMode, m_fields->runTimeAccum);
            }
        });
        std::string err;
        gder::core::GderEngine::instance().flushSave(err);
    }

    void onQuit() {
        g_activeHud = nullptr;
        PlayLayer::onQuit();
    }
};

class $modify(GderPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto* rightMenu = this->getChildByID("right-button-menu");
        if (!rightMenu) return;

        auto gderBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("GDER", "goldFont.fnt", "GJ_button_02.png", 0.55f),
            this, menu_selector(GderPauseLayer::onOpenGder));
        rightMenu->addChild(gderBtn);

        if (auto* pl = PlayLayer::get(); pl && pl->m_level && pl->m_level->isPlatformer()) {
            auto saveBtn = CCMenuItemSpriteExtra::create(
                ButtonSprite::create("Save Slot", "goldFont.fnt", "GJ_button_01.png", 0.5f),
                this, menu_selector(GderPauseLayer::onQuickSavePlatformer));
            rightMenu->addChild(saveBtn);

            auto contBtn = CCMenuItemSpriteExtra::create(
                ButtonSprite::create("Load Slot", "goldFont.fnt", "GJ_button_04.png", 0.5f),
                this, menu_selector(GderPauseLayer::onOpenContinuePlatformer));
            rightMenu->addChild(contBtn);
        }

        rightMenu->updateLayout();
    }

    void onOpenGder(CCObject*) {
        if (auto* p = gder::ui::GderMainPopup::create()) p->show();
    }

    void onQuickSavePlatformer(CCObject*) {
        auto* pl = PlayLayer::get();
        if (!pl) return;
        auto snap = gder::ui::captureCurrentPlayLayerSlot(pl, 1, "Manual Slot 1");
        gder::core::GderEngine::instance().withActiveProfile([&](gder::GderProfile& prof) {
            gder::platformer::PlatformerSaveService::saveToSlot(prof, snap, 1, true);
        });
        std::string err;
        bool ok = gder::core::GderEngine::instance().flushSave(err);
        FLAlertLayer::create(ok ? "Platformer Saved" : "Save Error",
            ok ? "Saved current Platformer state into local.save (Slot 1)." : err, "OK")->show();
    }

    void onOpenContinuePlatformer(CCObject*) {
        if (auto* p = gder::ui::ContinuePlatformerPopup::create()) p->show();
    }
};
#endif // GDER_GEODE_BUILD
