# GDER MOD ULTIMATE (Android Geode Mod for GD 2.2081)

GDER MOD ULTIMATE is a unified C++23 Geode SDK v5.0.0 modification for **Geometry Dash 2.2081 on Android (ARM64 & ARM32)**.

## Key Systems
1. **Platformer Save & Continue Platformer** (`local.save`): Full Platformer state capture & restoration (Player 1/2 physics, velocity, form, gravity, scale, dual, camera, item counters, active groups), unlimited checkpoints, independent multi-slot saves per level, compatibility verification (level hash, GD version, save format version), and a non-blocking background autosave thread (`15s`, `30s`, `60s`, `120s`, `CheckpointOnly`, `ManualOnly`).
2. **Classic Mode Save**: Strictly separated practice checkpoints, attempt history, and run stats.
3. **Gameplay Tools**: Original Android-first Mega-Hack-inspired Practice Tools, Game Customization, Visual Tools, Speedhack, FPS/TPS/RAM HUD, and per-level overrides.
4. **Better Info**: Extended level, user profile, and dedicated Platformer metadata without fabricating missing server data.
5. **Better Edit**: Mass selection, group transforms, alignment, search, favorites, full Undo/Redo `HistoryStack`, and Platformer Editor support.
6. **LAN Editor Collab & LAN Multiplayer**: Serverless Wi-Fi / Hotspot / Router TCP + UDP discovery networking with QR room codes (`25x25` Reed-Solomon QR matrix), object locking, shared cursors, and separated Classic vs Platformer multiplayer physics sync.
7. **Profiles & Save Manager**: Isolated local profiles, atomic temp-file writes, CRC32 per-section & payload validation, automatic backup rotation & recovery, and read-only Geometry Dash local save snapshots.

## Building `.geode` for Android
Push to GitHub and run `.github/workflows/build.yml` (`workflow_dispatch` or `push`), or build locally with Geode CLI & Android NDK:
```bash
cd GDER-MOD
geode build -p android64
```
Host C++23 unit tests (no Geode SDK required):
```bash
cmake -S GDER-MOD -B build-tests -DGDER_BUILD_TESTS=ON
cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
```
