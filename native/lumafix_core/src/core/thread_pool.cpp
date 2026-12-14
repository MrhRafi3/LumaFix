#include "thread_pool.h"

namespace lumafix {

ThreadPool& ThreadPool::instance() {
    static ThreadPool pool;
    return pool;
}

ThreadPool::ThreadPool() {
    unsigned int hw = std::thread::hardware_concurrency();
    if (hw == 0) hw = 4;
    // Cap total threads (calling thread + workers) at 6 for mobile thermal/memory safety
    const int total_threads = std::clamp(static_cast<int>(hw), 2, 6);
    const int num_workers = total_threads - 1;

    workers_.reserve(static_cast<size_t>(num_workers));
    for (int i = 0; i < num_workers; ++i) {
        workers_.emplace_back(&ThreadPool::worker_loop, this, i + 1);
    }
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        ++job_epoch_;
    }
    cv_work_.notify_all();
    for (auto& w : workers_) {
        if (w.joinable()) {
            w.join();
        }
    }
}

void ThreadPool::worker_loop(int worker_idx) {
    uint64_t seen_epoch = 0;
    while (true) {
        const std::function<void(int)>* body = nullptr;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_work_.wait(lock, [&] {
                return stopping_ || (job_epoch_ != seen_epoch && active_body_ != nullptr);
            });
            if (stopping_) return;
            seen_epoch = job_epoch_;
            body = active_body_;
        }

        (*body)(worker_idx);

        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (--active_workers_remaining_ == 0) {
                cv_done_.notify_one();
            }
        }
    }
}

void ThreadPool::dispatch_and_wait(int32_t num_tasks, const std::function<void(int)>& body) {
    // Run serially if workers cannot help
    if (workers_.empty() || num_tasks <= 1) {
        body(0);
        return;
    }

    // Serialize concurrent external callers so a single shared pool never deadlocks
    static std::mutex dispatch_serialize_mutex;
    std::lock_guard<std::mutex> serialize_lock(dispatch_serialize_mutex);

    {
        std::lock_guard<std::mutex> lock(mutex_);
        active_body_ = &body;
        active_workers_remaining_ = static_cast<int32_t>(workers_.size());
        ++job_epoch_;
    }
    cv_work_.notify_all();

    // Calling thread participates as worker 0
    body(0);

    {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_done_.wait(lock, [&] { return active_workers_remaining_ == 0; });
        active_body_ = nullptr;
    }
}

} // namespace lumafix
