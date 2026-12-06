#include "HarmonyDetector.h"

#include <algorithm>

namespace tta
{
const std::array<HarmonyDef, kHarmonies>& harmonyDefs()
{
    static const std::array<HarmonyDef, kHarmonies> d { {
        { "major", "Major Triad", "Maj", "Radiant Noel Major", "Pure sunlit warmth - the classic carol chord of joy and hearthlight.", { 0, 4, 7 }, 3, 0xffffd166, 0xfffff3b0, Instrument::Celesta },
        { "minor", "Minor Triad", "Min", "Winter Rose Minor", "Poignant, candlelit snowscape beauty - bittersweet carol wonder.", { 0, 3, 7 }, 3, 0xff72b5ff, 0xffc3e0ff, Instrument::Harp },
        { "major7", "Major 7th", "Maj7", "Starlight Major 7th", "Shimmering, dreamy glass-cathedral glow hanging in the winter sky.", { 0, 4, 7, 11 }, 4, 0xffffe082, 0xff80ffdb, Instrument::Celesta },
        { "dominant7", "Dominant 7th", "7", "Herald's Dominant 7th", "Rich, expectant fanfare full of glorious forward momentum.", { 0, 4, 7, 10 }, 4, 0xffff9f43, 0xffffd166, Instrument::Bells },
        { "minor7", "Minor 7th", "m7", "Midnight Velvet Minor 7th", "Lush midnight jazz-choir warmth wrapped in evergreen velvet.", { 0, 3, 7, 10 }, 4, 0xffa78bfa, 0xfff472b6, Instrument::Organ },
        { "diminished", "Diminished", "Dim", "Frostbite Diminished", "Crystalline suspense of icicles trembling before midnight strikes.", { 0, 3, 6 }, 3, 0xff67e8f9, 0xffe0f2fe, Instrument::Glockenspiel },
        { "halfDim7", "Half-Diminished (m7b5)", "m7b5", "Frankincense Half-Dim", "Ancient incense and yearning mystery from winter midnight mass.", { 0, 3, 6, 10 }, 4, 0xffc084fc, 0xff93c5fd, Instrument::Organ },
        { "augmented", "Augmented Triad", "Aug", "Aurora Borealis Augmented", "Weightless, floating celestial wonder - Northern Lights dancing in air.", { 0, 4, 8 }, 3, 0xff34d399, 0xffa78bfa, Instrument::Sleigh },
        { "sus4", "Suspended 4th", "Sus4", "Cathedral Bell Sus4", "Soaring stone-vault resonance waiting gracefully to resolve.", { 0, 5, 7 }, 3, 0xfff9a8d4, 0xfffef08a, Instrument::Harp },
        { "major6", "Major 6th", "6", "Pastoral Nativity 6th", "Nostalgic fireside glow - warm golden caroling by candlelight.", { 0, 4, 7, 9 }, 4, 0xfffbbf24, 0xfff87171, Instrument::Sleigh },
        { "tritone", "Tritone (Diabolus)", "TT", "The Krampus Tritone", "The forbidden 6-semitone devil interval - eerie, electric winter mischief!", { 0, 6 }, 2, 0xffff4d6d, 0xffa855f7, Instrument::Bells },
        { "organum5", "Open Fifth Organum", "5th", "Gregorian Star Organum", "Hollow medieval stone-cathedral fifths - pure, timeless sacred echo.", { 0, 7 }, 2, 0xff93c5fd, 0xfffde68a, Instrument::Bells },
    } };
    return d;
}

const char* noteName (int pc)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n[((pc % 12) + 12) % 12];
}

namespace
{
    struct Template
    {
        int harmony;
        int iv[4];
        int n;
        double fullness; // < 0: default (16 per interval)
    };

    // the chords themselves plus the extra voicings of the web app (dim7, shells, dyads)
    const std::array<Template, 18>& templates()
    {
        static const std::array<Template, 18> t { {
            { 0, { 0, 4 }, 2, 26 },
            { 0, { 0, 4, 7 }, 3, -1 },
            { 1, { 0, 3 }, 2, 26 },
            { 1, { 0, 3, 7 }, 3, -1 },
            { 2, { 0, 4, 11 }, 3, 46 },
            { 2, { 0, 4, 7, 11 }, 4, -1 },
            { 3, { 0, 4, 10 }, 3, 46 },
            { 3, { 0, 4, 7, 10 }, 4, -1 },
            { 4, { 0, 3, 10 }, 3, 46 },
            { 4, { 0, 3, 7, 10 }, 4, -1 },
            { 5, { 0, 3, 6, 9 }, 4, 64 },
            { 5, { 0, 3, 6 }, 3, -1 },
            { 6, { 0, 3, 6, 10 }, 4, -1 },
            { 7, { 0, 4, 8 }, 3, -1 },
            { 8, { 0, 5, 7 }, 3, -1 },
            { 9, { 0, 4, 7, 9 }, 4, -1 },
            { 10, { 0, 6 }, 2, -1 },
            { 11, { 0, 7 }, 2, -1 },
        } };
        return t;
    }

