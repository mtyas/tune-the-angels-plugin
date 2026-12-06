// Decides which angel sings which key. Pure logic: no JUCE, no allocation, real-time safe.
#pragma once

#include "../Common.h"

namespace tta
{
struct AllocEvent
{
    enum Type : uint8_t { On, Off, Retarget };
    Type type = On;
    int8_t angel = 0;
    int8_t channel = 0;  // 1..16 of the key that drives the angel
    int8_t key = 0;      // the key pressed
    int8_t pitch = 0;    // the pitch sung (key after range folding)
    int8_t fromPitch = 0; // Retarget: the previous pitch
    float velocity = 0.0f;
    bool fresh = false;  // Retarget: the previous note started moments ago (part of the same chord)
};

struct AllocEvents
{
    static constexpr int capacity = 32;
    std::array<AllocEvent, capacity> e {};
    int n = 0;
    void add (const AllocEvent& ev) noexcept
    {
        if (n < capacity)
            e[(size_t) n++] = ev;
    }
    void clear() noexcept { n = 0; }
};

class VoiceAllocator
{
public:
    struct AngelSlot
    {
        bool enabled = true;
        int low = 0, high = 127;
        int channel = 0; // 0 = omni
    };

    struct Config
    {
        AllocMode mode {};
        StealMode steal {};
        bool legato = true;
        bool rangeFold = false;
        std::array<AngelSlot, kAngels> angels {};
    };

    VoiceAllocator();

    void setConfig (const Config&, AllocEvents& out);
    const Config& getConfig() const noexcept { return cfg; }

    /** `now` is a monotonically increasing sample clock; `freshWindow` is the chord window in samples. */
    void noteOn (int channel, int key, float velocity, int64_t now, AllocEvents& out);
    void noteOff (int channel, int key, int64_t now, AllocEvents& out);
    void setSustain (bool down, int64_t now, AllocEvents& out);
    void allNotesOff (AllocEvents& out);
    void setFreshWindow (int64_t samples) noexcept { freshWindow = samples; }
    void setSeed (uint32_t s) noexcept { rng = s ? s : 1u; }

    struct Voice
    {
        int key = -1, channel = 0, pitch = -1;
        float velocity = 0.0f;
        int64_t started = 0;
        uint64_t order = 0;
    };
    const Voice& voice (int angel) const noexcept { return voices[(size_t) angel]; }
    int heldCount() const noexcept { return nHeld; }

private:
    struct Held
    {
        int key = 0, channel = 0;
        float velocity = 0.0f;
        uint64_t order = 0;
        bool down = true;
    };

    static constexpr int kMaxHeld = 128;
    Config cfg;
    std::array<Held, kMaxHeld> held {};
    int nHeld = 0;
    std::array<Voice, kAngels> voices {};
    bool sustain = false;
    uint64_t counter = 0;
    int rrCursor = -1;
    int64_t freshWindow = 0;
    int64_t clock = 0;
    uint32_t rng = 0x1234567u;

    bool isPoly() const noexcept;
    bool isSorted() const noexcept;
    int foldPitch (int angel, int key) const noexcept;
    bool accepts (int angel, int channel, int key) const noexcept;
    int findHeld (int channel, int key) const noexcept;
    void removeHeld (int index) noexcept;
    int angelForKey (int channel, int key) const noexcept;
    uint32_t nextRandom() noexcept;

    void start (int angel, const Held& h, AllocEvents& out);
    void stop (int angel, AllocEvents& out);
    void move (int angel, const Held& h, AllocEvents& out);

    void polyOn (const Held& h, AllocEvents& out);
    void polyRelease (int angel, AllocEvents& out);
    void unisonUpdate (AllocEvents& out);
    void sortedUpdate (AllocEvents& out);
    void releaseKey (int channel, int key, AllocEvents& out);
};
} // namespace tta
