#include "gder/Platformer.hpp"

namespace gder::platformer {

double intervalToSeconds(AutosaveInterval interval) noexcept {
    switch (interval) {
        case AutosaveInterval::Sec15: return 15.0;
        case AutosaveInterval::Sec30: return 30.0;
        case AutosaveInterval::Sec60: return 60.0;
        case AutosaveInterval::Sec120: return 120.0;
        case AutosaveInterval::CheckpointOnly:
        case AutosaveInterval::ManualOnly:
        default:
            return -1.0;
    }
}

PlatformerAutosaveWorker::PlatformerAutosaveWorker(PersistCallback persistCb)
    : m_persistCb(std::move(persistCb)) {}

PlatformerAutosaveWorker::~PlatformerAutosaveWorker() {
    stop();
}

void PlatformerAutosaveWorker::start() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_running) return;
    m_stopRequested = false;
    m_running = true;
    m_worker = std::thread(&PlatformerAutosaveWorker::workerLoop, this);
}

void PlatformerAutosaveWorker::stop() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_running) return;
        m_stopRequested = true;
    }
    m_cv.notify_all();
    if (m_worker.joinable()) {
        m_worker.join();
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    m_running = false;
}

void PlatformerAutosaveWorker::setInterval(AutosaveInterval interval) noexcept {
    m_interval.store(interval);
    m_accumulatedSec = 0.0;
}

AutosaveInterval PlatformerAutosaveWorker::interval() const noexcept {
    return m_interval.load();
}

bool PlatformerAutosaveWorker::shouldTriggerPeriodic(double dtSeconds) noexcept {
    const double target = intervalToSeconds(m_interval.load());
    if (target <= 0.0) return false;
    m_accumulatedSec += dtSeconds;
    if (m_accumulatedSec >= target) {
        m_accumulatedSec = 0.0;
        return true;
    }
    return false;
}

void PlatformerAutosaveWorker::resetTimer() noexcept {
    m_accumulatedSec = 0.0;
}

void PlatformerAutosaveWorker::enqueueSnapshot(PlatformerSaveSlot snapshot, bool checkpointTrigger) {
    const auto mode = m_interval.load();
    if (mode == AutosaveInterval::ManualOnly) return;
    if (mode == AutosaveInterval::CheckpointOnly && !checkpointTrigger) return;

    snapshot.isAutosave = true;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        // Coalesce pending autosaves for the same level to avoid backlog on slow Android storage
        if (!m_queue.empty() && m_queue.back().levelId == snapshot.levelId) {
            m_queue.back() = std::move(snapshot);
        } else {
            m_queue.push_back(std::move(snapshot));
        }
    }
    m_cv.notify_one();
}

std::string PlatformerAutosaveWorker::lastError() const {
    std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(m_mutex));
    return m_lastError;
}

void PlatformerAutosaveWorker::workerLoop() {
    while (true) {
        std::vector<PlatformerSaveSlot> batch;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this]() { return m_stopRequested || !m_queue.empty(); });
            if (m_stopRequested && m_queue.empty()) break;
            batch.swap(m_queue);
        }

        for (const auto& snap : batch) {
            std::string err;
            if (m_persistCb && m_persistCb(snap, err)) {
                m_completedSaves.fetch_add(1);
            } else {
                m_failedSaves.fetch_add(1);
                std::lock_guard<std::mutex> lock(m_mutex);
                m_lastError = err.empty() ? "Autosave persist callback failed" : err;
            }
        }
    }
}

} // namespace gder::platformer