    double wrapSemis (double d) noexcept
    {
        d = std::fmod (std::fmod (d, 12.0) + 12.0, 12.0);
        return d > 6.0 ? d - 12.0 : d;
    }

    struct Candidate
    {
        int harmony = -1;
        double rootRef = 0;
        int rootPc = 0, bassPc = 0;
        double maxCents = 0, avgCents = 0, score = -1e9;
        std::array<int, kAngels> deviation {}, target {};
    };

    bool evaluateCandidate (const Template& tp, const double* activeMidi, const int* activeIdx, int nActive, const HarmonyInput& in,
                            double tol, int preferred, Candidate& best) noexcept
    {
        if (nActive < tp.n)
            return false;
        int lowestPos = 0;
        for (int v = 1; v < nActive; ++v)
            if (activeMidi[v] < activeMidi[lowestPos])
                lowestPos = v;
        const double lowest = activeMidi[lowestPos];
        const int lowestAll = activeIdx[lowestPos];
        const bool strict = tol <= 50;

        double hyp[kAngels * 4 + 12];
        int nh = 0;
        if (strict)
            for (int a = 0; a < nActive; ++a)
                for (int t = 0; t < tp.n; ++t)
                    hyp[nh++] = activeMidi[a] - tp.iv[t];
        const double baseOct = std::floor (lowest / 12.0) * 12.0;
        for (int pc = 0; pc < 12; ++pc)
            hyp[nh++] = baseOct + pc;

        bool found = false;
        for (int h = 0; h < nh; ++h)
        {
            double rootRef = hyp[h];
            if (strict)
            {
                double sum = 0;
                for (int v = 0; v < nActive; ++v)
                {
                    double bs = 9999;
                    for (int t = 0; t < tp.n; ++t)
                    {
                        const double s = wrapSemis (activeMidi[v] - (hyp[h] + tp.iv[t]));
                        if (std::abs (s) < std::abs (bs))
                            bs = s;
                    }
                    sum += bs;
                }
                rootRef = hyp[h] + sum / nActive;
            }

            double sumAbs = 0, maxAbs = 0;
            const int fullMask = (1 << tp.n) - 1;
            int covered = 0;
            for (int v = 0; v < nActive; ++v)
            {
                double minC = 9999;
                int minI = 0;
                for (int t = 0; t < tp.n; ++t)
                {
                    const double c = std::abs (wrapSemis (activeMidi[v] - (rootRef + tp.iv[t]))) * 100.0;
                    if (c < minC)
                        minC = c, minI = t;
                }
                if (minC <= tol)
                    covered |= 1 << minI;
                sumAbs += minC;
                maxAbs = std::max (maxAbs, minC);
            }
            if (maxAbs > tol || covered != fullMask)
                continue;
            const double avg = sumAbs / nActive;
            if (tol > 50 && avg > 76)
                continue;
            const bool rootInBass = std::abs (wrapSemis (lowest - rootRef)) * 100.0 < std::max (35.0, tol * 0.7);
            const double fullness = tp.fullness >= 0 ? tp.fullness : tp.n * 16.0;
            const double score = fullness + (rootInBass ? (strict ? 3.5 : 1.5) : 0) + (preferred == tp.harmony ? 0.5 : 0) - avg * 0.85 - maxAbs * 0.45;
            if (best.harmony >= 0 && score <= best.score)
                continue;

            Candidate c;
            c.harmony = tp.harmony;
            c.rootRef = rootRef;
            c.maxCents = maxAbs;
            c.avgCents = avg;
            c.score = score;
            const int qRoot = (int) std::lround (rootRef);
            for (int i = 0; i < kAngels; ++i)
            {
                const double m = in.midi[(size_t) i];
                double bs = 9999;
                for (int t = 0; t < tp.n; ++t)
                {
                    const double s = wrapSemis (m - (qRoot + tp.iv[t]));
                    if (std::abs (s) < std::abs (bs))
                        bs = s;
                }
                int snapped = (int) std::lround (m - bs);
                const int lo = in.low[(size_t) i], hi = std::max (in.low[(size_t) i], in.high[(size_t) i]);
                for (int k = 0; k < 10 && snapped < lo; ++k)
                    snapped += 12;
                for (int k = 0; k < 10 && snapped > hi; ++k)
                    snapped -= 12;
                c.target[(size_t) i] = clampv (snapped, lo, hi);
            }
            for (int i = 0; i < kAngels; ++i)
            {
                const double m = in.midi[(size_t) i];
                if (! in.audible[(size_t) i])
                {
                    c.deviation[(size_t) i] = 0;
                    continue;
                }
                if (strict)
                {
                    double bs = 9999;
                    for (int t = 0; t < tp.n; ++t)
                    {
                        const double s = wrapSemis (m - (rootRef + tp.iv[t]));
                        if (std::abs (s) < std::abs (bs))
                            bs = s;
                    }
                    c.deviation[(size_t) i] = (int) std::lround (bs * 100.0);
                }
                else
                    c.deviation[(size_t) i] = (int) std::lround ((m - c.target[(size_t) i]) * 100.0);
            }
            c.rootPc = ((qRoot % 12) + 12) % 12;
            c.bassPc = ((c.target[(size_t) lowestAll] % 12) + 12) % 12;
            best = c;
            found = true;
        }
        return found;
    }

