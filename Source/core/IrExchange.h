#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace strata
{
// One user impulse response, mono, 48 kHz, at most 2048 samples (prototype format).
struct Impulse
{
    uint32_t length = 0;
    std::array<float, 2048> data {};
    char name[96] {};
};

// Hands impulse responses from the message thread to the audio thread without locks.
// Single writer (publish), single reader (claim/slot/release), three slots.
class IrExchange
{
public:
    void publish (const Impulse& ir)
    {
        int w = 0;
        const uint64_t id = publishedId.load();
        const int busy = readingSlot.load();
        while (w == int (id % 3) || w == busy)
            ++w;
        slots[w] = ir;
        publishedId.store ((id / 3 + 1) * 3 + (uint64_t) w);
    }

    // The most recently published impulse (message thread only).
    const Impulse& current() const { return slots[publishedId.load() % 3]; }

    uint64_t published() const { return publishedId.load(); }

    // Audio thread: reserve the slot of `id`. False if a newer impulse arrived meanwhile.
    bool claim (uint64_t id)
    {
        readingSlot.store (int (id % 3));
        if (id != publishedId.load())
        {
            readingSlot.store (-1);
            return false;
        }
        return true;
    }

    const Impulse& slot (uint64_t id) const { return slots[id % 3]; }

    void release() { readingSlot.store (-1); }

private:
    Impulse slots[3] {};
    std::atomic<uint64_t> publishedId { 0 };
    std::atomic<int> readingSlot { -1 };
};
} // namespace strata
