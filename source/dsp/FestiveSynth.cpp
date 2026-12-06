#include "FestiveSynth.h"
#include "../engine/HarmonyDetector.h"

#include <algorithm>

namespace tta
{
namespace
{
    int bassMidiFromPc (int pc)
    {
        const int c = ((pc % 12) + 12) % 12;
        return c >= 5 ? 24 + c : 36 + c;
    }
    double hzOf (double midi) { return midiToHz (midi); }
    constexpr double twoPi = 6.283185307179586;
} // namespace

void FestiveSynth::prepare (double sampleRate)
{
    sr = sampleRate;
    backingBus.prepare (sr, 0.22);
    reset();
}

void FestiveSynth::reset()
{
    for (auto& v : voices)
        v.active = false;
    nActive = 0;
    backingOn = false;
    backingBus.reset (0.0f);
    lastEighth = -1;
    freeRunEighths = 0;
}

float FestiveSynth::noise() noexcept
{
    noiseState ^= noiseState << 13;
    noiseState ^= noiseState >> 17;
    noiseState ^= noiseState << 5;
    return (float) ((double) noiseState / 4294967295.0 * 2.0 - 1.0);
}

void FestiveSynth::segmentEnter (Voice& v) noexcept
{
    if (v.seg >= v.nPts)
    {
        v.segLeft = 1 << 30;
        v.envAdd = 0;
        v.envMul = 1;
        v.envExp = false;
        return;
    }
    const auto& a = v.pts[(size_t) v.seg - 1];
    const auto& b = v.pts[(size_t) v.seg];
    const int N = std::max (1, (int) std::lround ((b.t - a.t) * sr));
    v.segLeft = N;
    v.envExp = false;
    v.envAdd = 0;
    v.envMul = 1;
    if (b.type == 0)
        v.envAdd = (b.v - v.env) / (float) N;
    else if (b.type == 1)
    {
        v.envExp = true;
        v.envMul = (float) std::pow ((double) std::max (b.v, 1e-6f) / std::max (v.env, 1e-6f), 1.0 / N);
    }
}

void FestiveSynth::start (const VoiceSpec& s, float delaySec, bool toBacking) noexcept
{
    Voice* v = nullptr;
    for (auto& c : voices)
        if (! c.active)
        {
            v = &c;
            break;
        }
    if (v == nullptr)
        return; // pool exhausted: drop the ornament rather than glitch

    *v = Voice {};
    v->active = true;
    v->toBacking = toBacking;
    v->delay = std::max (0, (int) std::lround (delaySec * sr));
    v->wave1 = s.wave1;
    v->wave2 = s.wave2;
    v->hasOsc2 = s.hasOsc2;
    v->inc1 = s.hz / sr;
    v->inc2 = s.hz2 / sr;
    v->g2 = s.g2;
    v->g2End = s.g2End;
    v->g2Samples = s.g2Time > 0 ? (int) (s.g2Time * sr) : 0;
    v->g2Mul = v->g2Samples > 0 ? (float) std::pow ((double) s.g2End / std::max (s.g2, 1e-6f), 1.0 / v->g2Samples) : 1.0f;
    v->filter = s.filter;
    v->fStart = s.fStart;
    v->fEnd = s.fEnd;
    v->fq = s.fq;
    v->fSweep = s.fSweepTime > 0 ? (int) (s.fSweepTime * sr) : 0;
    if (s.filter == 1)
        v->bq.set (Biquad::Type::Lowpass, sr, s.fStart, s.fq);
    else if (s.filter == 2)
        v->bq.set (Biquad::Type::Bandpass, sr, s.fStart, s.fq);
    v->pts = s.pts;
    v->nPts = s.nPts;
    v->env = s.pts[0].v;
    v->seg = 1;
    segmentEnter (*v);
    v->length = (int64_t) (s.stopAt * sr);
    ++nActive;
}

// ------------------------------------------------------------------ instruments

void FestiveSynth::bass (int midi, float t, float dur, float peak, bool backing) noexcept
{
    VoiceSpec s;
    s.wave1 = 1;
    s.hz = hzOf (midi);
    s.hasOsc2 = true;
    s.wave2 = 0;
    s.hz2 = s.hz * 0.5;
    s.g2 = s.g2End = 1.0f;
    s.filter = 1;
    s.fStart = s.fEnd = 340;
    s.fq = 0.7f;
    s.pts = { { { 0, 0.0001f, 0 }, { 0.04f, peak, 0 }, { std::min (dur * 0.5f, 0.4f), peak * 0.45f, 1 }, { dur, 0.0001f, 1 } } };
    s.nPts = 4;
    s.stopAt = dur + 0.05f;
    start (s, t, backing);
}

void FestiveSynth::pad (const int* midis, int n, float t, float dur, float peak, bool backing) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        VoiceSpec s;
        s.wave1 = 0;
        s.hz = hzOf (midis[i]);
        s.hasOsc2 = true;
        s.wave2 = 1;
        s.hz2 = s.hz * 2.0;
        s.g2 = s.g2End = 0.22f;
        s.filter = 1;
        s.fStart = s.fEnd = 1150;
        s.fq = 1.0f;
        const float a = std::min (0.45f, dur * 0.25f);
        const float hold = std::max (0.5f, dur - 0.5f);
        s.pts = { { { 0, 0.0001f, 0 }, { a, peak, 0 }, { std::max (hold, a), peak * 0.85f, 2 }, { dur, 0.0001f, 1 } } };
        s.nPts = 4;
        s.stopAt = dur + 0.06f;
        start (s, t, backing);
    }
}

