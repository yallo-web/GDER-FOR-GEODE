#ifdef GDER_GEODE_BUILD
#include "gder/UI.hpp"
#include "gder/Profiles.hpp"
#include "gder/Utils.hpp"

using namespace geode::prelude;

namespace gder::ui {

namespace {
multiplayer::MultiplayerSession g_mpSession;
editor_collab::CollabSession g_collabSession;
} // namespace

LanMultiplayerPopup* LanMultiplayerPopup::create() {
    auto ret = new LanMultiplayerPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool LanMultiplayerPopup::init() {
    if (!Popup::init(440.f, 270.f)) return false;
    this->setTitle("LAN MULTIPLAYER");

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu, 4);

    auto createBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Create Room", "goldFont.fnt", "GJ_button_01.png", 0.65f),
        this, menu_selector(LanMultiplayerPopup::onCreateRoom));
    createBtn->setPosition({95.f, 210.f});
    menu->addChild(createBtn);

    auto joinBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Quick Connect", "goldFont.fnt", "GJ_button_02.png", 0.65f),
        this, menu_selector(LanMultiplayerPopup::onJoinRoom));
    joinBtn->setPosition({220.f, 210.f});
    menu->addChild(joinBtn);

    auto browseBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Room Browser", "goldFont.fnt", "GJ_button_04.png", 0.65f),
        this, menu_selector(LanMultiplayerPopup::onBrowseRooms));
    browseBtn->setPosition({345.f, 210.f});
    menu->addChild(browseBtn);

    m_roomMetaLabel = CCLabelBMFont::create("No active LAN room", "chatFont.fnt");
    m_roomMetaLabel->setScale(0.6f);
    m_roomMetaLabel->setPosition({150.f, 120.f});
    m_mainLayer->addChild(m_roomMetaLabel);

    m_qrLayer = CCNode::create();
    m_qrLayer->setPosition({310.f, 50.f});
    m_mainLayer->addChild(m_qrLayer);
    return true;
}

void LanMultiplayerPopup::keyBackClicked() {
    this->onClose(nullptr);
}

void LanMultiplayerPopup::drawQrMatrix(CCNode* parent, std::string_view payload) {
    if (!parent) return;
    parent->removeAllChildren();
    auto qr = utils::generateLanQrMatrix(payload);
    auto* draw = CCDrawNode::create();
    constexpr float cell = 3.6f;
    const float total = qr.size * cell;
    draw->drawRect({-4.f, -4.f}, {total + 4.f, total + 4.f}, {1.f, 1.f, 1.f, 1.f}, 0.f, {1.f, 1.f, 1.f, 1.f});
    for (int y = 0; y < qr.size; ++y) {
        for (int x = 0; x < qr.size; ++x) {
            if (!qr.at(x, y)) continue;
            const float px = x * cell;
            const float py = (qr.size - 1 - y) * cell;
            draw->drawRect({px, py}, {px + cell, py + cell}, {0.06f, 0.06f, 0.14f, 1.f}, 0.f, {0.f, 0.f, 0.f, 0.f});
        }
    }
    parent->addChild(draw);
}

void LanMultiplayerPopup::onCreateRoom(CCObject*) {
    std::string nick = "Player";
    uint16_t port = 22082;
    core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
        nick = p.lanConfig.nickname;
        port = p.lanConfig.lastMultiplayerPort;
    });
    multiplayer::RoomConfig cfg;
    std::string err;
    if (g_mpSession.createRoom(cfg, nick, 0, "Lobby", false, port, err)) {
        const auto& info = g_mpSession.roomInfo();
        std::string txt = "IP: " + info.hostIp + ":" + std::to_string(info.tcpPort) +
            "\nCode: " + info.roomCode;
        m_roomMetaLabel->setString(txt.c_str());
        drawQrMatrix(m_qrLayer, g_mpSession.buildQrPayload());
    } else {
        FLAlertLayer::create("LAN Error", err, "OK")->show();
    }
}

void LanMultiplayerPopup::onJoinRoom(CCObject*) {
    std::string ip, nick, code;
    uint16_t port = 22082;
    core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
        ip = p.lanConfig.lastIp;
        port = p.lanConfig.lastMultiplayerPort;
        nick = p.lanConfig.nickname;
        code = p.lanConfig.lastRoomCode;
    });
    std::string err;
    bool ok = g_mpSession.joinRoom(ip, port, code, nick, err);
    FLAlertLayer::create(ok ? "Connected" : "Join Failed",
        ok ? ("Joined " + ip + ":" + std::to_string(port)) : err, "OK")->show();
}

void LanMultiplayerPopup::onBrowseRooms(CCObject*) {
    auto rooms = multiplayer::MultiplayerSession::browseLanRooms(22080);
    if (rooms.empty()) {
        m_roomMetaLabel->setString("No LAN rooms discovered on current Wi-Fi/Hotspot.");
    } else {
        const auto& r = rooms.front();
        std::string txt = r.roomName + " | " + r.hostIp + ":" + std::to_string(r.tcpPort) +
            " [" + r.roomCode + "]";
        m_roomMetaLabel->setString(txt.c_str());
    }
}

