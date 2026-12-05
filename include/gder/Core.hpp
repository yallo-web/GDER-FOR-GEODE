#pragma once

#include "gder/Types.hpp"
#include "gder/Save.hpp"
#include "gder/Platformer.hpp"
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace gder::core {

struct RuntimeTelemetry {
    float fps = 60.0f;
    float tps = 240.0f;
    uint64_t ramUsageKb = 0;
    uint64_t netBytesSent = 0;
    uint64_t netBytesRecv = 0;
    uint32_t netPingMs = 0;
};

class PerformanceMonitor {
public:
    void recordFrameDelta(float dtSeconds);
    void setNetworkStats(uint64_t sent, uint64_t recv, uint32_t pingMs);
    void sampleProcessMemory();
    RuntimeTelemetry snapshot() const;

    void pushDebugLog(std::string_view line);
    std::vector<std::string> recentDebugLogs(size_t maxCount = 50) const;

private:
    mutable std::mutex m_mutex;
    RuntimeTelemetry m_telemetry;
    float m_fpsAccum = 0.0f;
    int m_fpsFrames = 0;
    std::deque<std::string> m_logs;
};

class GderEngine {
public:
    static GderEngine& instance();

    void initialize(const std::filesystem::path& saveDir);
    void shutdown();

    bool isInitialized() const noexcept { return m_initialized; }
    const std::filesystem::path& saveDir() const noexcept { return m_saveDir; }

    // Thread-safe access to LocalSaveFile & active profile
    template <typename Fn>
    auto withState(Fn&& fn) {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        return fn(m_saveData);
    }

    template <typename Fn>
    auto withActiveProfile(Fn&& fn) {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        return fn(activeProfileUnlocked());
    }

    bool flushSave(std::string& outError);
    void enqueuePlatformerAutosave(const PlatformerSaveSlot& snapshot, bool checkpointTrigger);

    save::SaveManager& saveManager() { return *m_saveManager; }
    platformer::PlatformerAutosaveWorker& autosaveWorker() { return *m_autosaveWorker; }
    PerformanceMonitor& perf() { return m_perf; }

    std::string lastStartupNotice() const;

private:
    GderEngine() = default;
    GderProfile& activeProfileUnlocked();

    bool m_initialized = false;
    std::filesystem::path m_saveDir;
    mutable std::mutex m_stateMutex;
    LocalSaveFile m_saveData;
    std::string m_startupNotice;
    std::unique_ptr<save::SaveManager> m_saveManager;
    std::unique_ptr<platformer::PlatformerAutosaveWorker> m_autosaveWorker;
    PerformanceMonitor m_perf;
};

} // namespace gder::core
