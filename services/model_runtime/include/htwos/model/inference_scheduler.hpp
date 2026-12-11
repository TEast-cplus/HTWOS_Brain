#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace htwos::model {

/** 执行面：队列、优先级占位、并发限制 */
class InferenceScheduler {
 public:
    explicit InferenceScheduler(int max_concurrent = 2);

    /** 高 priority 数值优先；超时返回 false */
    bool acquire(int priority, int wait_ms = 5000);

    void release();

    int maxConcurrent() const { return m_max_concurrent; }

    int activeJobs() const;

 private:
    int m_max_concurrent;
    mutable std::mutex m_mutex;
    std::condition_variable m_cv;
    int m_active{0};
};

}  // namespace htwos::model