LanCollabPopup* LanCollabPopup::create() {
    auto ret = new LanCollabPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool LanCollabPopup::init() {
    if (!Popup::init(420.f, 240.f)) return false;
    this->setTitle("LAN EDITOR COLLAB");

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu, 4);

    auto createBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("CREATE LAN EDITOR ROOM", "goldFont.fnt", "GJ_button_01.png", 0.65f),
        this, menu_selector(LanCollabPopup::onCreateCollabRoom));
    createBtn->setPosition({210.f, 155.f});
    menu->addChild(createBtn);

    auto joinBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("JOIN LAN EDITOR ROOM", "goldFont.fnt", "GJ_button_02.png", 0.65f),
        this, menu_selector(LanCollabPopup::onJoinCollabRoom));
    joinBtn->setPosition({210.f, 100.f});
    menu->addChild(joinBtn);
    return true;
}

void LanCollabPopup::keyBackClicked() {
    this->onClose(nullptr);
}

void LanCollabPopup::onCreateCollabRoom(CCObject*) {
    std::string nick = "Host";
    uint16_t port = 22081;
    core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
        nick = p.lanConfig.nickname;
        port = p.lanConfig.lastCollabPort;
    });
    std::string err;
    bool ok = g_collabSession.createRoom("GDER Collab", nick, false, 0, "Editor", port, err);
    const auto& info = g_collabSession.roomInfo();
    FLAlertLayer::create(ok ? "Collab Room Active" : "Error",
        ok ? ("IP: " + info.hostIp + ":" + std::to_string(info.tcpPort) + " | Code: " + info.roomCode) : err,
        "OK")->show();
}

void LanCollabPopup::onJoinCollabRoom(CCObject*) {
    std::string ip, nick, code;
    uint16_t port = 22081;
    core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
        ip = p.lanConfig.lastIp;
        port = p.lanConfig.lastCollabPort;
        nick = p.lanConfig.nickname;
        code = p.lanConfig.lastRoomCode;
    });
    std::string err;
    bool ok = g_collabSession.joinRoom(ip, port, code, nick, err);
    FLAlertLayer::create(ok ? "Joined Collab" : "Join Error",
        ok ? ("Connected to " + ip) : err, "OK")->show();
}

ProfilesPopup* ProfilesPopup::create() {
    auto ret = new ProfilesPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool ProfilesPopup::init() {
    if (!Popup::init(380.f, 240.f)) return false;
    this->setTitle("GDER PROFILES");

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu, 4);

    m_profileIds.clear();
    float y = 180.f;
    core::GderEngine::instance().withState([&](const LocalSaveFile& data) {
        for (const auto& prof : data.profiles) {
            bool active = (prof.profileId == data.activeProfileId);
            std::string label = prof.displayName + (active ? " [ACTIVE]" : "");
            const int idx = static_cast<int>(m_profileIds.size());
            m_profileIds.push_back(prof.profileId);
            auto btn = CCMenuItemSpriteExtra::create(
                ButtonSprite::create(label.c_str(), 260, true, "bigFont.fnt",
                    active ? "GJ_button_02.png" : "GJ_button_04.png", 26.f, 0.5f),
                this, menu_selector(ProfilesPopup::onSwitchProfile));
            btn->setTag(idx);
            btn->setPosition({190.f, y});
            menu->addChild(btn);
            y -= 32.f;
        }
    });

    auto newBtn = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("+ New Profile", "goldFont.fnt", "GJ_button_01.png", 0.65f),
        this, menu_selector(ProfilesPopup::onCreateProfile));
    newBtn->setPosition({190.f, 32.f});
    menu->addChild(newBtn);
    return true;
}

void ProfilesPopup::keyBackClicked() {
    this->onClose(nullptr);
}

void ProfilesPopup::onSwitchProfile(CCObject* sender) {
    const int idx = static_cast<CCNode*>(sender)->getTag();
    if (idx < 0 || static_cast<size_t>(idx) >= m_profileIds.size()) return;
    const std::string& pid = m_profileIds[static_cast<size_t>(idx)];
    std::string err;
    core::GderEngine::instance().withState([&](LocalSaveFile& data) {
        profiles::ProfileManager::switchProfile(data, pid, err);
    });
    core::GderEngine::instance().flushSave(err);
    this->onClose(nullptr);
}

void ProfilesPopup::onCreateProfile(CCObject*) {
    std::string newId, err;
    core::GderEngine::instance().withState([&](LocalSaveFile& data) {
        std::string name = "Profile " + std::to_string(data.profiles.size() + 1);
        profiles::ProfileManager::createProfile(data, name, newId, err);
    });
    core::GderEngine::instance().flushSave(err);
    this->onClose(nullptr);
}

} // namespace gder::ui
#endif // GDER_GEODE_BUILD
