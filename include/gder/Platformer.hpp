#pragma once

#include "gder/Types.hpp"
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace gder::platformer {

struct CompatibilityCheckResult {
    SaveCompatibilityStatus status = SaveCompatibilityStatus::Compatible;
    bool safeToLoad = true;
    std::string summary;
    std::vector<std::string> warnings;
    std::vector<std::string> honestLimitations;
};

struct LevelFilterOptions {
    std::string searchQuery;
    bool onlyWithSaves = false;
    bool onlyCompleted = false;
    enum class SortBy {
        Recent = 0,
        Name = 1,
        BestPercent = 2,
        SlotCount = 3
    } sortBy = SortBy::Recent;
};

class PlatformerSaveService {
public:
    static CompatibilityCheckResult checkCompatibility(
        const PlatformerSaveSlot& slot,
        int64_t currentLevelId,
        std::string_view currentLevelHash,
        std::string_view currentGameVersion,
        const std::vector<std::string>& currentModsSignature
    );

    static PlatformerSaveSlot& saveToSlot(
        GderProfile& profile,
        const PlatformerSaveSlot& snapshot,
        uint32_t targetSlotIndex,
        bool allowOverwrite = true
    );

    static std::optional<PlatformerSaveSlot> getSlot(
        const GderProfile& profile,
        int64_t levelId,
        uint64_t slotId
    );

    static bool renameSlot(GderProfile& profile, int64_t levelId, uint64_t slotId, std::string_view newName);
    static bool deleteSlot(GderProfile& profile, int64_t levelId, uint64_t slotId);
    static std::optional<PlatformerSaveSlot> createSlotBackup(GderProfile& profile, int64_t levelId, uint64_t slotId);
    static bool restoreSlotBackup(GderProfile& profile, int64_t levelId, uint64_t backupSlotId, uint32_t targetSlotIndex);
};

class PlatformerCheckpointService {
public:
    static PlatformerCheckpointData& addCheckpoint(
        GderProfile& profile,
        int64_t levelId,
        std::string_view levelName,
        const PlatformerCheckpointData& cp
    );

    static bool renameCheckpoint(GderProfile& profile, int64_t levelId, uint64_t checkpointId, std::string_view newName);
    static bool deleteCheckpoint(GderProfile& profile, int64_t levelId, uint64_t checkpointId);
    static std::vector<PlatformerCheckpointData> listCheckpoints(const GderProfile& profile, int64_t levelId);
    static std::optional<PlatformerCheckpointData> getCheckpointByIndex(const GderProfile& profile, int64_t levelId, size_t index);
    static std::optional<PlatformerCheckpointData> quickSwitch(
        const GderProfile& profile,
        int64_t levelId,
        uint64_t currentCheckpointId,
        int delta
    );
};

class PlatformerManager {
public:
    static std::vector<const PlatformerLevelRecord*> queryLevels(
        const GderProfile& profile,
        const LevelFilterOptions& filter
    );

    static bool deleteAllLevelSaves(GderProfile& profile, int64_t levelId);
    static bool exportLevelSaves(
        const GderProfile& profile,
        int64_t levelId,
        const std::filesystem::path& outFile,
        std::string& outError
    );
    static bool importLevelSaves(
        GderProfile& profile,
        const std::filesystem::path& inFile,
        std::string& outError
    );
};

class PlatformerProgressTracker {
public:
    static void recordAttempt(GderProfile& profile, int64_t levelId, std::string_view levelName);
    static void recordRunProgress(
        GderProfile& profile,
        int64_t levelId,
        std::string_view levelName,
        float percent,
        double elapsedSeconds,
        bool completed
    );
    static void recordResume(GderProfile& profile, int64_t levelId, std::string_view slotName, float percent);
    static void recordCheckpointCreated(GderProfile& profile, std::string_view locationLabel);
};

// Non-blocking background autosave worker: game thread posts immutable snapshots in O(1),
// worker serializes & flushes atomically off the render/physics thread.
class PlatformerAutosaveWorker {
public:
    using PersistCallback = std::function<bool(const PlatformerSaveSlot& snapshot, std::string& outError)>;

    explicit PlatformerAutosaveWorker(PersistCallback persistCb);
    ~PlatformerAutosaveWorker();

    PlatformerAutosaveWorker(const PlatformerAutosaveWorker&) = delete;
    PlatformerAutosaveWorker& operator=(const PlatformerAutosaveWorker&) = delete;

    void start();
    void stop();

    void setInterval(AutosaveInterval interval) noexcept;
    AutosaveInterval interval() const noexcept;

    // Called from GD update loop (non-blocking). Returns true if interval elapsed and snapshot requested.
    bool shouldTriggerPeriodic(double dtSeconds) noexcept;
    void resetTimer() noexcept;

    // Enqueues snapshot without blocking the main thread
    void enqueueSnapshot(PlatformerSaveSlot snapshot, bool checkpointTrigger = false);

    uint64_t completedSavesCount() const noexcept { return m_completedSaves.load(); }
    uint64_t failedSavesCount() const noexcept { return m_failedSaves.load(); }
    std::string lastError() const;

private:
    void workerLoop();

    PersistCallback m_persistCb;
    std::atomic<AutosaveInterval> m_interval{AutosaveInterval::Sec30};
    double m_accumulatedSec = 0.0;

    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::vector<PlatformerSaveSlot> m_queue;
    std::string m_lastError;
    bool m_running = false;
    bool m_stopRequested = false;
    std::thread m_worker;

    std::atomic<uint64_t> m_completedSaves{0};
    std::atomic<uint64_t> m_failedSaves{0};
};

double intervalToSeconds(AutosaveInterval interval) noexcept;

} // namespace gder::platformer
