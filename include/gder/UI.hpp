#pragma once

#ifdef GDER_GEODE_BUILD
#include <Geode/Geode.hpp>
#endif

#include "gder/Types.hpp"
#include "gder/Core.hpp"
#include "gder/Platformer.hpp"
#include "gder/Multiplayer.hpp"
#include "gder/EditorCollab.hpp"

namespace gder::ui {

#ifdef GDER_GEODE_BUILD
namespace theme {
inline constexpr cocos2d::ccColor4B kBgDark      = {14, 15, 28, 248};
inline constexpr cocos2d::ccColor4B kCardBg      = {24, 26, 48, 235};
inline constexpr cocos2d::ccColor4B kPurpleBtn   = {139, 92, 246, 255};
inline constexpr cocos2d::ccColor4B kBlueBtn     = {59, 130, 246, 255};
inline constexpr cocos2d::ccColor3B kTextPrimary = {245, 247, 255};
inline constexpr cocos2d::ccColor3B kTextMuted   = {162, 168, 200};
inline constexpr cocos2d::ccColor3B kAccentCyan  = {56, 189, 248};
inline constexpr cocos2d::ccColor3B kAccentGreen = {52, 211, 153};
inline constexpr cocos2d::ccColor3B kAccentWarn  = {251, 191, 36};
} // namespace theme

class GderMainPopup : public geode::Popup {
protected:
    bool init();
    void keyBackClicked() override;
    void rebuildCategoryList();
    void rebuildContentArea();

    void onCategorySelect(cocos2d::CCObject* sender);
    void onSearchChanged(cocos2d::CCObject* sender);
    void onToggleFeature(cocos2d::CCObject* sender);
    void onToggleFavorite(cocos2d::CCObject* sender);
    void onResetDefaults(cocos2d::CCObject* sender);
    void onOpenContinuePlatformer(cocos2d::CCObject* sender);
    void onOpenSaveManager(cocos2d::CCObject* sender);
    void onOpenLanMultiplayer(cocos2d::CCObject* sender);
    void onOpenLanCollab(cocos2d::CCObject* sender);
    void onOpenProfiles(cocos2d::CCObject* sender);

    int m_selectedCategory = 0; // 0..10 matching the 11 main categories
    std::string m_searchQuery;
    std::vector<std::string> m_featureIds;
    cocos2d::CCNode* m_contentContainer = nullptr;
    cocos2d::CCMenu* m_sidebarMenu = nullptr;

public:
    static GderMainPopup* create();
};

class ContinuePlatformerPopup : public geode::Popup {
protected:
    bool init();
    void keyBackClicked() override;
    void onSelectLevelSlot(cocos2d::CCObject* sender);
    void onLaunchVerified(cocos2d::CCObject* sender);

    int64_t m_selectedLevelId = 0;
    uint64_t m_selectedSlotId = 0;
    std::vector<std::pair<int64_t, uint64_t>> m_slotRefs;
    cocos2d::CCLabelBMFont* m_compatLabel = nullptr;

public:
    static ContinuePlatformerPopup* create();
};

class SaveManagerPopup : public geode::Popup {
protected:
    bool init();
    void keyBackClicked() override;
    void refreshLists();
    void onSaveAll(cocos2d::CCObject*);
    void onRestoreAll(cocos2d::CCObject*);
    void onCreateBackup(cocos2d::CCObject*);
    void onCheckIntegrity(cocos2d::CCObject*);
    void onExportSave(cocos2d::CCObject*);
    void onImportSave(cocos2d::CCObject*);

    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;

public:
    static SaveManagerPopup* create();
};

class LanMultiplayerPopup : public geode::Popup {
protected:
    bool init();
    void keyBackClicked() override;
    void onCreateRoom(cocos2d::CCObject*);
    void onJoinRoom(cocos2d::CCObject*);
    void onBrowseRooms(cocos2d::CCObject*);
    void drawQrMatrix(cocos2d::CCNode* parent, std::string_view payload);

    cocos2d::CCNode* m_qrLayer = nullptr;
    cocos2d::CCLabelBMFont* m_roomMetaLabel = nullptr;

public:
    static LanMultiplayerPopup* create();
};

class LanCollabPopup : public geode::Popup {
protected:
    bool init();
    void keyBackClicked() override;
    void onCreateCollabRoom(cocos2d::CCObject*);
    void onJoinCollabRoom(cocos2d::CCObject*);

public:
    static LanCollabPopup* create();
};

class ProfilesPopup : public geode::Popup {
protected:
    bool init();
    void keyBackClicked() override;
    void onSwitchProfile(cocos2d::CCObject* sender);
    void onCreateProfile(cocos2d::CCObject* sender);

    std::vector<std::string> m_profileIds;

public:
    static ProfilesPopup* create();
};

class HudOverlayNode : public cocos2d::CCNode {
protected:
    bool init() override;
    void update(float dt) override;

    cocos2d::CCLabelBMFont* m_fpsLabel = nullptr;
    cocos2d::CCLabelBMFont* m_netLabel = nullptr;
    cocos2d::CCLabelBMFont* m_ramLabel = nullptr;
    cocos2d::CCLabelBMFont* m_autosaveToast = nullptr;

public:
    static HudOverlayNode* create();
    void showAutosaveToast(std::string_view text);
};

// Shared Platformer runtime state restoration helpers
PlatformerSaveSlot captureCurrentPlayLayerSlot(PlayLayer* pl, uint32_t slotIndex, std::string_view slotName);
bool applyPlatformerSlotToPlayLayer(PlayLayer* pl, const PlatformerSaveSlot& slot, std::string& outNotice);
#endif // GDER_GEODE_BUILD

} // namespace gder::ui
