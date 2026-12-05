#ifdef GDER_GEODE_BUILD
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include "gder/BetterEdit.hpp"
#include "gder/Core.hpp"
#include "gder/UI.hpp"

using namespace geode::prelude;

class $modify(GderEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        if (auto* topMenu = this->getChildByID("editor-buttons-menu")) {
            auto editBtn = CCMenuItemSpriteExtra::create(
                ButtonSprite::create("GDER Edit", "goldFont.fnt", "GJ_button_02.png", 0.48f),
                this, menu_selector(GderEditorUI::onOpenBetterEditMenu));
            topMenu->addChild(editBtn);

            auto collabBtn = CCMenuItemSpriteExtra::create(
                ButtonSprite::create("Collab", "goldFont.fnt", "GJ_button_01.png", 0.48f),
                this, menu_selector(GderEditorUI::onOpenCollabPopup));
            topMenu->addChild(collabBtn);
            topMenu->updateLayout();
        }
        return true;
    }

    void onOpenBetterEditMenu(CCObject*) {
        if (auto* p = gder::ui::GderMainPopup::create()) p->show();
    }

    void onOpenCollabPopup(CCObject*) {
        if (auto* p = gder::ui::LanCollabPopup::create()) p->show();
    }
};
#endif // GDER_GEODE_BUILD
