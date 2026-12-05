cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

project(GDER-MOD VERSION 1.0.0 LANGUAGES CXX)

option(GDER_BUILD_TESTS "Build standalone host C++23 unit tests without Geode SDK" OFF)

set(GDER_CORE_SOURCES
    src/utils/CRC32.cpp
    src/utils/AtomicFile.cpp
    src/utils/LevelHash.cpp
    src/utils/QRGenerator.cpp
    src/save/LocalSave.cpp
    src/save/SaveMigration.cpp
    src/save/SaveValidator.cpp
    src/save/BackupManager.cpp
    src/save/SaveManager.cpp
    src/platformer/PlatformerSave.cpp
    src/platformer/PlatformerCheckpoint.cpp
    src/platformer/PlatformerManager.cpp
    src/platformer/PlatformerProgress.cpp
    src/platformer/PlatformerAutosave.cpp
    src/classic/ClassicSave.cpp
    src/core/GderEngine.cpp
    src/profiles/ProfileManager.cpp
    src/gameplay/GameplayTools.cpp
    src/better_info/InfoCollector.cpp
    src/better_edit/HistoryStack.cpp
    src/editor/EditorProjectManager.cpp
    src/network/PacketCodec.cpp
    src/network/SocketTransport.cpp
    src/editor_collab/CollabSession.cpp
    src/multiplayer/MultiplayerSession.cpp
)

if (GDER_BUILD_TESTS)
    add_library(gder_core STATIC ${GDER_CORE_SOURCES})
    target_include_directories(gder_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
    enable_testing()
    add_executable(gder_tests tests/test_gder_core.cpp)
    target_link_libraries(gder_tests PRIVATE gder_core pthread)
    add_test(NAME gder_core_tests COMMAND gder_tests)
else()
    set(CMAKE_CXX_VISIBILITY_PRESET hidden)

    set(GDER_MOD_SOURCES
        ${GDER_CORE_SOURCES}
        src/main.cpp
        src/gameplay/GameplayHooks.cpp
        src/better_info/BetterInfoHooks.cpp
        src/better_edit/BetterEditHooks.cpp
        src/ui/GderOverlayPopup.cpp
        src/ui/PlatformerPopup.cpp
        src/ui/SaveManagerPopup.cpp
        src/ui/LanPopups.cpp
        src/ui/HudOverlay.cpp
    )

    add_library(${PROJECT_NAME} SHARED ${GDER_MOD_SOURCES})
    target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_definitions(${PROJECT_NAME} PRIVATE GDER_GEODE_BUILD=1)

    if (NOT DEFINED ENV{GEODE_SDK})
        message(FATAL_ERROR "Unable to find Geode SDK! Define GEODE_SDK or use -DGDER_BUILD_TESTS=ON for unit tests.")
    endif()

    add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
    setup_geode_mod(${PROJECT_NAME})
endif()