void FestiveSynth::harp (int midi, float t, float dur, float peak, bool backing) noexcept
{
    VoiceSpec s;
    s.wave1 = 1;
    s.hz = hzOf (midi);
    s.filter = 1;
    s.fStart = (float) std::min (4800.0, s.hz * 5.2);
    s.fEnd = (float) std::max (420.0, s.hz * 1.4);
    s.fq = 1.0f;
    s.fSweepTime = dur;
    s.pts = { { { 0, 0.0001f, 0 }, { 0.012f, peak, 0 }, { dur, 0.0001f, 1 } } };
    s.nPts = 3;
    s.stopAt = dur + 0.04f;
    start (s, t, backing);
}

void FestiveSynth::celesta (int midi, float t, float dur, float peak, bool backing) noexcept
{
    VoiceSpec s;
    s.wave1 = 0;
    s.hz = hzOf (midi);
    s.hasOsc2 = true;
    s.wave2 = 0;
    s.hz2 = s.hz * 3.01;
    s.g2 = 0.16f;
    s.g2End = 0.005f;
    s.g2Time = std::min (dur * 0.4f, 0.35f);
    s.pts = { { { 0, 0.0001f, 0 }, { 0.009f, peak, 0 }, { dur, 0.0001f, 1 } } };
    s.nPts = 3;
    s.stopAt = dur + 0.04f;
    start (s, t, backing);
}

void FestiveSynth::tubularBell (int midi, float t, float dur, float peak, bool backing) noexcept
{
    static const float ratios[] = { 1.0f, 2.0f, 2.756f, 4.07f };
    static const float amps[] = { 1.0f, 0.45f, 0.28f, 0.14f };
    for (int p = 0; p < 4; ++p)
    {
        VoiceSpec s;
        s.wave1 = 0;
        s.hz = hzOf (midi) * ratios[p];
        const float end = dur / std::sqrt (ratios[p]);
        s.pts = { { { 0, 0.0001f, 0 }, { 0.014f, peak * amps[p], 0 }, { end, 0.0001f, 1 } } };
        s.nPts = 3;
        s.stopAt = std::min (dur + 0.05f, end + 0.05f);
        start (s, t, backing);
    }
}

