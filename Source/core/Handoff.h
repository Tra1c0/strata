#pragma once

#include <array>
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
        collect();
    }

    // Offers `next` to the audio thread. An earlier offer it has not taken yet is deleted here.
    void post (std::unique_ptr<T> next)
    {
        collect();
        delete pending.exchange (next.release(), std::memory_order_acq_rel);
    }

    // Audio thread: the newest offer, or nullptr. Returns nullptr while the trash is full,
    // so that retire() always has room for what the taken object replaces.
    T* take()
    {
        if (! canRetire())
            return nullptr;
        return pending.exchange (nullptr, std::memory_order_acq_rel);
    }

    // Audio thread: hands back an object it no longer uses. Call only when canRetire() is true
    // (take() returning non-null guarantees that).
    void retire (T* old)
    {
        if (old == nullptr)
            return;
        for (auto& slot : trash)
            if (slot.load (std::memory_order_acquire) == nullptr)
            {
                slot.store (old, std::memory_order_release);
                return;
            }
    }

    // Audio thread: retire() has room.
    bool canRetire() const
    {
        for (auto& slot : trash)
            if (slot.load (std::memory_order_acquire) == nullptr)
                return true;
        return false;
    }

    // Writer thread: withdraws an offer the audio thread has not taken yet.
    void cancel() { delete pending.exchange (nullptr, std::memory_order_acq_rel); }

    // Writer thread: deletes what the audio thread retired.
    void collect()
    {
        for (auto& slot : trash)
            delete slot.exchange (nullptr, std::memory_order_acq_rel);
    }

    bool hasPending() const { return pending.load (std::memory_order_acquire) != nullptr; }

private:
    // Several trash slots: the audio thread can retire again before the writer next collects
    // (for example a crossfade that ends after the following post).
    std::atomic<T*> pending { nullptr };
    std::array<std::atomic<T*>, 4> trash {};
};
} // namespace strata
