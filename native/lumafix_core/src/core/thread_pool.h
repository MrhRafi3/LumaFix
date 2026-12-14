#ifndef LUMAFIX_CORE_THREAD_POOL_H
#define LUMAFIX_CORE_THREAD_POOL_H

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace lumafix {

/**
 * Bounded mobile-safe thread pool for parallel row-strip image processing.
 * Avoids oversubscription by capping worker count at [2 .. 6].
 */
class ThreadPool {
public:
    static ThreadPool& instance();

    int thread_count() const { return static_cast<int>(workers_.size()) + 1; }

    /**
     * Executes `fn(y_start, y_end)` across row strips [0, height).
     * Returns true if completed, false if cancelled via `cancel_gen != expected_gen`.
     */
    template <typename Fn>
    bool parallel_for_rows(
        int32_t height,
        int32_t min_rows_per_chunk,
        const std::atomic<uint64_t>* cancel_gen,
        uint64_t expected_gen,
        Fn&& fn
    ) {
        if (height <= 0) return true;
        if (cancel_gen && cancel_gen->load(std::memory_order_acquire) != expected_gen) {
            return false;
        }

        const int total_threads = thread_count();
        const int32_t chunk_rows = std::max<int32_t>(1, min_rows_per_chunk);
        const int32_t max_chunks = (height + chunk_rows - 1) / chunk_rows;

        if (total_threads <= 1 || max_chunks <= 1 || workers_.empty()) {
            // Single-threaded fast path with periodic cancellation check
            for (int32_t y0 = 0; y0 < height; y0 += chunk_rows) {
                if (cancel_gen && cancel_gen->load(std::memory_order_acquire) != expected_gen) {
                    return false;
                }
                const int32_t y1 = std::min(height, y0 + chunk_rows);
                fn(y0, y1);
            }
            return true;
        }

        // Aim for ~2x chunks per thread for good load balancing without excessive scheduling overhead
        const int32_t target_chunks = std::min(max_chunks, total_threads * 3);
        const int32_t strip_size = std::max<int32_t>(1, (height + target_chunks - 1) / target_chunks);
        const int32_t num_tasks = (height + strip_size - 1) / strip_size;

        std::atomic<int32_t> next_task{0};
        std::atomic<bool> cancelled{false};

        dispatch_and_wait(num_tasks, [&](int /*worker_idx*/) {
            while (true) {
                if (cancel_gen && cancel_gen->load(std::memory_order_acquire) != expected_gen) {
                    cancelled.store(true, std::memory_order_relaxed);
                    return;
                }
                const int32_t task_idx = next_task.fetch_add(1, std::memory_order_relaxed);
                if (task_idx >= num_tasks) return;

                const int32_t y0 = task_idx * strip_size;
                const int32_t y1 = std::min(height, y0 + strip_size);
                fn(y0, y1);
            }
        });

        if (cancelled.load(std::memory_order_relaxed)) {
            return false;
        }
        if (cancel_gen && cancel_gen->load(std::memory_order_acquire) != expected_gen) {
            return false;
        }
        return true;
    }

    template <typename Fn>
    void parallel_for_rows(int32_t height, int32_t min_rows_per_chunk, Fn&& fn) {
        parallel_for_rows(height, min_rows_per_chunk, nullptr, 0, std::forward<Fn>(fn));
    }

private:
    ThreadPool();
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    void dispatch_and_wait(int32_t num_tasks, const std::function<void(int)>& body);
    void worker_loop(int worker_idx);

    std::vector<std::thread> workers_;
    std::mutex mutex_;
    std::condition_variable cv_work_;
    std::condition_variable cv_done_;

    const std::function<void(int)>* active_body_ = nullptr;
    uint64_t job_epoch_ = 0;
    int32_t active_workers_remaining_ = 0;
    bool stopping_ = false;
};

} // namespace lumafix

#endif // LUMAFIX_CORE_THREAD_POOL_H