void FestiveSynth::sleighChime (float t, float peak, bool backing) noexcept
{
    VoiceSpec s;
    s.wave1 = 2;
    s.filter = 2;
    s.fStart = s.fEnd = 6400.0f + (noise() * 0.5f + 0.5f) * 1600.0f;
    s.fq = 3.2f;
    s.pts = { { { 0, 0.0001f, 0 }, { 0.015f, peak, 0 }, { 0.22f, 0.0001f, 1 } } };
    s.nPts = 3;
    s.stopAt = 0.26f;
    start (s, t, backing);
}

void FestiveSynth::glockenspiel (const int* notes, int n, float t0) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        VoiceSpec s;
        s.wave1 = 0;
        s.hz = hzOf (std::min (96, notes[i] + 12));
        s.pts = { { { 0, 0.0001f, 0 }, { 0.006f, 0.085f, 0 }, { 1.25f, 0.0001f, 1 } } };
        s.nPts = 3;
        s.stopAt = 1.3f;
        start (s, t0 + i * 0.085f, false);
    }
}

// ------------------------------------------------------------------ celebrations

void FestiveSynth::celebrate (int harmony, int rootPc, int bassPc, const double* angelMidis, int nMidis) noexcept
{
    const auto& def = harmonyDefs()[(size_t) clampv (harmony, 0, kHarmonies - 1)];
    const float now = 0.03f;
    const int base = 60 + ((rootPc % 12) + 12) % 12;
    int notes[8];
    int nn = 0;
    for (int k = 0; k < 2; ++k)
        for (int i = 0; i < def.nIntervals; ++i)
            if (const int m = base + 12 * k + def.intervals[i]; m <= 90)
                notes[nn++] = m;

    int pads[4];
    int np = 0;
    for (int i = 0; i < nMidis && np < 4; ++i)
        if (std::isfinite (angelMidis[i]) && angelMidis[i] > 0)
            pads[np++] = (int) std::lround (angelMidis[i]);

    auto celestaArp = [&] (int count, float t) {
        for (int i = 0; i < std::min (count, nn); ++i)
            celesta (notes[i], t + i * 0.095f, 1.5f, 0.09f, false);
    };
    auto harpGliss = [&] (int count, float t) {
        for (int i = 0; i < std::min (count, nn); ++i)
            harp (notes[i], t + i * 0.065f, 1.85f, 0.08f, false);
    };
    auto shimmer = [&] (float t) {
        for (int i = 0; i < 4; ++i)
            sleighChime (t + i * 0.09f, 0.032f, false);
    };
    auto warmPad = [&] (float t, float dur) {
        if (np > 0)
            pad (pads, np, t, dur, 0.048f, false);
    };

    switch (def.instrument)
    {
        case Instrument::Bells:
            for (int i = 0; i < std::min (4, nn); ++i)
                tubularBell (notes[i], now + i * 0.16f, 2.9f, 0.085f, false);
            bass (bassMidiFromPc (bassPc), now, 3.2f, 0.16f, false);
            shimmer (now + 0.15f);
            break;
        case Instrument::Harp:
            harpGliss (nn, now);
            warmPad (now, 3.0f);
            break;
        case Instrument::Glockenspiel:
            glockenspiel (notes, nn, now);
            shimmer (now + 0.05f);
            break;
        case Instrument::Organ:
            bass (bassMidiFromPc (bassPc), now, 3.6f, 0.16f, false);
            warmPad (now, 3.4f);
            celestaArp (5, now + 0.08f);
            break;
        case Instrument::Sleigh:
            shimmer (now);
            celestaArp (nn, now + 0.04f);
            warmPad (now, 2.8f);
            break;
        case Instrument::Celesta:
        default:
            celestaArp (nn, now);
            harpGliss (4, now + 0.18f);
            shimmer (now + 0.25f);
            break;
    }
}

// ------------------------------------------------------------------ backing band

