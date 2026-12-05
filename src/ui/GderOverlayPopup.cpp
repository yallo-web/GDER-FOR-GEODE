#ifdef GDER_GEODE_BUILD
#include "gder/UI.hpp"
#include "gder/Gameplay.hpp"
#include "gder/Profiles.hpp"
#include "gder/Utils.hpp"
#include <algorithm>

using namespace geode::prelude;

namespace gder::ui {

namespace {
constexpr const char* kCategories[11] = {
    "1. Gameplay Tools",
    "2. Platformer Tools",
    "3. Editor",
    "4. Editor Collab",
    "5. Better Info",
    "6. Better Edit",
    "7. LAN Multiplayer",
    "8. Local Save",
    "9. Profiles",
    "10. Settings",
    "11. About"
};
} // namespace

GderMainPopup* GderMainPopup::create() {
    auto ret = new GderMainPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool GderMainPopup::init() {
    if (!Popup::init(500.f, 300.f)) return false;

    this->setTitle("GDER MOD ULTIMATE");

    auto bg = CCLayerColor::create(theme::kBgDark, m_size.width - 12.f, m_size.height - 12.f);
    bg->setPosition({6.f, 6.f});
    m_mainLayer->addChild(bg, -1);

    float uiScale = 1.0f;
    core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
        uiScale = std::clamp(p.gameplay.uiScale, 0.75f, 1.35f);
    });
    m_mainLayer->setScale(uiScale);

    // Search Bar (Android touch-friendly)
    auto searchInput = TextInput::create(220.f, "Search features...");
    searchInput->setPosition({m_size.width * 0.5f + 50.f, m_size.height - 46.f});
    searchInput->setCallback([this](const std::string& text) {
        m_searchQuery = text;
        rebuildContentArea();
    });
    m_mainLayer->addChild(searchInput, 5);

    // Quick CONTINUE PLATFORMER CTA in top bar
    auto contSpr = ButtonSprite::create("CONTINUE PLATFORMER", "goldFont.fnt", "GJ_button_01.png", 0.65f);
    auto contBtn = CCMenuItemSpriteExtra::create(contSpr, this, menu_selector(GderMainPopup::onOpenContinuePlatformer));
    auto topMenu = CCMenu::create();
    topMenu->setPosition({0.f, 0.f});
    contBtn->setPosition({110.f, m_size.height - 46.f});
    topMenu->addChild(contBtn);
    m_mainLayer->addChild(topMenu, 5);

    // Left Category Sidebar (11 categories, large Android touch targets)
    m_sidebarMenu = CCMenu::create();
    m_sidebarMenu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_sidebarMenu, 4);

    rebuildCategoryList();

    m_contentContainer = CCNode::create();
    m_contentContainer->setPosition({165.f, 18.f});
    m_contentContainer->setContentSize({m_size.width - 180.f, m_size.height - 82.f});
    m_mainLayer->addChild(m_contentContainer, 4);

    rebuildContentArea();
    return true;
}

void GderMainPopup::keyBackClicked() {
    this->onClose(nullptr);
}

void GderMainPopup::rebuildCategoryList() {
    if (!m_sidebarMenu) return;
    m_sidebarMenu->removeAllChildren();

    float y = m_size.height - 78.f;
    for (int i = 0; i < 11; ++i) {
        const char* bgTex = (i == m_selectedCategory) ? "GJ_button_02.png" : "GJ_button_04.png";
        auto spr = ButtonSprite::create(kCategories[i], 130, true, "bigFont.fnt", bgTex, 22.f, 0.48f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GderMainPopup::onCategorySelect));
        btn->setTag(i);
        btn->setPosition({84.f, y});
        m_sidebarMenu->addChild(btn);
        y -= 20.5f;
    }
}

