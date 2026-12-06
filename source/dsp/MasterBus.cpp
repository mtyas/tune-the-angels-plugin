#include "MasterBus.h"

namespace tta
{
void Dynamics::set (double sr, float thresholdDb, float kneeDb, float ratio, float attackS, float releaseS, bool autoMakeup) noexcept
{
    T = thresholdDb;
    W = kneeDb;
    Ratio = ratio;
    attCoef = (float) std::exp (-1.0 / (sr * attackS));
    relCoef = (float) std::exp (-1.0 / (sr * releaseS));
    // Web Audio: make-up = (1 / gain at 0 dBFS) ^ 0.6
    makeup = autoMakeup ? dbToGain (-0.6f * (curve (0.0f) - 0.0f)) : 1.0f;
}

float Dynamics::curve (float x) const noexcept
{
    const float over = x - T;
    if (2.0f * over < -W)
        return x;
    if (W > 0 && 2.0f * std::abs (over) <= W)
    {
        const float k = over + W * 0.5f;
        return x + (1.0f / Ratio - 1.0f) * k * k / (2.0f * W);
    }
    return T + over / Ratio;
}

float Dynamics::process (float* L, float* R, int n) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const float peak = std::max (std::abs (L[i]), std::abs (R[i]));
        const float x = peak > 1e-6f ? 20.0f * std::log10 (peak) : -120.0f;
        const float target = x - curve (x); // desired reduction (>= 0)
        const float c = target > grDb ? attCoef : relCoef;
        grDb = target + (grDb - target) * c;
        const float g = dbToGain (-grDb) * makeup;
        L[i] *= g;
        R[i] *= g;
    }
    return grDb;
}

void MasterBus::prepare (double sampleRate)
{
    sr = sampleRate;
    gain.prepare (sr, 0.04);
    lpL.set (Biquad::Type::Lowpass, sr, 6200, 0.58);
    lpR.set (Biquad::Type::Lowpass, sr, 6200, 0.58);
    coeffsSet = false;
    compressor.set (sr, -14.0f, 16.0f, 2.4f, 0.020f, 0.22f, true);
    limiter.set (sr, -1.5f, 2.0f, 20.0f, 0.002f, 0.09f, false);
    setTargets (gain.target, warmDb, silkDbV, comp, lim);
    gain.reset (gain.target);
    reset();
}

void MasterBus::reset()
{
    for (auto* b : { &warmL, &warmR, &silkL, &silkR, &lpL, &lpR })
        b->reset();
    compressor.reset();
    limiter.reset();
}

void MasterBus::setTargets (float volume, float warmthDb, float silkDb, bool compOn, bool limiterOn) noexcept
{
    gain.target = volume;
    if (warmthDb != warmDb || silkDb != silkDbV || ! coeffsSet)
    {
        warmDb = warmthDb;
        silkDbV = silkDb;
        coeffsSet = true;
        warmL.set (Biquad::Type::Lowshelf, sr, 180, 0, warmDb);
        warmR.set (Biquad::Type::Lowshelf, sr, 180, 0, warmDb);
        silkL.set (Biquad::Type::Highshelf, sr, 4400, 0, silkDbV);
        silkR.set (Biquad::Type::Highshelf, sr, 4400, 0, silkDbV);
    }
    comp = compOn;
    lim = limiterOn;
}

void MasterBus::process (float* L, float* R, int n) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const float g = gain.next();
        L[i] = lpL.process (silkL.process (warmL.process (L[i] * g)));
        R[i] = lpR.process (silkR.process (warmR.process (R[i] * g)));
    }
    compGr = comp ? compressor.process (L, R, n) : 0.0f;
    limGr = lim ? limiter.process (L, R, n) : 0.0f;
    for (int i = 0; i < n; ++i)
    {
        L[i] = clampv (L[i], -1.0f, 1.0f);
        R[i] = clampv (R[i], -1.0f, 1.0f);
    }
}
} // namespace tta
