# GDER MOD ULTIMATE — Testing Report

## 1. Host C++23 Core & Integration Tests (`g++ -std=c++23 -Wall -Wextra -Werror`)
Executed against real `GDER-MOD/src/*` implementations and `GDER-MOD/tests/test_gder_core.cpp`:

- **[PASS] LocalSave round-trip, atomic write, CRC validation & backup recovery**
  - Verified 24-byte `GDER` v2 binary header, `META`/`PROF` section directory, per-section & whole-payload CRC32 checksums, temp-file atomic replacement, manual backup creation, intentional byte corruption detection, and automatic recovery from backup without deleting damaged `local.save`.
- **[PASS] Platformer independent slots, unlimited checkpoints, compatibility check & non-blocking autosave**
  - Verified per-level slot isolation (Level 101 slots do not overwrite Level 202 slots), unlimited checkpoints (`8` checkpoints created with no 5-slot cap, wrap-around quick-switch), `computeLevelDataHash` mismatch blocking (`LevelVersionMismatch`), and off-thread `PlatformerAutosaveWorker` persistence.
- **[PASS] Classic Save isolation and multi-profile switching**
  - Verified Classic practice checkpoints and attempt history stay isolated from Platformer records, and switching profiles preserves each profile's independent saves and configurations.
- **[PASS] GameplayTools search/reset, BetterInfo local enrichment, and BetterEdit Undo/Redo & transforms**
  - Verified feature search, toggle mutation, defaults reset, box mass-selection, group translation, and `HistoryStack` undo/redo.
- **[PASS] PacketCodec CRC, QR matrix generator, Live LAN Collab & LAN Multiplayer TCP loopback**
  - Verified `25x25` Reed-Solomon QR matrix generation, `gder://` URI parsing, and live POSIX TCP loopback sockets between host and client sessions for both `CollabSession` (Platformer delta sync) and `MultiplayerSession` (`hostLaunchLevel` + `sendPlatformerState`).

## 2. Geode Android Hook & UI Layer Status
- `src/main.cpp`, `src/gameplay/GameplayHooks.cpp`, `src/better_info/BetterInfoHooks.cpp`, `src/better_edit/BetterEditHooks.cpp`, and `src/ui/*.cpp` target Geode SDK v5.0.0 (`C++23`, `geode::Popup::init`, `CCArrayExt`) for Geometry Dash `2.2081` (`android64` & `android32`).
- **Environment note**: Android NDK and Geode SDK are not pre-installed in this Linux container, so `GDER-MOD.geode` binary linking is executed in `.github/workflows/build.yml` via `geode-sdk/build-geode-mod@main` (`geode build -p android64` / `android32`). No fake `.geode` archive was fabricated.
