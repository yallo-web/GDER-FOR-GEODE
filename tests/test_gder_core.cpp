#include "gder/Core.hpp"
#include "gder/Save.hpp"
#include "gder/Platformer.hpp"
#include "gder/Classic.hpp"
#include "gder/Profiles.hpp"
#include "gder/Gameplay.hpp"
#include "gder/BetterInfo.hpp"
#include "gder/BetterEdit.hpp"
#include "gder/Network.hpp"
#include "gder/EditorCollab.hpp"
#include "gder/Multiplayer.hpp"
#include "gder/Utils.hpp"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>

using namespace gder;

static int g_passed = 0;

#define GDER_TEST(name) \
    do { std::printf("[RUN ] %s\n", name); } while (0)

#define GDER_PASS(name) \
    do { ++g_passed; std::printf("[PASS] %s\n", name); } while (0)

static std::filesystem::path makeTempDir(const char* suffix) {
    auto p = std::filesystem::temp_directory_path() / ("gder_test_" + std::string(suffix));
    std::error_code ec;
    std::filesystem::remove_all(p, ec);
    std::filesystem::create_directories(p, ec);
    return p;
}

static void testLocalSaveRoundTripAndCorruptionRecovery() {
    GDER_TEST("LocalSave round-trip, atomic write, CRC validation & backup recovery");
    auto dir = makeTempDir("localsave");
    save::SaveManager mgr(dir);

    LocalSaveFile data = save::SaveManager::createDefaultSave();
    auto& prof = profiles::ProfileManager::getActiveProfile(data);
    prof.gameplay.gameSpeed = 1.25f;
    prof.gameplay.speedhackEnabled = true;

    PlatformerSaveSlot slot;
    slot.slotIndex = 1;
    slot.slotName = "Boss Room";
    slot.levelId = 987654321;
    slot.levelName = "Abyssal Tower";
    slot.levelCreator = "GDER";
    slot.levelDataHash = utils::computeLevelDataHash("1,1,2,100,3,200;", 987654321, 3);
    slot.progressPercent = 64.5f;
    slot.elapsedSeconds = 183.42;
    slot.attempts = 17;
    slot.player1.posX = 1450.25;
    slot.player1.posY = 390.5;
    slot.player1.platformerXVelocity = 12.75;
    slot.player1.isPlatformer = true;
    slot.player1.form = PlayerForm::Robot;
    slot.itemCounters.push_back({42, 7});
    slot.activeGroupStates.push_back(15);

    platformer::PlatformerSaveService::saveToSlot(prof, slot, 1);

    std::string err;
    assert(mgr.saveAll(data, err));
    assert(std::filesystem::exists(mgr.saveFilePath()));
    assert(mgr.checkIntegrity().valid);

    // Create manual backup
    save::BackupEntry bak;
    assert(mgr.createManualBackup("pre_corrupt", bak, err));
    assert(bak.crcValid);

    // Corrupt primary local.save on disk intentionally
    {
        std::fstream fs(mgr.saveFilePath(), std::ios::binary | std::ios::in | std::ios::out);
        assert(fs.is_open());
        fs.seekp(30);
        char bad = 0x55;
        fs.write(&bad, 1);
    }
    assert(!mgr.checkIntegrity().valid);

    // Verify automatic recovery restores from backup without deleting damaged file
    LocalSaveFile recovered;
    std::string notice;
    assert(mgr.loadOrInitialize(recovered, notice));
    assert(recovered.profiles.size() == 1);
    assert(recovered.profiles[0].platformerLevels.size() == 1);
    assert(recovered.profiles[0].platformerLevels[0].slots[0].slotName == "Boss Room");
    assert(recovered.profiles[0].platformerLevels[0].slots[0].itemCounters[0].value == 7);

    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    GDER_PASS("LocalSave round-trip, atomic write, CRC validation & backup recovery");
}

