#ifndef LUMAFIX_CORE_BUFFER_POOL_H
#define LUMAFIX_CORE_BUFFER_POOL_H

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace lumafix {

/**
 * Thread-safe reusable scratch buffer pool to eliminate per-frame heap allocations.
 * Hard-capped at 64 MB total cached memory; oversized (> 32 MB) buffers are freed on release.
 */
class BufferPool {
public:
    static BufferPool& instance();

    std::vector<uint8_t> acquire(size_t min_bytes);
    void release(std::vector<uint8_t>&& buf);
    void clear();

private:
    BufferPool() = default;
    ~BufferPool() = default;

    static constexpr size_t kMaxCachedPoolBytes = 64ULL * 1024ULL * 1024ULL;
    static constexpr size_t kMaxSingleBufferBytes = 32ULL * 1024ULL * 1024ULL;

    std::mutex mutex_;
    std::vector<std::vector<uint8_t>> free_buffers_;
    size_t cached_bytes_ = 0;
};

/**
 * RAII wrapper that automatically returns a scratch buffer to BufferPool on scope exit.
 */
class ScopedScratchBuffer {
public:
    explicit ScopedScratchBuffer(size_t min_bytes)
        : buf_(BufferPool::instance().acquire(min_bytes)) {}

    ~ScopedScratchBuffer() {
        BufferPool::instance().release(std::move(buf_));
    }

    ScopedScratchBuffer(const ScopedScratchBuffer&) = delete;
    ScopedScratchBuffer& operator=(const ScopedScratchBuffer&) = delete;

    uint8_t* data() { return buf_.data(); }
    const uint8_t* data() const { return buf_.data(); }
    size_t size() const { return buf_.size(); }

private:
    std::vector<uint8_t> buf_;
};

} // namespace lumafix

#endif // LUMAFIX_CORE_BUFFER_POOL_H
