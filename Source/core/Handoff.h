#pragma once

#include <atomic>
#include <memory>

namespace strata
{
// Hands heavy objects (captures, convolvers) from one loading thread to the audio thread
// without locks or allocation on the audio side. The audio thread never deletes: objects it is
// done with go to a trash slot that the loading thread empties.
//
// Writer thread: post(), collect(). Audio thread: take(), retire().
template <class T>
class Handoff
{
public:
    Handoff() = default;
    Handoff (const Handoff&) = delete;
    Handoff& operator= (const Handoff&) = delete;

    ~Handoff()
    {
        delete pending.exchange (nullptr);
        delete trash.exchange (nullptr);
    }

    // Offers `next` to the audio thread. An earlier offer it has not taken yet is deleted here.
    void post (std::unique_ptr<T> next)
    {
        collect();
        delete pending.exchange (next.release(), std::memory_order_acq_rel);
    }

    // Audio thread: the newest offer, or nullptr. Returns nullptr while the trash is still full,
    // so that retire() always has room.
    T* take()
    {
        if (trash.load (std::memory_order_acquire) != nullptr)
            return nullptr;
        return pending.exchange (nullptr, std::memory_order_acq_rel);
    }

    // Audio thread: hands back an object it no longer uses. Only call after take() returned
    // non-null (which guarantees an empty trash slot), once per taken object.
    void retire (T* old)
    {
        if (old != nullptr)
            trash.store (old, std::memory_order_release);
    }

    // Writer thread: withdraws an offer the audio thread has not taken yet.
    void cancel() { delete pending.exchange (nullptr, std::memory_order_acq_rel); }

    // Writer thread: deletes what the audio thread retired.
    void collect() { delete trash.exchange (nullptr, std::memory_order_acq_rel); }

    // Audio thread: retire() has room (the trash slot is empty).
    bool canRetire() const { return trash.load (std::memory_order_acquire) == nullptr; }

    bool hasPending() const { return pending.load (std::memory_order_acquire) != nullptr; }

private:
    std::atomic<T*> pending { nullptr };
    std::atomic<T*> trash { nullptr };
};
} // namespace strata