void GderMainPopup::rebuildContentArea() {
    if (!m_contentContainer) return;
    m_contentContainer->removeAllChildren();
    m_featureIds.clear();

    auto card = CCLayerColor::create(theme::kCardBg,
        m_contentContainer->getContentSize().width,
        m_contentContainer->getContentSize().height);
    m_contentContainer->addChild(card, -1);

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_contentContainer->addChild(menu, 2);

    float y = m_contentContainer->getContentSize().height - 24.f;

    if (!m_searchQuery.empty() || m_selectedCategory == 0 || m_selectedCategory == 9) {
        auto features = gameplay::GameplayToolsRegistry::searchFeatures(m_searchQuery);
        for (size_t idx = 0; idx < features.size() && y > 36.f; ++idx) {
            const auto& feat = features[idx];
            if (m_searchQuery.empty() && m_selectedCategory == 0 &&
                feat.category == gameplay::FeatureCategory::PlatformerTools) {
                continue;
            }
            bool enabled = false;
            bool isFav = false;
            core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
                enabled = gameplay::GameplayToolsRegistry::getToggleValue(p.gameplay, feat.id);
                isFav = profiles::ProfileManager::isFavoriteFeature(p, feat.id);
            });

            const int tagIdx = static_cast<int>(m_featureIds.size());
            m_featureIds.push_back(feat.id);

            auto lbl = CCLabelBMFont::create(feat.name.c_str(), "bigFont.fnt");
            lbl->setScale(0.38f);
            lbl->setAnchorPoint({0.f, 0.5f});
            lbl->setPosition({14.f, y});
            lbl->setColor(enabled ? theme::kAccentGreen : theme::kTextPrimary);
            m_contentContainer->addChild(lbl);

            if (feat.isToggle) {
                auto tog = CCMenuItemToggler::createWithStandardSprites(
                    this, menu_selector(GderMainPopup::onToggleFeature), 0.65f);
                tog->toggle(enabled);
                tog->setTag(tagIdx);
                tog->setPosition({275.f, y});
                menu->addChild(tog);
            }

            auto favSpr = CCSprite::createWithSpriteFrameName(
                isFav ? "GJ_starsIcon_001.png" : "GJ_starsIcon_gray_001.png");
            if (favSpr) {
                favSpr->setScale(0.65f);
                auto favBtn = CCMenuItemSpriteExtra::create(favSpr, this, menu_selector(GderMainPopup::onToggleFavorite));
                favBtn->setTag(tagIdx);
                favBtn->setPosition({302.f, y});
                menu->addChild(favBtn);
            }
            y -= 24.f;
        }
    } else if (m_selectedCategory == 1) {
        auto btn1 = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Continue Platformer", "goldFont.fnt", "GJ_button_01.png", 0.7f),
            this, menu_selector(GderMainPopup::onOpenContinuePlatformer));
        btn1->setPosition({155.f, y - 10.f});
        menu->addChild(btn1);

        auto info = CCLabelBMFont::create("Checkpoints: Unlimited | Autosave: Non-blocking", "chatFont.fnt");
        info->setScale(0.62f);
        info->setPosition({155.f, y - 50.f});
        info->setColor(theme::kAccentCyan);
        m_contentContainer->addChild(info);
    } else if (m_selectedCategory == 3) {
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Open LAN Editor Collab", "goldFont.fnt", "GJ_button_02.png", 0.7f),
            this, menu_selector(GderMainPopup::onOpenLanCollab));
        btn->setPosition({155.f, y - 20.f});
        menu->addChild(btn);
    } else if (m_selectedCategory == 6) {
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Open LAN Multiplayer", "goldFont.fnt", "GJ_button_02.png", 0.7f),
            this, menu_selector(GderMainPopup::onOpenLanMultiplayer));
        btn->setPosition({155.f, y - 20.f});
        menu->addChild(btn);
    } else if (m_selectedCategory == 7) {
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Open GDER SAVE MANAGER", "goldFont.fnt", "GJ_button_01.png", 0.7f),
            this, menu_selector(GderMainPopup::onOpenSaveManager));
        btn->setPosition({155.f, y - 20.f});
        menu->addChild(btn);
    } else if (m_selectedCategory == 8) {
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Manage GDER Profiles", "goldFont.fnt", "GJ_button_02.png", 0.7f),
            this, menu_selector(GderMainPopup::onOpenProfiles));
        btn->setPosition({155.f, y - 20.f});
        menu->addChild(btn);
    } else if (m_selectedCategory == 10) {
        auto title = CCLabelBMFont::create("GDER MOD ULTIMATE v1.0.0 (GD 2.2081 Android)", "bigFont.fnt");
        title->setScale(0.42f);
        title->setPosition({155.f, y - 16.f});
        m_contentContainer->addChild(title);
    }

    auto resetBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Reset Defaults", "goldFont.fnt", "GJ_button_06.png", 0.5f),
        this, menu_selector(GderMainPopup::onResetDefaults));
    resetBtn->setPosition({250.f, 16.f});
    menu->addChild(resetBtn);
}

void GderMainPopup::onCategorySelect(CCObject* sender) {
    m_selectedCategory = static_cast<CCNode*>(sender)->getTag();
    rebuildCategoryList();
    rebuildContentArea();
}

void GderMainPopup::onToggleFeature(CCObject* sender) {
    auto* tog = static_cast<CCMenuItemToggler*>(sender);
    const int idx = tog->getTag();
    if (idx < 0 || static_cast<size_t>(idx) >= m_featureIds.size()) return;
    const std::string& fid = m_featureIds[static_cast<size_t>(idx)];
    bool nextState = !tog->isToggled();
    core::GderEngine::instance().withActiveProfile([&](GderProfile& p) {
        gameplay::GameplayToolsRegistry::setToggleValue(p.gameplay, fid, nextState);
        if (fid == "platformer.verify_hash") {
            core::GderEngine::instance().autosaveWorker().setInterval(p.gameplay.platformerAutosave);
        }
    });
    std::string err;
    core::GderEngine::instance().flushSave(err);
}

void GderMainPopup::onToggleFavorite(CCObject* sender) {
    const int idx = static_cast<CCNode*>(sender)->getTag();
    if (idx < 0 || static_cast<size_t>(idx) >= m_featureIds.size()) return;
    const std::string& fid = m_featureIds[static_cast<size_t>(idx)];
    core::GderEngine::instance().withActiveProfile([&](GderProfile& p) {
        profiles::ProfileManager::toggleFavoriteFeature(p, fid);
    });
    std::string err;
    core::GderEngine::instance().flushSave(err);
    rebuildContentArea();
}

void GderMainPopup::onResetDefaults(CCObject*) {
    core::GderEngine::instance().withActiveProfile([](GderProfile& p) {
        gameplay::GameplayToolsRegistry::resetDefaults(p.gameplay);
    });
    std::string err;
    core::GderEngine::instance().flushSave(err);
    rebuildContentArea();
}

void GderMainPopup::onOpenContinuePlatformer(CCObject*) {
    if (auto p = ContinuePlatformerPopup::create()) p->show();
}
void GderMainPopup::onOpenSaveManager(CCObject*) {
    if (auto p = SaveManagerPopup::create()) p->show();
}
void GderMainPopup::onOpenLanMultiplayer(CCObject*) {
    if (auto p = LanMultiplayerPopup::create()) p->show();
}
void GderMainPopup::onOpenLanCollab(CCObject*) {
    if (auto p = LanCollabPopup::create()) p->show();
}
void GderMainPopup::onOpenProfiles(CCObject*) {
    if (auto p = ProfilesPopup::create()) p->show();
}

} // namespace gder::ui
#endif // GDER_GEODE_BUILD
