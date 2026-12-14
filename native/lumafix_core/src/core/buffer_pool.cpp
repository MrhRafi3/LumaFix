#include "buffer_pool.h"

#include <algorithm>

namespace lumafix {

BufferPool& BufferPool::instance() {
    static BufferPool pool;
    return pool;
}

std::vector<uint8_t> BufferPool::acquire(size_t min_bytes) {
    if (min_bytes == 0) {
        return {};
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        // Find smallest cached buffer >= min_bytes (best-fit)
        int best_idx = -1;
        size_t best_cap = SIZE_MAX;
        for (size_t i = 0; i < free_buffers_.size(); ++i) {
            const size_t cap = free_buffers_[i].capacity();
            if (cap >= min_bytes && cap < best_cap) {
                best_cap = cap;
                best_idx = static_cast<int>(i);
            }
        }
        if (best_idx >= 0) {
            std::vector<uint8_t> out = std::move(free_buffers_[static_cast<size_t>(best_idx)]);
            cached_bytes_ -= out.capacity();
            free_buffers_.erase(free_buffers_.begin() + best_idx);
            out.resize(min_bytes);
            return out;
        }
    }

    std::vector<uint8_t> fresh(min_bytes);
    return fresh;
}

void BufferPool::release(std::vector<uint8_t>&& buf) {
    const size_t cap = buf.capacity();
    if (cap == 0 || cap > kMaxSingleBufferBytes) {
        return; // Destroy oversized buffers immediately
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (cached_bytes_ + cap > kMaxCachedPoolBytes) {
        // Evict smallest buffer if needed, or simply drop
        return;
    }
    cached_bytes_ += cap;
    free_buffers_.push_back(std::move(buf));
}

void BufferPool::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    free_buffers_.clear();
    cached_bytes_ = 0;
}

} // namespace lumafix
