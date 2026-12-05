#ifdef GDER_GEODE_BUILD
#include "gder/UI.hpp"
#include "gder/Utils.hpp"

using namespace geode::prelude;

namespace gder::ui {

PlatformerSaveSlot captureCurrentPlayLayerSlot(PlayLayer* pl, uint32_t slotIndex, std::string_view slotName) {
    PlatformerSaveSlot slot;
    slot.slotIndex = slotIndex;
    slot.slotName = std::string(slotName);
    slot.saveFormatVersion = kCurrentSaveFormatVersion;
    slot.gameVersion = std::string(kTargetGdVersion);
    slot.savedAtEpoch = utils::currentEpochSeconds();

    if (!pl || !pl->m_level) return slot;
    auto* lvl = pl->m_level;
    slot.levelId = lvl->m_levelID.value();
    slot.levelName = lvl->m_levelName;
    slot.levelCreator = lvl->m_creatorName;
    slot.levelDataHash = utils::computeLevelDataHash(lvl->m_levelString, slot.levelId, lvl->m_levelVersion);
    slot.elapsedSeconds = pl->m_timePlayed;
    slot.attempts = static_cast<uint32_t>(pl->m_attempts);
    slot.progressPercent = pl->getCurrentPercent();

    if (auto* p1 = pl->m_player1) {
        slot.player1.posX = p1->getPositionX();
        slot.player1.posY = p1->getPositionY();
        slot.player1.velX = p1->m_xVelocityRelated;
        slot.player1.velY = p1->m_yVelocity;
        slot.player1.platformerXVelocity = p1->m_platformerXVelocity;
        slot.player1.rotation = p1->getRotation();
        slot.player1.scale = p1->m_vehicleSize;
        slot.player1.speedMultiplier = p1->m_playerSpeed;
        slot.player1.isPlatformer = p1->m_isPlatformer;
        slot.player1.gravityFlipped = p1->m_isUpsideDown;
        slot.player1.isMini = (p1->m_vehicleSize < 0.8f);
        slot.player1.isDual = pl->m_gameState.m_isDualMode;
        slot.player1.isUpsideDown = p1->m_isUpsideDown;
        slot.player1.isDead = p1->m_isDead;
        slot.player1.onGround = p1->m_isOnGround;
        if (p1->m_isShip) slot.player1.form = PlayerForm::Ship;
        else if (p1->m_isBall) slot.player1.form = PlayerForm::Ball;
        else if (p1->m_isBird) slot.player1.form = PlayerForm::Ufo;
        else if (p1->m_isDart) slot.player1.form = PlayerForm::Wave;
        else if (p1->m_isRobot) slot.player1.form = PlayerForm::Robot;
        else if (p1->m_isSpider) slot.player1.form = PlayerForm::Spider;
        else if (p1->m_isSwing) slot.player1.form = PlayerForm::Swing;
        else slot.player1.form = PlayerForm::Cube;
    }

    if (auto* p2 = pl->m_player2; p2 && pl->m_gameState.m_isDualMode) {
        slot.hasPlayer2 = true;
        slot.player2.posX = p2->getPositionX();
        slot.player2.posY = p2->getPositionY();
        slot.player2.velX = p2->m_xVelocityRelated;
        slot.player2.velY = p2->m_yVelocity;
        slot.player2.platformerXVelocity = p2->m_platformerXVelocity;
        slot.player2.rotation = p2->getRotation();
        slot.player2.isPlatformer = p2->m_isPlatformer;
        slot.player2.gravityFlipped = p2->m_isUpsideDown;
    }

    slot.camera.x = pl->m_gameState.m_cameraPosition.x;
    slot.camera.y = pl->m_gameState.m_cameraPosition.y;
    slot.camera.zoom = pl->m_gameState.m_cameraZoom;
    slot.camera.offsetX = pl->m_gameState.m_cameraOffset.x;
    slot.camera.offsetY = pl->m_gameState.m_cameraOffset.y;

    // Capture item/pickup counters exposed by GJEffectManager
    if (auto* eff = pl->m_effectManager) {
        for (const auto& [itemId, count] : eff->m_itemCountMap) {
            slot.itemCounters.push_back({itemId, count});
        }
    }

    // Honest limitation markers
    slot.dynamicSpawnTriggersPartiallyRestored = true;
    slot.arbitraryShaderUniformsRestored = false;
    return slot;
}

bool applyPlatformerSlotToPlayLayer(PlayLayer* pl, const PlatformerSaveSlot& slot, std::string& outNotice) {
    if (!pl || !pl->m_level || !pl->m_player1) {
        outNotice = "PlayLayer is not active";
        return false;
    }

    const std::string curHash = utils::computeLevelDataHash(
        pl->m_level->m_levelString,
        pl->m_level->m_levelID.value(),
        pl->m_level->m_levelVersion
    );

    auto compat = platformer::PlatformerSaveService::checkCompatibility(
        slot,
        pl->m_level->m_levelID.value(),
        curHash,
        std::string(kTargetGdVersion),
        {}
    );

    if (!compat.safeToLoad) {
        outNotice = "Blocked incompatible save: " + compat.summary;
        return false;
    }

    auto applyPlayer = [](PlayerObject* p, const PlayerPhysicsSnapshot& snap) {
        if (!p) return;
        p->setPosition({static_cast<float>(snap.posX), static_cast<float>(snap.posY)});
        p->m_yVelocity = snap.velY;
        p->m_platformerXVelocity = snap.platformerXVelocity;
        p->setRotation(snap.rotation);
        p->togglePlatformerMode(snap.isPlatformer);
        p->flipGravity(snap.gravityFlipped, true);
        p->togglePlayerScale(snap.isMini, true);
        p->toggleFlyMode(snap.form == PlayerForm::Ship, true);
        p->toggleRollMode(snap.form == PlayerForm::Ball, true);
        p->toggleBirdMode(snap.form == PlayerForm::Ufo, true);
        p->toggleDartMode(snap.form == PlayerForm::Wave, true);
        p->toggleRobotMode(snap.form == PlayerForm::Robot, true);
        p->toggleSpiderMode(snap.form == PlayerForm::Spider, true);
        p->toggleSwingMode(snap.form == PlayerForm::Swing, true);
    };

    applyPlayer(pl->m_player1, slot.player1);
    if (slot.hasPlayer2 && pl->m_player2) {
        pl->toggleDualMode(nullptr, true, pl->m_player1, false);
        applyPlayer(pl->m_player2, slot.player2);
    }

    if (auto* eff = pl->m_effectManager) {
        for (const auto& entry : slot.itemCounters) {
            eff->updateCountForItem(entry.itemId, entry.value);
        }
    }

    pl->m_gameState.m_cameraPosition = cocos2d::CCPoint{slot.camera.x, slot.camera.y};
    pl->m_gameState.m_cameraZoom = slot.camera.zoom;
    pl->m_timePlayed = slot.elapsedSeconds;

    outNotice = "Loaded Platformer slot '" + slot.slotName + "' (" +
        std::to_string(static_cast<int>(slot.progressPercent)) + "%)";
    return true;
}

ContinuePlatformerPopup* ContinuePlatformerPopup::create() {
    auto ret = new ContinuePlatformerPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool ContinuePlatformerPopup::init() {
    if (!Popup::init(420.f, 260.f)) return false;
    this->setTitle("CONTINUE PLATFORMER");

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu, 4);

    m_slotRefs.clear();
    float y = 200.f;
    core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
        for (const auto& lvl : p.platformerLevels) {
            for (const auto& slot : lvl.slots) {
                if (y < 70.f) break;
                const int idx = static_cast<int>(m_slotRefs.size());
                m_slotRefs.emplace_back(lvl.levelId, slot.slotId);
                std::string label = lvl.levelName + " - " + slot.slotName + " (" +
                    std::to_string(static_cast<int>(slot.progressPercent)) + "%)";
                auto spr = ButtonSprite::create(label.c_str(), 330, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.45f);
                auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(ContinuePlatformerPopup::onSelectLevelSlot));
                btn->setTag(idx);
                btn->setPosition({210.f, y});
                menu->addChild(btn);
                y -= 30.f;
            }
        }
    });

    m_compatLabel = CCLabelBMFont::create("Select a Platformer save slot to verify compatibility.", "chatFont.fnt");
    m_compatLabel->setScale(0.6f);
    m_compatLabel->setPosition({210.f, 48.f});
    m_mainLayer->addChild(m_compatLabel);

    auto launchBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Verify & Continue", "goldFont.fnt", "GJ_button_01.png", 0.7f),
        this, menu_selector(ContinuePlatformerPopup::onLaunchVerified));
    launchBtn->setPosition({210.f, 22.f});
    menu->addChild(launchBtn);
    return true;
}

