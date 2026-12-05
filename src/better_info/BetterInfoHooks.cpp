#ifdef GDER_GEODE_BUILD
#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/ProfilePage.hpp>
#include "gder/BetterInfo.hpp"
#include "gder/Core.hpp"
#include "gder/Utils.hpp"

using namespace geode::prelude;

class $modify(GderLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;

        if (auto* leftMenu = this->getChildByID("left-side-menu")) {
            auto spr = CircleButtonSprite::createWithSpriteFrameName(
                "GJ_infoIcon_001.png", 0.9f, CircleBaseColor::Blue, CircleBaseSize::Small);
            auto* btn = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(GderLevelInfoLayer::onShowBetterInfo));
            leftMenu->addChild(btn);
            leftMenu->updateLayout();
        }
        return true;
    }

    void onShowBetterInfo(CCObject*) {
        if (!m_level) return;
        gder::better_info::ExtendedLevelInfo info;
        info.levelId = m_level->m_levelID.value();
        info.name = m_level->m_levelName;
        info.creatorName = m_level->m_creatorName;
        info.stars = m_level->m_stars.value();
        info.likes = m_level->m_likes;
        info.downloads = m_level->m_downloads;
        info.isPlatformer = m_level->isPlatformer();
        info.objectCount = m_level->m_objectCount.value();
        info.levelVersion = m_level->m_levelVersion;

        gder::core::GderEngine::instance().withActiveProfile([&](const gder::GderProfile& prof) {
            info = gder::better_info::InfoCollector::enrichWithLocalData(std::move(info), prof);
        });

        std::string body = "ID: " + std::to_string(info.levelId) +
            "\nCreator: " + info.creatorName +
            "\nMode: " + std::string(info.isPlatformer ? "Platformer" : "Classic") +
            "\nStars/Moons: " + std::to_string(info.stars) +
            " | Downloads: " + std::to_string(info.downloads) +
            " | Likes: " + std::to_string(info.likes) +
            "\nLocal Best: " + std::to_string(static_cast<int>(info.localBestNormalPercent)) + "%" +
            " | Attempts: " + std::to_string(info.localAttempts);

        if (info.isPlatformer) {
            body += "\nPlatformer Best Time: " + gder::utils::formatDuration(info.platformerBestTimeSec) +
                "\nSaved Slots: " + std::to_string(info.platformerSavedSlots);
        }

        FLAlertLayer::create("GDER Better Info", body, "OK")->show();
    }
};

class $modify(GderProfilePage, ProfilePage) {
    void loadPageFromUserInfo(GJUserScore* score) {
        ProfilePage::loadPageFromUserInfo(score);
        if (!score || !m_mainLayer) return;

        gder::better_info::ExtendedUserProfileInfo u;
        u.accountId = score->m_accountID;
        u.userId = score->m_userID;
        u.username = score->m_userName;
        u.stars = score->m_stars;
        u.moons = score->m_moons;
        u.demons = score->m_demons;
        u.secretCoins = score->m_secretCoins;
        u.userCoins = score->m_userCoins;
        u.creatorPoints = score->m_creatorPoints;

        gder::core::GderEngine::instance().withActiveProfile([&](const gder::GderProfile& prof) {
            u = gder::better_info::InfoCollector::enrichUserWithLocalStats(std::move(u), prof);
        });
        gder::core::GderEngine::instance().perf().pushDebugLog(
            "Viewed profile " + u.username + " (ID " + std::to_string(u.userId) + ")");
    }
};
#endif // GDER_GEODE_BUILD
