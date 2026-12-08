#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace rare::dsp
{

/**
 * Lock-free, wait-free single-producer / single-consumer ring buffer.
 * Safe for audio-thread producer -> UI/analysis-thread consumer with zero allocations.
 */
template <typename T, size_t Capacity>
class LockFreeSpscQueue
{
    static_assert ((Capacity >= 2) && ((Capacity & (Capacity - 1)) == 0),
                   "LockFreeSpscQueue Capacity must be a power of two >= 2");
    static_assert (std::is_trivially_copyable_v<T>,
                   "LockFreeSpscQueue element type must be trivially copyable");

public:
    LockFreeSpscQueue() = default;

    void reset() noexcept
    {
        writeIndex.store (0, std::memory_order_relaxed);
        readIndex.store (0, std::memory_order_relaxed);
    }

    bool push (const T& item) noexcept
    {
        const auto w = writeIndex.load (std::memory_order_relaxed);
        const auto next = (w + 1) & kMask;
        if (next == readIndex.load (std::memory_order_acquire))
            return false; // full

        buffer[w] = item;
        writeIndex.store (next, std::memory_order_release);
        return true;
    }

    bool pop (T& outItem) noexcept
    {
        const auto r = readIndex.load (std::memory_order_relaxed);
        if (r == writeIndex.load (std::memory_order_acquire))
            return false; // empty

        outItem = buffer[r];
        readIndex.store ((r + 1) & kMask, std::memory_order_release);
        return true;
    }

    size_t popBatch (T* dest, size_t maxCount) noexcept
    {
        size_t count = 0;
        while (count < maxCount && pop (dest[count]))
            ++count;
        return count;
    }

    size_t sizeApprox() const noexcept
    {
        const auto w = writeIndex.load (std::memory_order_acquire);
        const auto r = readIndex.load (std::memory_order_acquire);
        return (w - r) & kMask;
    }

private:
    static constexpr size_t kMask = Capacity - 1;
    std::array<T, Capacity> buffer {};
    alignas (64) std::atomic<size_t> writeIndex { 0 };
    alignas (64) std::atomic<size_t> readIndex { 0 };
};

/**
 * Wait-free single-writer / lock-free reader Seqlock for small trivially copyable snapshots.
 * Audio thread writes without ever blocking or allocating; UI thread always reads a consistent copy.
 */
template <typename T>
class SeqlockBox
{
    static_assert (std::is_trivially_copyable_v<T>, "SeqlockBox requires a trivially copyable type");

public:
    void write (const T& value) noexcept
    {
        const auto s = sequence.load (std::memory_order_relaxed);
        sequence.store (s + 1, std::memory_order_release); // odd = write in progress
        data = value;
        sequence.store (s + 2, std::memory_order_release); // even = stable
    }

    T read() const noexcept
    {
        T copy {};
        for (int attempt = 0; attempt < 64; ++attempt)
        {
            const auto s1 = sequence.load (std::memory_order_acquire);
            if ((s1 & 1u) != 0u)
                continue;
            copy = data;
            std::atomic_thread_fence (std::memory_order_acquire);
            const auto s2 = sequence.load (std::memory_order_relaxed);
            if (s1 == s2)
                return copy;
        }
        return copy;
    }

private:
    alignas (64) std::atomic<uint64_t> sequence { 0 };
    T data {};
};

} // namespace rare::dsp