    int aliasFor (int harmony, int rootPc, int bassPc) noexcept
    {
        if (rootPc == bassPc)
            return 0;
        const int iv = ((bassPc - rootPc) % 12 + 12) % 12;
        if (harmony == 8 && iv == 5)
            return 1;
        if (harmony == 6 && iv == 3)
            return 2;
        return 0;
    }
} // namespace

void HarmonyDetector::reset() noexcept
{
    lockProgress = 0;
    activeHarmony = lastDetected = -1;
}

HarmonyResult HarmonyDetector::evaluate (const HarmonyInput& in, double dt, double now) noexcept
{
    HarmonyResult r;
    double activeMidi[kAngels];
    int activeIdx[kAngels];
    int n = 0;
    double healthSum = 0, minHealth = 1;
    for (int i = 0; i < kAngels; ++i)
        if (in.audible[(size_t) i])
        {
            activeIdx[n] = i;
            activeMidi[n++] = in.midi[(size_t) i];
            healthSum += in.health[(size_t) i];
            minHealth = std::min (minHealth, in.health[(size_t) i]);
        }
    r.activeCount = n;
    r.choirHealth = n > 0 ? healthSum / n : 0;
    for (int i = 0; i < kAngels; ++i)
        r.targetMidi[(size_t) i] = (int) std::lround (in.midi[(size_t) i]);

    if (n < 2)
    {
        lockProgress = std::max (0.0, lockProgress - dt * 1.5);
        lastDetected = -1;
        r.lockProgress = lockProgress;
        return r;
    }

    Candidate top, near;
    for (const auto& t : templates())
        evaluateCandidate (t, activeMidi, activeIdx, n, in, 38, lastDetected, top);

    if (top.harmony < 0)
    {
        for (const auto& t : templates())
            evaluateCandidate (t, activeMidi, activeIdx, n, in, 125, lastDetected, near);
        lockProgress = std::max (0.0, lockProgress - dt * 1.6);
        activeHarmony = -1;
        if (near.harmony < 0)
            lastDetected = -1;
        r.lockProgress = lockProgress;
        if (near.harmony >= 0)
        {
            r.nearMatch = near.harmony;
            r.rootPc = near.rootPc;
            r.bassPc = near.bassPc;
            r.inverted = near.bassPc != near.rootPc;
            r.alias = aliasFor (near.harmony, near.rootPc, near.bassPc);
            r.pitchPrecision = clampv (1.0 - near.avgCents / 90.0, 0.0, 1.0);
            r.proximity = std::min (0.88, r.pitchPrecision * (0.42 + 0.58 * r.choirHealth));
            r.deviationCents = near.deviation;
            r.targetMidi = near.target;
            r.maxCents = near.maxCents;
            r.avgCents = near.avgCents;
        }
        return r;
    }

    lastDetected = top.harmony;
    r.detected = r.nearMatch = top.harmony;
    r.rootPc = top.rootPc;
    r.bassPc = top.bassPc;
    r.inverted = top.bassPc != top.rootPc;
    r.alias = aliasFor (top.harmony, top.rootPc, top.bassPc);
    r.pitchPrecision = clampv (1.0 - top.avgCents / 34.0, 0.0, 1.0);
    r.quality = std::min (r.pitchPrecision, r.choirHealth);
    r.proximity = clampv (0.55 * r.pitchPrecision + 0.45 * r.choirHealth, 0.0, 1.0);
    r.deviationCents = top.deviation;
    r.targetMidi = top.target;
    r.maxCents = top.maxCents;
    r.avgCents = top.avgCents;
    r.cleanPitch = top.maxCents <= 26 && top.avgCents <= 18;
    r.healthy = r.choirHealth >= 0.72 && minHealth >= 0.56;

    if (r.cleanPitch && r.healthy)
    {
        if (activeHarmony != top.harmony)
        {
            activeHarmony = top.harmony;
            lockProgress = 0.08;
        }
        else
            lockProgress = std::min (1.0, lockProgress + dt * 0.95);

        if (lockProgress >= 1.0)
        {
            const bool same = lastSigHarmony == top.harmony && lastSigRoot == top.rootPc && lastSigBass == top.bassPc;
            if (now - lastTriggerTime >= (same ? 4.2 : 1.4))
            {
                r.triggered = true;
                r.isRepeat = same;
                lastSigHarmony = top.harmony;
                lastSigRoot = top.rootPc;
                lastSigBass = top.bassPc;
                lastTriggerTime = now;
            }
        }
    }
    else
        lockProgress = std::max (0.0, lockProgress - dt * 1.1);

    r.lockProgress = lockProgress;
    return r;
}
} // namespace tta