void FestiveSynth::updateBacking (int harmony, int rootPc, int bassPc, const double* angelMidis, int nMidis) noexcept
{
    const auto& def = harmonyDefs()[(size_t) clampv (harmony, 0, kHarmonies - 1)];
    const int pc = ((rootPc % 12) + 12) % 12;
    const int bpc = ((bassPc % 12) + 12) % 12;

    std::array<bool, 128> pool {};
    for (int ob : { 48, 60, 72 })
        for (int i = 0; i < def.nIntervals; ++i)
            if (const int m = ob + pc + def.intervals[i]; m >= 45 && m <= 88)
                pool[(size_t) m] = true;
    for (int i = 0; i < nMidis; ++i)
        if (std::isfinite (angelMidis[i]) && angelMidis[i] >= 36 && angelMidis[i] <= 84)
            pool[(size_t) std::lround (angelMidis[i])] = true;
    nChord = 0;
    for (int m = 0; m < 128 && nChord < (int) chord.size(); ++m)
        if (pool[(size_t) m])
            chord[(size_t) nChord++] = m;

    const bool changed = ! backingOn || harmony != bHarmony || pc != bRoot || bpc != bBass;
    bHarmony = harmony;
    bRoot = pc;
    bBass = bpc;
    bBassMidi = bassMidiFromPc (bpc);
    bRootBassMidi = bassMidiFromPc (pc);
    backingBus.target = 0.5f;
    if (changed)
    {
        backingOn = true;
        step = 0;
        tickBacking (0.34, 0.025f); // articulate the new chord straight away
    }
}

void FestiveSynth::stopBacking() noexcept
{
    backingOn = false;
    backingBus.target = 0.0f;
}

void FestiveSynth::tickBacking (double eighthSec, float t) noexcept
{
    if (! backingOn || nChord == 0)
        return;
    const auto& def = harmonyDefs()[(size_t) bHarmony];
    const int s = step % 16;
    step = (step + 1) % 16;
    const float e = (float) eighthSec;

    bool hasFifth = false;
    for (int i = 0; i < def.nIntervals; ++i)
        hasFifth |= def.intervals[i] == 7;

    if (s == 0 || s == 8)
    {
        const int beat3 = bBass != bRoot ? bRootBassMidi : (hasFifth && bBassMidi + 7 <= 50 ? bBassMidi + 7 : bBassMidi);
        bass (s == 0 ? bBassMidi : beat3, t, e * 5.2f, s == 0 ? 0.14f : 0.1f, true);
    }
    else if (s == 4 || s == 12)
        bass (bBassMidi + 12, t, e * 2.6f, 0.065f, true);

    if (s == 0 || s == 8)
    {
        int mids[4];
        int nm = 0;
        for (int i = 0; i < nChord && nm < 4; ++i)
            if (chord[(size_t) i] >= 52 && chord[(size_t) i] <= 72)
                mids[nm++] = chord[(size_t) i];
        if (nm > 0)
            pad (mids, nm, t, e * 7.8f, s == 0 ? 0.036f : 0.028f, true);
    }

    int harpPool[24];
    int nh = 0;
    for (int i = 0; i < nChord; ++i)
        if (chord[(size_t) i] >= 58 && chord[(size_t) i] <= 84)
            harpPool[nh++] = chord[(size_t) i];
    if (nh > 0)
    {
        const int wave = s < nh ? s : std::max (0, nh - 1 - ((s - nh) % std::max (1, nh)));
        harp (harpPool[wave % nh], t, e * 2.5f, s % 4 == 0 ? 0.055f : 0.038f, true);
    }

    int highPool[24];
    int nhi = 0;
    for (int i = 0; i < nChord; ++i)
        if (chord[(size_t) i] >= 67 && chord[(size_t) i] <= 86)
            highPool[nhi++] = chord[(size_t) i];
    const int sparkle = nhi > 0 ? highPool[(s >> 1) % nhi] : 72 + bRoot;

    if (s == 0)
        tubularBell (60 + bRoot, t, e * 6.5f, 0.065f, true);
    else if (s == 8 && (def.instrument == Instrument::Bells || bHarmony == 3 || bHarmony == 0))
        tubularBell (67 + bRoot, t, e * 5.5f, 0.048f, true);

    if (s == 2 || s == 6 || s == 10 || s == 14)
        celesta (sparkle, t, e * 2.1f,
                 def.instrument == Instrument::Celesta || def.instrument == Instrument::Glockenspiel ? 0.045f : 0.03f, true);

    if (s % 4 == 3)
        sleighChime (t, 0.018f, true);
}

