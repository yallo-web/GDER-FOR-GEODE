#ifdef GDER_GEODE_BUILD
#include "gder/UI.hpp"
#include "gder/Utils.hpp"

using namespace geode::prelude;

namespace gder::ui {

SaveManagerPopup* SaveManagerPopup::create() {
    auto ret = new SaveManagerPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool SaveManagerPopup::init() {
    if (!Popup::init(440.f, 270.f)) return false;
    this->setTitle("GDER SAVE MANAGER");

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu, 4);

    struct BtnSpec { const char* title; SEL_MenuHandler cb; float x; float y; };
    BtnSpec specs[] = {
        {"Save All", menu_selector(SaveManagerPopup::onSaveAll), 90.f, 210.f},
        {"Restore All", menu_selector(SaveManagerPopup::onRestoreAll), 220.f, 210.f},
        {"Create Backup", menu_selector(SaveManagerPopup::onCreateBackup), 350.f, 210.f},
        {"Check Integrity", menu_selector(SaveManagerPopup::onCheckIntegrity), 90.f, 170.f},
        {"Export Save", menu_selector(SaveManagerPopup::onExportSave), 220.f, 170.f},
        {"Import Save", menu_selector(SaveManagerPopup::onImportSave), 350.f, 170.f}
    };
    for (const auto& s : specs) {
        auto spr = ButtonSprite::create(s.title, 110, true, "goldFont.fnt", "GJ_button_01.png", 26.f, 0.55f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, s.cb);
        btn->setPosition({s.x, s.y});
        menu->addChild(btn);
    }

    m_statusLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_statusLabel->setScale(0.6f);
    m_statusLabel->setPosition({220.f, 100.f});
    m_mainLayer->addChild(m_statusLabel);

    refreshLists();
    return true;
}

void SaveManagerPopup::keyBackClicked() {
    this->onClose(nullptr);
}

void SaveManagerPopup::refreshLists() {
    if (!m_statusLabel) return;
    size_t platCount = 0;
    size_t classicCount = 0;
    size_t edCount = 0;
    core::GderEngine::instance().withActiveProfile([&](const GderProfile& p) {
        platCount = p.platformerLevels.size();
        classicCount = p.classicLevels.size();
        edCount = p.editorProjects.size();
    });
    auto backups = core::GderEngine::instance().saveManager().listBackups();
    std::string summary = "Platformer Levels: " + std::to_string(platCount) +
        " | Classic: " + std::to_string(classicCount) +
        " | Editor: " + std::to_string(edCount) +
        " | Backups: " + std::to_string(backups.size());
    m_statusLabel->setString(summary.c_str());
}

void SaveManagerPopup::onSaveAll(CCObject*) {
    std::string err;
    bool ok = core::GderEngine::instance().flushSave(err);
    FLAlertLayer::create(ok ? "Saved" : "Save Error",
        ok ? "local.save written atomically with CRC32 verification." : err, "OK")->show();
    refreshLists();
}

void SaveManagerPopup::onRestoreAll(CCObject*) {
    auto backups = core::GderEngine::instance().saveManager().listBackups();
    if (backups.empty()) {
        FLAlertLayer::create("Restore", "No backups available yet.", "OK")->show();
        return;
    }
    geode::createQuickPopup(
        "Restore Warning",
        "Restoring backup '" + backups.front().filename + "' will replace current state (a safety backup will be created first).",
        "Cancel", "Restore",
        [this, path = backups.front().path](auto, bool confirmed) {
            if (!confirmed) return;
            core::GderEngine::instance().withState([&](LocalSaveFile& state) {
                std::string err;
                bool ok = core::GderEngine::instance().saveManager().restoreFromBackup(path, state, err);
                FLAlertLayer::create(ok ? "Restored" : "Error", ok ? "State restored cleanly." : err, "OK")->show();
            });
            refreshLists();
        }
    );
}

void SaveManagerPopup::onCreateBackup(CCObject*) {
    save::BackupEntry entry;
    std::string err;
    bool ok = core::GderEngine::instance().saveManager().createManualBackup("manual", entry, err);
    FLAlertLayer::create(ok ? "Backup Created" : "Backup Error",
        ok ? ("Saved: " + entry.filename) : err, "OK")->show();
    refreshLists();
}

void SaveManagerPopup::onCheckIntegrity(CCObject*) {
    auto rep = core::GderEngine::instance().saveManager().checkIntegrity();
    std::string msg = rep.valid
        ? ("local.save CRC32 OK (" + utils::toHex32(rep.actualCrc32) + ", v" + std::to_string(rep.detectedVersion) + ")")
        : ("Integrity check failed: " + (rep.errors.empty() ? "Unknown" : rep.errors.front()));
    FLAlertLayer::create("Integrity Check", msg, "OK")->show();
}

void SaveManagerPopup::onExportSave(CCObject*) {
    const auto outPath = core::GderEngine::instance().saveDir() / "gder_export.save";
    std::string err;
    bool ok = false;
    core::GderEngine::instance().withState([&](const LocalSaveFile& data) {
        ok = core::GderEngine::instance().saveManager().exportSave(outPath, data, err);
    });
    FLAlertLayer::create(ok ? "Exported" : "Export Error",
        ok ? ("Exported to: " + outPath.string()) : err, "OK")->show();
}

void SaveManagerPopup::onImportSave(CCObject*) {
    const auto inPath = core::GderEngine::instance().saveDir() / "gder_export.save";
    std::string err;
    bool ok = false;
    core::GderEngine::instance().withState([&](LocalSaveFile& data) {
        ok = core::GderEngine::instance().saveManager().importSave(inPath, data, err);
    });
    FLAlertLayer::create(ok ? "Imported" : "Import Error",
        ok ? "Imported save bundle cleanly." : err, "OK")->show();
    refreshLists();
}

} // namespace gder::ui
#endif // GDER_GEODE_BUILD