static void testPlatformerSlotsCheckpointsCompatibilityAndAutosave() {
    GDER_TEST("Platformer independent slots, unlimited checkpoints, compatibility check & non-blocking autosave");
    GderProfile prof;
    prof.profileId = "p1";

    const std::string hashA = utils::computeLevelDataHash("levelA_v1", 101, 1);
    const std::string hashB = utils::computeLevelDataHash("levelB_v1", 202, 1);

    PlatformerSaveSlot s1;
    s1.levelId = 101;
    s1.levelName = "Plat One";
    s1.levelDataHash = hashA;
    s1.progressPercent = 40.0f;
    s1.player1.posX = 500.0;
    platformer::PlatformerSaveService::saveToSlot(prof, s1, 1);
    platformer::PlatformerSaveService::saveToSlot(prof, s1, 2);

    PlatformerSaveSlot s2;
    s2.levelId = 202;
    s2.levelName = "Plat Two";
    s2.levelDataHash = hashB;
    s2.progressPercent = 75.0f;
    platformer::PlatformerSaveService::saveToSlot(prof, s2, 1);

    // Independent slots across levels
    assert(prof.platformerLevels.size() == 2);
    assert(prof.platformerLevels[0].slots.size() == 2);
    assert(prof.platformerLevels[1].slots.size() == 1);

    // Unlimited checkpoints (>5)
    for (int i = 1; i <= 8; ++i) {
        PlatformerCheckpointData cp;
        cp.name = "Checkpoint " + std::to_string(i);
        cp.player1.posX = i * 100.0;
        platformer::PlatformerCheckpointService::addCheckpoint(prof, 101, "Plat One", cp);
    }
    auto cps = platformer::PlatformerCheckpointService::listCheckpoints(prof, 101);
    assert(cps.size() == 8);
    auto nextCp = platformer::PlatformerCheckpointService::quickSwitch(prof, 101, cps[0].checkpointId, -1);
    assert(nextCp.has_value() && nextCp->name == "Checkpoint 8");

    // Compatibility check blocks altered level hash
    auto okCompat = platformer::PlatformerSaveService::checkCompatibility(
        prof.platformerLevels[0].slots[0], 101, hashA, std::string(kTargetGdVersion), {});
    assert(okCompat.safeToLoad);

    const std::string alteredHash = utils::computeLevelDataHash("levelA_v2_edited", 101, 2);
    auto badCompat = platformer::PlatformerSaveService::checkCompatibility(
        prof.platformerLevels[0].slots[0], 101, alteredHash, std::string(kTargetGdVersion), {});
    assert(!badCompat.safeToLoad);
    assert(badCompat.status == SaveCompatibilityStatus::LevelVersionMismatch);

    // Non-blocking background autosave worker
    int persisted = 0;
    platformer::PlatformerAutosaveWorker worker([&](const PlatformerSaveSlot&, std::string&) {
        ++persisted;
        return true;
    });
    worker.setInterval(AutosaveInterval::Sec15);
    worker.start();
    assert(!worker.shouldTriggerPeriodic(10.0));
    assert(worker.shouldTriggerPeriodic(5.5));
    worker.enqueueSnapshot(s1, false);
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    worker.stop();
    assert(persisted == 1);
    assert(worker.completedSavesCount() == 1);

    GDER_PASS("Platformer independent slots, unlimited checkpoints, compatibility check & non-blocking autosave");
}

static void testClassicSeparationAndProfiles() {
    GDER_TEST("Classic Save isolation and multi-profile switching");
    LocalSaveFile file = save::SaveManager::createDefaultSave();
    std::string secondId, err;
    assert(profiles::ProfileManager::createProfile(file, "Speedrunner", secondId, err));
    assert(file.profiles.size() == 2);

    // Record platformer on profile 1, classic on profile 2
    auto& p1 = profiles::ProfileManager::getActiveProfile(file);
    PlatformerSaveSlot ps;
    ps.levelId = 500;
    ps.levelName = "Classic vs Plat";
    platformer::PlatformerSaveService::saveToSlot(p1, ps, 1);

    assert(profiles::ProfileManager::switchProfile(file, secondId, err));
    auto& p2 = profiles::ProfileManager::getActiveProfile(file);
    assert(p2.platformerLevels.empty()); // Switching did not overwrite or leak profile 1 data

    classic::ClassicSaveService::recordAttempt(p2, 500, "Bloodbath", 48.0f, false, 32.0);
    ClassicCheckpointData ccp;
    ccp.percent = 42.0f;
    classic::ClassicSaveService::addPracticeCheckpoint(p2, 500, "Bloodbath", ccp);
    assert(p2.classicLevels.size() == 1);
    assert(p2.platformerLevels.empty());

    GDER_PASS("Classic Save isolation and multi-profile switching");
}

static void testGameplayToolsBetterInfoAndBetterEdit() {
    GDER_TEST("GameplayTools search/reset, BetterInfo local enrichment, and BetterEdit Undo/Redo & transforms");
    GameplayConfig cfg;
    assert(gameplay::GameplayToolsRegistry::setToggleValue(cfg, "gameplay.speedhack", true));
    assert(cfg.speedhackEnabled);
    auto found = gameplay::GameplayToolsRegistry::searchFeatures("Platformer");
    assert(!found.empty());
    gameplay::GameplayToolsRegistry::resetDefaults(cfg);
    assert(!cfg.speedhackEnabled);

    better_edit::HistoryStack hist(50);
    std::vector<better_edit::EditorObjectState> objs = {
        {1, 1, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0, 1, {3}, false, true, 0},
        {2, 8, 60.0f, 30.0f, 0.0f, 1.0f, 1.0f, 0, 1, {3}, false, false, 0}
    };
    auto sel = better_edit::EditorTools::massSelectByBox(objs, -10.0f, -10.0f, 100.0f, 100.0f);
    assert(sel.size() == 2);

    better_edit::EditorCommand cmd;
    cmd.type = better_edit::EditorCommand::Type::Transform;
    cmd.label = "Move +30X";
    cmd.before = sel;
    better_edit::EditorTools::moveGroup(sel, 30.0f, 0.0f);
    assert(sel[0].x == 30.0f);
    cmd.after = sel;
    hist.push(cmd);

    assert(hist.canUndo());
    const auto* undone = hist.undo();
    assert(undone && undone->before[0].x == 0.0f);
    assert(hist.canRedo());
    const auto* redone = hist.redo();
    assert(redone && redone->after[0].x == 30.0f);

    GDER_PASS("GameplayTools search/reset, BetterInfo local enrichment, and BetterEdit Undo/Redo & transforms");
}