// ------------------------------------------------------------------ render

void FestiveSynth::process (float* out, int n, double bpm, double ppq) noexcept
{
    // backing clock: the host grid when it plays, otherwise free-running at its tempo
    if (backingOn)
    {
        const double b = clampv (bpm > 0 ? bpm : 88.0, 54.0, 148.0);
        const double eighthSec = 30.0 / b;
        if (ppq >= 0)
        {
            // fire on every eighth-note boundary of the host grid that falls inside this block
            const double ppqEnd = ppq + n / sr * b / 60.0;
            auto k = (int64_t) std::floor (ppq * 2.0);
            if (lastEighth < 0 || lastEighth > k)
                lastEighth = k;
            for (int64_t e = std::max (lastEighth + 1, k); e * 0.5 < ppqEnd; ++e)
            {
                if (e * 0.5 < ppq)
                    continue;
                step = (int) (((e % 16) + 16) % 16); // bar-aligned pattern
                tickBacking (eighthSec, (float) ((e * 0.5 - ppq) * 60.0 / b));
                lastEighth = e;
            }
        }
        else
        {
            lastEighth = -1;
            freeRunEighths += n / sr / eighthSec;
            while (freeRunEighths >= 1.0)
            {
                freeRunEighths -= 1.0;
                tickBacking (eighthSec, 0.0f);
            }
        }
    }

    if (nActive == 0)
    {
        backingBus.skip (n);
        return;
    }

    const float cg = celebrationGain;
    for (auto& v : voices)
    {
        if (! v.active)
            continue;
        for (int i = 0; i < n; ++i)
        {
            if (v.delay > 0)
            {
                --v.delay;
                continue;
            }
            if (v.age >= v.length)
            {
                v.active = false;
                --nActive;
                break;
            }
            // oscillators
            float x;
            if (v.wave1 == 0)
                x = (float) std::sin (twoPi * v.ph1);
            else if (v.wave1 == 1)
                x = (float) (v.ph1 < 0.5 ? 4.0 * v.ph1 - 1.0 : 3.0 - 4.0 * v.ph1);
            else
                x = noise();
            v.ph1 += v.inc1;
            if (v.ph1 >= 1.0)
                v.ph1 -= 1.0;
            if (v.hasOsc2)
            {
                const float y = v.wave2 == 0 ? (float) std::sin (twoPi * v.ph2) : (float) (v.ph2 < 0.5 ? 4.0 * v.ph2 - 1.0 : 3.0 - 4.0 * v.ph2);
                v.ph2 += v.inc2;
                if (v.ph2 >= 1.0)
                    v.ph2 -= 1.0;
                x += y * v.g2;
                if (v.g2Samples > 0)
                {
                    v.g2 *= v.g2Mul;
                    if (--v.g2Samples == 0)
                        v.g2 = v.g2End;
                }
            }
            if (v.filter != 0)
            {
                if (v.fSweep > 0 && (v.age & 31) == 0)
                {
                    const double f = v.fStart * std::pow ((double) v.fEnd / v.fStart, std::min (1.0, (double) v.age / v.fSweep));
                    v.bq.set (Biquad::Type::Lowpass, sr, f, v.fq);
                }
                x = v.bq.process (x);
            }
            // envelope
            if (v.envExp)
                v.env *= v.envMul;
            else
                v.env += v.envAdd;
            if (--v.segLeft <= 0 && v.seg < v.nPts)
            {
                v.env = v.pts[(size_t) v.seg].v;
                ++v.seg;
                segmentEnter (v);
            }
            const float g = v.toBacking ? backingBus.value * backingUserGain : cg;
            out[i] += x * v.env * g;
            ++v.age;
        }
    }
    // the backing bus gain moves at block rate (it only fades)
    backingBus.skip (n);
}
} // namespace tta
