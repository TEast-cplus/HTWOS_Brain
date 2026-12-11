#include "htwos/model/inference_scheduler.hpp"

#include <chrono>
#include <cstdlib>

namespace htwos::model {

InferenceScheduler::InferenceScheduler(int max_concurrent)
    : m_max_concurrent(max_concurrent > 0 ? max_concurrent : 2)
{
    if (const char* env = std::getenv("HTWOS_MODEL_MAX_CONCURRENT")) {
        const int parsed = std::atoi(env);
        if (parsed > 0) {
            m_max_concurrent = parsed;
        }
    }
}

bool InferenceScheduler::acquire(int priority, int wait_ms)
{
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(wait_ms);
    std::unique_lock lock(m_mutex);
    (void)priority;
    while (m_active >= m_max_concurrent) {
        if (m_cv.wait_until(lock, deadline) == std::cv_status::timeout) {
            return false;
        }
    }
    ++m_active;
    return true;
}

void InferenceScheduler::release()
{
    {
        std::lock_guard lock(m_mutex);
        if (m_active > 0) {
            --m_active;
        }
    }
    m_cv.notify_one();
}

int InferenceScheduler::activeJobs() const
{
    std::lock_guard lock(m_mutex);
    return m_active;
}

}  // namespace htwos::model