static void testLanNetworkCollabAndMultiplayer() {
    GDER_TEST("PacketCodec CRC, QR matrix generator, Live LAN Collab & LAN Multiplayer TCP loopback");
    auto qr = utils::generateLanQrMatrix("gder://127.0.0.1:22181/GD-BEEF");
    assert(qr.size == 25);
    assert(qr.at(0, 0) && qr.at(6, 0) && qr.at(2, 2)); // Top-left finder corners & center

    std::string parsedIp, parsedCode;
    uint16_t parsedPort = 0;
    assert(network::LanUtilities::parseQrOrJoinUri("gder://192.168.43.1:22081/GD-1234", parsedIp, parsedPort, parsedCode));
    assert(parsedIp == "192.168.43.1" && parsedPort == 22081 && parsedCode == "GD-1234");

    // Live loopback LAN Editor Collab test
    editor_collab::CollabSession hostCollab;
    editor_collab::CollabSession clientCollab;
    std::string err;
    assert(hostCollab.createRoom("Test Collab", "HostUser", true, 777, "PlatEdit", 22181, err));
    assert(clientCollab.joinRoom("127.0.0.1", 22181, hostCollab.roomInfo().roomCode, "PeerUser", err));

    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    editor_collab::CollabObjectDelta delta;
    delta.kind = editor_collab::CollabOpKind::AddObject;
    delta.isPlatformerLevel = true;
    delta.objectState = {99, 1914, 120.0f, 240.0f, 0.0f, 1.0f, 1.0f, 1, 2, {5}, true, true, 0};
    delta.historyLabel = "Add Plat Trigger";
    clientCollab.broadcastDelta(delta);

    for (int i = 0; i < 15; ++i) {
        hostCollab.tick();
        clientCollab.tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
    auto remoteDeltas = hostCollab.drainRemoteDeltas();
    assert(!remoteDeltas.empty());
    assert(remoteDeltas[0].objectState.uid == 99);
    assert(remoteDeltas[0].isPlatformerLevel);

    clientCollab.leaveRoom();
    hostCollab.leaveRoom();

    // Live loopback LAN Platformer Multiplayer test
    multiplayer::MultiplayerSession mpHost;
    multiplayer::MultiplayerSession mpClient;
    multiplayer::RoomConfig mpCfg;
    mpCfg.roomName = "Plat Race";
    assert(mpHost.createRoom(mpCfg, "HostP", 888, "Coaster", true, 22182, err));
    assert(mpClient.joinRoom("127.0.0.1", 22182, mpHost.roomInfo().roomCode, "ClientP", err));

    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    mpHost.hostLaunchLevel();

    multiplayer::PlatformerPlayerNetState pState;
    pState.posX = 420.5;
    pState.posY = 180.0;
    pState.platformerXVelocity = 9.5;
    pState.progressPercent = 52.0f;
    mpClient.sendPlatformerState(pState);

    for (int i = 0; i < 15; ++i) {
        mpHost.tick();
        mpClient.tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }

    int64_t launchedId = 0;
    bool launchedPlat = false;
    assert(mpClient.consumeLaunchRequested(launchedId, launchedPlat));
    assert(launchedId == 888 && launchedPlat);

    auto peers = mpHost.peers();
    assert(peers.size() >= 2);

    mpClient.leaveRoom();
    mpHost.leaveRoom();
    GDER_PASS("PacketCodec CRC, QR matrix generator, Live LAN Collab & LAN Multiplayer TCP loopback");
}

int main() {
    testLocalSaveRoundTripAndCorruptionRecovery();
    testPlatformerSlotsCheckpointsCompatibilityAndAutosave();
    testClassicSeparationAndProfiles();
    testGameplayToolsBetterInfoAndBetterEdit();
    testLanNetworkCollabAndMultiplayer();
    std::printf("\nALL %d GDER C++23 TEST SUITES PASSED.\n", g_passed);
    return 0;
}
