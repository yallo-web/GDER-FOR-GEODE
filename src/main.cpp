#ifdef GDER_GEODE_BUILD
#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include "gder/Core.hpp"
#include "gder/UI.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    gder::core::GderEngine::instance().initialize(Mod::get()->getSaveDir());
    log::info("GDER MOD ULTIMATE loaded for GD 2.2081 Android. {}",
        gder::core::GderEngine::instance().lastStartupNotice());
}

$on_mod(Unloaded) {
    gder::core::GderEngine::instance().shutdown();
}

class $modify(GderMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto* bottomMenu = this->getChildByID("bottom-menu");
        if (bottomMenu) {
            auto spr = CircleButtonSprite::createWithSpriteFrameName(
                "GJ_starsIcon_001.png", 1.0f, CircleBaseColor::DarkPurple, CircleBaseSize::Medium);
            auto* btn = CCMenuItemSpriteExtra::create(
                spr, this, menu_selector(GderMenuLayer::onOpenGderMod));
            btn->setID("gder-mod-button"_spr);
            bottomMenu->addChild(btn);
            bottomMenu->updateLayout();
        }

        // Also add labeled "GDER MOD" pill button on right-side menu for rapid Android touch access
        if (auto* rightMenu = this->getChildByID("right-side-menu")) {
            auto labelSpr = ButtonSprite::create("GDER MOD", "goldFont.fnt", "GJ_button_02.png", 0.6f);
            auto* gderBtn = CCMenuItemSpriteExtra::create(
                labelSpr, this, menu_selector(GderMenuLayer::onOpenGderMod));
            gderBtn->setID("gder-mod-label-button"_spr);
            rightMenu->addChild(gderBtn);
            rightMenu->updateLayout();
        }

        return true;
    }

    void onOpenGderMod(CCObject*) {
        if (auto* popup = gder::ui::GderMainPopup::create()) {
            popup->show();
        }
    }
};
#endif // GDER_GEODE_BUILD
