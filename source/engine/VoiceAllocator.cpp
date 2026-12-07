#include "VoiceAllocator.h"

#include <algorithm>

namespace tta
{
VoiceAllocator::VoiceAllocator()
{
    cfg.mode = AllocMode::ChoirOrder;
    cfg.steal = StealMode::Oldest;
}

bool VoiceAllocator::isSorted() const noexcept { return cfg.mode == AllocMode::ChoirOrder || cfg.mode == AllocMode::ChoirSpread; }
bool VoiceAllocator::isPoly() const noexcept { return ! isSorted() && cfg.mode != AllocMode::Unison; }

uint32_t VoiceAllocator::nextRandom() noexcept
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

int VoiceAllocator::foldPitch (int angel, int key) const noexcept
{
    if (! cfg.rangeFold)
        return key;
    const auto& s = cfg.angels[(size_t) angel];
    const int lo = std::min (s.low, s.high), hi = std::max (s.low, s.high);
    int p = key;
    for (int i = 0; i < 11 && p < lo; ++i)
        p += 12;
    for (int i = 0; i < 11 && p > hi; ++i)
        p -= 12;
    return clampv (p, 0, 127);
}

bool VoiceAllocator::accepts (int angel, int channel, int key) const noexcept
{
    const auto& s = cfg.angels[(size_t) angel];
    if (! s.enabled)
        return false;
    if (cfg.mode == AllocMode::MidiChannel && s.channel != 0 && s.channel != channel)
        return false;
    if (cfg.mode == AllocMode::KeySplit && (key < std::min (s.low, s.high) || key > std::max (s.low, s.high)))
        return false;
    return true;
}

int VoiceAllocator::findHeld (int channel, int key) const noexcept
{
    for (int i = 0; i < nHeld; ++i)
        if (held[(size_t) i].key == key && held[(size_t) i].channel == channel)
            return i;
    return -1;
}

void VoiceAllocator::removeHeld (int index) noexcept
{
    for (int i = index; i < nHeld - 1; ++i)
        held[(size_t) i] = held[(size_t) i + 1];
    --nHeld;
}

int VoiceAllocator::angelForKey (int channel, int key) const noexcept
{
    for (int a = 0; a < kAngels; ++a)
        if (voices[(size_t) a].key == key && voices[(size_t) a].channel == channel)
            return a;
    return -1;
}

// ------------------------------------------------------------------ primitive moves

void VoiceAllocator::start (int angel, const Held& h, AllocEvents& out)
{
    auto& v = voices[(size_t) angel];
    v = { h.key, h.channel, foldPitch (angel, h.key), h.velocity, clock, h.order };
    AllocEvent e;
    e.type = AllocEvent::On;
    e.angel = (int8_t) angel;
    e.channel = (int8_t) h.channel;
    e.key = (int8_t) h.key;
    e.pitch = (int8_t) v.pitch;
    e.velocity = h.velocity;
    out.add (e);
}

void VoiceAllocator::stop (int angel, AllocEvents& out)
{
    auto& v = voices[(size_t) angel];
    if (v.key < 0)
        return;
    AllocEvent e;
    e.type = AllocEvent::Off;
    e.angel = (int8_t) angel;
    e.channel = (int8_t) v.channel;
    e.key = (int8_t) v.key;
    e.pitch = (int8_t) v.pitch;
    e.velocity = v.velocity;
    out.add (e);
    v.key = -1;
    v.pitch = -1;
}

void VoiceAllocator::move (int angel, const Held& h, AllocEvents& out)
{
    auto& v = voices[(size_t) angel];
    if (v.key < 0)
    {
        start (angel, h, out);
        return;
    }
    AllocEvent e;
    e.type = AllocEvent::Retarget;
    e.angel = (int8_t) angel;
    e.channel = (int8_t) h.channel;
    e.key = (int8_t) h.key;
    e.fromPitch = (int8_t) v.pitch;
    e.pitch = (int8_t) foldPitch (angel, h.key);
    e.velocity = h.velocity;
    e.fresh = clock - v.started < freshWindow;
    out.add (e);
    const auto started = e.fresh ? v.started : clock;
    v = { h.key, h.channel, (int) e.pitch, h.velocity, started, h.order };
}

// ------------------------------------------------------------------ strategies

void VoiceAllocator::polyOn (const Held& h, AllocEvents& out)
{
    int candidates[kAngels];
    int nc = 0;
    for (int a = 0; a < kAngels; ++a)
        if (accepts (a, h.channel, h.key))
            candidates[nc++] = a;

    if (nc == 0 && cfg.mode == AllocMode::KeySplit)
    {
        // no range holds the key: the angel whose range is nearest takes it
        int best = -1, bestDist = 1 << 20;
        for (int a = 0; a < kAngels; ++a)
        {
            const auto& s = cfg.angels[(size_t) a];
            if (! s.enabled)
                continue;
            const int d = h.key < s.low ? s.low - h.key : (h.key > s.high ? h.key - s.high : 0);
            if (d < bestDist)
                bestDist = d, best = a;
        }
        if (best >= 0)
            candidates[nc++] = best;
    }
    if (nc == 0)
        return;

    int chosen = -1;
    switch (cfg.mode)
    {
        case AllocMode::RoundRobin:
            for (int step = 1; step <= kAngels && chosen < 0; ++step)
            {
                const int a = (rrCursor + step + kAngels) % kAngels;
                for (int c = 0; c < nc; ++c)
                    if (candidates[c] == a && voices[(size_t) a].key < 0)
                        chosen = a;
            }
            break;
        case AllocMode::Tessitura:
        {
            int bestScore = 1 << 30;
            for (int c = 0; c < nc; ++c)
            {
                const int a = candidates[c];
                if (voices[(size_t) a].key >= 0)
                    continue;
                const auto& s = cfg.angels[(size_t) a];
                const int out_ = h.key < s.low ? s.low - h.key : (h.key > s.high ? h.key - s.high : 0);
                const int score = out_ * 1000 + std::abs (2 * h.key - (s.low + s.high));
                if (score < bestScore)
                    bestScore = score, chosen = a;
            }
            break;
        }
        case AllocMode::Random:
        {
            int freeList[kAngels];
            int nf = 0;
            for (int c = 0; c < nc; ++c)
                if (voices[(size_t) candidates[c]].key < 0)
                    freeList[nf++] = candidates[c];
            if (nf > 0)
                chosen = freeList[nextRandom() % (uint32_t) nf];
            break;
        }
        default:
            for (int c = 0; c < nc && chosen < 0; ++c)
                if (voices[(size_t) candidates[c]].key < 0)
                    chosen = candidates[c];
            break;
    }

    if (chosen >= 0)
    {
        rrCursor = chosen;
        start (chosen, h, out);
        return;
    }

    if (cfg.steal == StealMode::None)
        return; // the key stays held and is voiced when an angel frees up

    int victim = candidates[0];
    for (int c = 1; c < nc; ++c)
    {
        const auto& cand = voices[(size_t) candidates[c]];
        const auto& best = voices[(size_t) victim];
        bool better = false;
        switch (cfg.steal)
        {
            case StealMode::Oldest: better = cand.order < best.order; break;
            case StealMode::Newest: better = cand.order > best.order; break;
            case StealMode::Lowest: better = cand.pitch < best.pitch; break;
            case StealMode::Highest: better = cand.pitch > best.pitch; break;
            case StealMode::Closest: better = std::abs (cand.pitch - h.key) < std::abs (best.pitch - h.key); break;
            case StealMode::None: break;
        }
        if (better)
            victim = candidates[c];
    }
    rrCursor = victim;
    if (cfg.legato)
        move (victim, h, out);
    else
    {
        stop (victim, out);
        start (victim, h, out);
    }
}

void VoiceAllocator::polyRelease (int angel, AllocEvents& out)
{
    // note memory: hand the angel back to the most recent held key nobody is singing
    int best = -1;
    for (int i = 0; i < nHeld; ++i)
    {
        const auto& h = held[(size_t) i];
        if (angelForKey (h.channel, h.key) >= 0 || ! accepts (angel, h.channel, h.key))
            continue;
        if (best < 0 || h.order > held[(size_t) best].order)
            best = i;
    }
    if (best < 0)
    {
        stop (angel, out);
        return;
    }
    const auto h = held[(size_t) best];
    if (cfg.legato)
        move (angel, h, out);
    else
    {
        stop (angel, out);
        start (angel, h, out);
    }
}

void VoiceAllocator::unisonUpdate (AllocEvents& out)
{
    int target = -1;
    for (int i = 0; i < nHeld; ++i)
        if (target < 0 || held[(size_t) i].order > held[(size_t) target].order)
            target = i;

    for (int a = 0; a < kAngels; ++a)
    {
        auto& v = voices[(size_t) a];
        if (target < 0 || ! cfg.angels[(size_t) a].enabled)
        {
            stop (a, out);
            continue;
        }
        const auto& h = held[(size_t) target];
        if (v.key < 0)
            start (a, h, out);
        else if (v.key != h.key || v.channel != h.channel)
        {
            if (cfg.legato)
                move (a, h, out);
            else
            {
                stop (a, out);
                start (a, h, out);
            }
        }
    }
}

void VoiceAllocator::sortedUpdate (AllocEvents& out)
{
    int enabled[kAngels];
    int m = 0;
    for (int a = 0; a < kAngels; ++a)
        if (cfg.angels[(size_t) a].enabled)
            enabled[m++] = a;

    // held keys, ascending
    std::array<int, kMaxHeld> idx {};
    for (int i = 0; i < nHeld; ++i)
        idx[(size_t) i] = i;
    std::sort (idx.begin(), idx.begin() + nHeld, [this] (int x, int y) {
        const auto& a = held[(size_t) x];
        const auto& b = held[(size_t) y];
        return a.key != b.key ? a.key < b.key : a.channel < b.channel;
    });

    // more keys than angels: keep the outer voices, then the most recent inner keys
    std::array<int, kAngels> chosen {};
    int n = 0;
    if (nHeld <= m)
    {
        for (int i = 0; i < nHeld; ++i)
            chosen[(size_t) n++] = idx[(size_t) i];
    }
    else if (m == 1)
    {
        int best = 0;
        for (int i = 1; i < nHeld; ++i)
            if (held[(size_t) i].order > held[(size_t) best].order)
                best = i;
        chosen[(size_t) n++] = best;
    }
    else if (m > 1)
    {
        std::array<bool, kMaxHeld> take {};
        take[0] = take[(size_t) nHeld - 1] = true;
        for (int k = 0; k < m - 2; ++k)
        {
            int best = -1;
            for (int s = 1; s < nHeld - 1; ++s)
                if (! take[(size_t) s] && (best < 0 || held[(size_t) idx[(size_t) s]].order > held[(size_t) idx[(size_t) best]].order))
                    best = s;
            if (best >= 0)
                take[(size_t) best] = true;
        }
        for (int s = 0; s < nHeld; ++s)
            if (take[(size_t) s])
                chosen[(size_t) n++] = idx[(size_t) s];
    }

    std::array<int, kAngels> desired;
    desired.fill (-1);
    for (int k = 0; k < n; ++k)
    {
        int slot = k;
        if (cfg.mode == AllocMode::ChoirSpread && n > 1)
            slot = (int) std::lround ((double) k * (m - 1) / (double) (n - 1));
        desired[(size_t) enabled[slot]] = chosen[(size_t) k];
    }

    // stop first so a key that moves between angels never sounds twice
    for (int a = 0; a < kAngels; ++a)
        if (desired[(size_t) a] < 0)
            stop (a, out);

    for (int a = 0; a < kAngels; ++a)
    {
        if (desired[(size_t) a] < 0)
            continue;
        const auto h = held[(size_t) desired[(size_t) a]];
        const auto& v = voices[(size_t) a];
        if (v.key < 0)
            start (a, h, out);
        else if (v.key != h.key || v.channel != h.channel)
        {
            if (cfg.legato)
                move (a, h, out);
            else
            {
                stop (a, out);
                start (a, h, out);
            }
        }
    }
}

// ------------------------------------------------------------------ public

void VoiceAllocator::setConfig (const Config& c, AllocEvents& out)
{
    const bool structural = c.mode != cfg.mode || c.rangeFold != cfg.rangeFold || [&] {
        for (int a = 0; a < kAngels; ++a)
        {
            const auto& x = c.angels[(size_t) a];
            const auto& y = cfg.angels[(size_t) a];
            if (x.enabled != y.enabled || x.channel != y.channel || (c.mode == AllocMode::KeySplit && (x.low != y.low || x.high != y.high)))
                return true;
        }
        return false;
    }();
    cfg = c;
    if (! structural)
        return;

    for (int a = 0; a < kAngels; ++a)
        stop (a, out);
    if (isSorted())
        sortedUpdate (out);
    else if (cfg.mode == AllocMode::Unison)
        unisonUpdate (out);
    else
    {
        std::array<int, kMaxHeld> idx {};
        for (int i = 0; i < nHeld; ++i)
            idx[(size_t) i] = i;
        std::sort (idx.begin(), idx.begin() + nHeld, [this] (int x, int y) { return held[(size_t) x].order < held[(size_t) y].order; });
        for (int i = 0; i < nHeld; ++i)
            polyOn (held[(size_t) idx[(size_t) i]], out);
    }
}

void VoiceAllocator::noteOn (int channel, int key, float velocity, int64_t now, AllocEvents& out)
{
    clock = now;
    if (const int existing = findHeld (channel, key); existing >= 0)
    {
        // the same key again (often while the pedal holds it): re-attack it
        removeHeld (existing);
        if (const int a = angelForKey (channel, key); a >= 0)
            stop (a, out);
    }
    if (nHeld == kMaxHeld)
        removeHeld (0);

    Held h { key, channel, velocity, ++counter, true };
    held[(size_t) nHeld++] = h;

    if (isSorted())
        sortedUpdate (out);
    else if (cfg.mode == AllocMode::Unison)
        unisonUpdate (out);
    else
        polyOn (h, out);
}

void VoiceAllocator::releaseKey (int channel, int key, AllocEvents& out)
{
    // Releasing a key never re-sorts the choir: fingers never lift together, and re-sorting made
    // the other angels slide around while a chord was dying away. Only the released key's angel
    // stops (or takes over a held key nobody is singing); the sorted modes put the voices back in
    // order at the next note-on.
    if (cfg.mode == AllocMode::Unison)
        unisonUpdate (out);
    else if (const int a = angelForKey (channel, key); a >= 0)
        polyRelease (a, out);
}

void VoiceAllocator::noteOff (int channel, int key, int64_t now, AllocEvents& out)
{
    clock = now;
    const int i = findHeld (channel, key);
    if (i < 0)
        return;
    if (sustain)
    {
        held[(size_t) i].down = false;
        return;
    }
    removeHeld (i);
    releaseKey (channel, key, out);
}

void VoiceAllocator::setSustain (bool down, int64_t now, AllocEvents& out)
{
    clock = now;
    if (down == sustain)
        return;
    sustain = down;
    if (down)
        return;

    std::array<std::pair<int, int>, kMaxHeld> released {};
    int nr = 0;
    for (int i = nHeld - 1; i >= 0; --i)
        if (! held[(size_t) i].down)
        {
            released[(size_t) nr++] = { held[(size_t) i].channel, held[(size_t) i].key };
            removeHeld (i);
        }
    if (nr == 0)
        return;
    if (cfg.mode != AllocMode::Unison)
        for (int r = 0; r < nr; ++r)
            releaseKey (released[(size_t) r].first, released[(size_t) r].second, out);
    else
        releaseKey (0, -1, out);
}

void VoiceAllocator::allNotesOff (AllocEvents& out)
{
    for (int a = 0; a < kAngels; ++a)
        stop (a, out);
    nHeld = 0;
    sustain = false;
}
} // namespace tta
