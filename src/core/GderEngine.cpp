#include "gder/Core.hpp"
#include "gder/Profiles.hpp"
#include "gder/Utils.hpp"

#include <fstream>
#include <string>

namespace gder::core {

void PerformanceMonitor::recordFrameDelta(float dtSeconds) {
    if (dtSeconds <= 0.0f) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    m_fpsAccum += dtSeconds;
    m_fpsFrames += 1;
    if (m_fpsAccum >= 0.5f) {
        m_telemetry.fps = static_cast<float>(m_fpsFrames) / m_fpsAccum;
        m_fpsAccum = 0.0f;
        m_fpsFrames = 0;
    }
}

void PerformanceMonitor::setNetworkStats(uint64_t sent, uint64_t recv, uint32_t pingMs) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_telemetry.netBytesSent = sent;
    m_telemetry.netBytesRecv = recv;
    m_telemetry.netPingMs = pingMs;
}

void PerformanceMonitor::sampleProcessMemory() {
    uint64_t rssKb = 0;
#if defined(__linux__) || defined(__ANDROID__)
    std::ifstream ifs("/proc/self/statm");
    uint64_t sizePages = 0;
    uint64_t rssPages = 0;
    if (ifs >> sizePages >> rssPages) {
        rssKb = rssPages * 4ULL; // 4KB typical page size
    }
#endif
    std::lock_guard<std::mutex> lock(m_mutex);
    m_telemetry.ramUsageKb = rssKb;
}

RuntimeTelemetry PerformanceMonitor::snapshot() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_telemetry;
}

void PerformanceMonitor::pushDebugLog(std::string_view line) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_logs.push_back("[" + utils::formatTimestamp(utils::currentEpochSeconds()) + "] " + std::string(line));
    while (m_logs.size() > 200) {
        m_logs.pop_front();
    }
}

std::vector<std::string> PerformanceMonitor::recentDebugLogs(size_t maxCount) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<std::string> out;
    const size_t start = m_logs.size() > maxCount ? m_logs.size() - maxCount : 0;
    for (size_t i = start; i < m_logs.size(); ++i) {
        out.push_back(m_logs[i]);
    }
    return out;
}

GderEngine& GderEngine::instance() {
    static GderEngine inst;
    return inst;
}

void GderEngine::initialize(const std::filesystem::path& saveDir) {
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        if (m_initialized) return;
        m_saveDir = saveDir;
        m_saveManager = std::make_unique<save::SaveManager>(saveDir);
        m_saveManager->loadOrInitialize(m_saveData, m_startupNotice);
        m_initialized = true;
    }

    m_perf.pushDebugLog("GDER Engine initialized: " + m_startupNotice);

    m_autosaveWorker = std::make_unique<platformer::PlatformerAutosaveWorker>(
        [this](const PlatformerSaveSlot& snap, std::string& outErr) -> bool {
            LocalSaveFile copyToFlush;
            {
                std::lock_guard<std::mutex> lock(m_stateMutex);
                auto& prof = activeProfileUnlocked();
                platformer::PlatformerSaveService::saveToSlot(prof, snap, snap.slotIndex, true);
                copyToFlush = m_saveData;
            }
            return m_saveManager->saveAll(copyToFlush, outErr);
        }
    );

    withActiveProfile([this](GderProfile& prof) {
        m_autosaveWorker->setInterval(prof.gameplay.platformerAutosave);
    });
    m_autosaveWorker->start();
}

void GderEngine::shutdown() {
    if (m_autosaveWorker) {
        m_autosaveWorker->stop();
        m_autosaveWorker.reset();
    }
    std::string err;
    flushSave(err);
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_initialized = false;
}

GderProfile& GderEngine::activeProfileUnlocked() {
    return profiles::ProfileManager::getActiveProfile(m_saveData);
}

bool GderEngine::flushSave(std::string& outError) {
    LocalSaveFile copy;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        if (!m_initialized || !m_saveManager) {
            outError = "GderEngine not initialized";
            return false;
        }
        copy = m_saveData;
    }
    return m_saveManager->saveAll(copy, outError);
}

void GderEngine::enqueuePlatformerAutosave(const PlatformerSaveSlot& snapshot, bool checkpointTrigger) {
    if (m_autosaveWorker) {
        m_autosaveWorker->enqueueSnapshot(snapshot, checkpointTrigger);
    }
}

std::string GderEngine::lastStartupNotice() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_startupNotice;
}

} // namespace gder::core
