// MPE (MIDI Polyphonic Expression) bookkeeping: which channels form a zone, which one is the
// zone's master, and the pitch-bend ranges a controller asked for over RPN 0.
// Pure logic: no JUCE, no allocation, real-time safe.
//
// An MPE zone is one master channel plus a block of member channels next to it:
//   lower zone: master 1,  members 2 .. 1 + n
//   upper zone: master 16, members 15 - n + 1 .. 15
// The controller plays each note on a member channel of its own, so pitch bend, pressure and
// CC74 (slide / timbre) on that channel belong to that one note. Messages on the master
// channel apply to every note in the zone.
#pragma once

#include <algorithm>

#include "../Common.h"

namespace tta
{
class MpeZones
{
public:
    static constexpr int kLower = 0, kUpper = 1;

    /** A completed RPN data entry (CC 101/100 select the RPN, CC 6 carries the value). */
    struct Rpn
    {
        int channel = 0, number = 0, value = 0;
    };

    MpeZones() noexcept { reset(); }

    /** Without an MPE Configuration Message: a lower zone with all 15 member channels (what
        Seaboard, Osmose, LinnStrument and most MPE controllers send by default). */
    void reset() noexcept
    {
        members = { 15, 0 };
        configured = false;
        clearRanges();
        for (auto& r : rpn)
            r = {};
    }

    /** Feed every controller. Returns true and fills `out` when an RPN data entry (CC 6) completes. */
    bool controller (int channel, int cc, int value, Rpn& out) noexcept
    {
        if (channel < 1 || channel > 16)
            return false;
        auto& s = rpn[(size_t) channel];
        switch (cc)
        {
            case 101: s.msb = value; s.isNrpn = false; return false;
            case 100: s.lsb = value; s.isNrpn = false; return false;
            case 99:
            case 98: s.isNrpn = true; return false;
            case 6:
                if (s.isNrpn || s.msb == 127 || s.lsb == 127)
                    return false;
                out = { channel, s.msb * 128 + s.lsb, value };
                return true;
            default: return false;
        }
    }

    /** Applies a completed RPN. Returns true if it changed the zone layout (an MCM). */
    bool applyRpn (const Rpn& r) noexcept
    {
        if (r.number == 6 && (r.channel == 1 || r.channel == 16))
        {
            configure (r.channel, r.value);
            return true;
        }
        if (r.number == 0)
        {
            const int z = zoneOf (r.channel);
            if (z < 0)
                return false;
            if (r.channel == masterChannel (z))
                masterRange[(size_t) z] = clampv (r.value, 0, 96);
            else
                memberRange[(size_t) z] = clampv (r.value, 0, 96);
        }
        return false;
    }

    /** MPE Configuration Message: RPN 6 on channel 1 (lower zone) or 16 (upper zone).
        `n` member channels, 0 switches the zone off. Overlapping zones shrink the other one. */
    void configure (int master, int n) noexcept
    {
        n = clampv (n, 0, 15);
        configured = true;
        if (master == 1)
        {
            members[kLower] = n;
            if (members[kUpper] > 0 && n + members[kUpper] > 14)
                members[kUpper] = std::max (0, 14 - n);
        }
        else if (master == 16)
        {
            members[kUpper] = n;
            if (members[kLower] > 0 && n + members[kLower] > 14)
                members[kLower] = std::max (0, 14 - n);
        }
        // the spec: a new configuration resets the zones' bend ranges to their defaults
        clearRanges();
    }

    /** The zone the channel belongs to (as master or member), or -1. */
    int zoneOf (int channel) const noexcept
    {
        if (members[kLower] > 0 && channel >= 1 && channel <= 1 + members[kLower])
            return kLower;
        if (members[kUpper] > 0 && channel <= 16 && channel >= 16 - members[kUpper])
            return kUpper;
        return -1;
    }

    static int masterChannel (int zone) noexcept { return zone == kUpper ? 16 : 1; }
    bool isMaster (int channel) const noexcept
    {
        const int z = zoneOf (channel);
        return z >= 0 && channel == masterChannel (z);
    }
    bool isMember (int channel) const noexcept { return zoneOf (channel) >= 0 && ! isMaster (channel); }

    /** The master channel that governs `channel`, or 0 if the channel is in no zone. */
    int masterOf (int channel) const noexcept
    {
        const int z = zoneOf (channel);
        return z >= 0 ? masterChannel (z) : 0;
    }

    int memberCount (int zone) const noexcept { return members[(size_t) zone]; }
    bool anyZone() const noexcept { return members[kLower] > 0 || members[kUpper] > 0; }
    /** True once a controller or host sent an MPE Configuration Message. */
    bool wasConfigured() const noexcept { return configured; }

    /** Bend ranges in semitones; -1 = the controller never sent one (use the plugin's setting). */
    int memberBendRange (int zone) const noexcept { return memberRange[(size_t) zone]; }
    int masterBendRange (int zone) const noexcept { return masterRange[(size_t) zone]; }
    void clearRanges() noexcept
    {
        memberRange = { -1, -1 };
        masterRange = { -1, -1 };
    }

private:
    struct RpnState
    {
        int msb = 127, lsb = 127;
        bool isNrpn = false;
    };
    std::array<RpnState, 17> rpn {};
    std::array<int, 2> members { 15, 0 };
    std::array<int, 2> memberRange { -1, -1 }, masterRange { -1, -1 };
    bool configured = false;
};
} // namespace tta