void ContinuePlatformerPopup::keyBackClicked() {
    this->onClose(nullptr);
}

void ContinuePlatformerPopup::onSelectLevelSlot(CCObject* sender) {
    const int idx = static_cast<CCNode*>(sender)->getTag();
    if (idx < 0 || static_cast<size_t>(idx) >= m_slotRefs.size()) return;
    m_selectedLevelId = m_slotRefs[static_cast<size_t>(idx)].first;
    m_selectedSlotId = m_slotRefs[static_cast<size_t>(idx)].second;

    core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
        auto slotOpt = platformer::PlatformerSaveService::getSlot(p, m_selectedLevelId, m_selectedSlotId);
        if (slotOpt && m_compatLabel) {
            std::string msg = "Slot: " + slotOpt->slotName + " | Time: " +
                utils::formatDuration(slotOpt->elapsedSeconds) + " | Hash: " +
                slotOpt->levelDataHash.substr(0, 14);
            m_compatLabel->setString(msg.c_str());
        }
    });
}

void ContinuePlatformerPopup::onLaunchVerified(CCObject*) {
    if (m_selectedLevelId == 0 || m_selectedSlotId == 0) {
        FLAlertLayer::create("Continue Platformer", "Please select a saved slot first.", "OK")->show();
        return;
    }

    if (auto* pl = PlayLayer::get()) {
        std::optional<PlatformerSaveSlot> slotOpt;
        core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
            slotOpt = platformer::PlatformerSaveService::getSlot(p, m_selectedLevelId, m_selectedSlotId);
        });
        if (slotOpt) {
            std::string notice;
            bool ok = applyPlatformerSlotToPlayLayer(pl, *slotOpt, notice);
            FLAlertLayer::create(ok ? "Loaded" : "Compatibility Warning", notice, "OK")->show();
            if (ok) this->onClose(nullptr);
        }
    } else {
        FLAlertLayer::create("Open Level First",
            "Enter the target Platformer level, then click Verify & Continue (or trigger from Pause menu) to verify level hash against live GD level data.",
            "OK")->show();
    }
}

} // namespace gder::ui
#endif // GDER_GEODE_BUILD
