// The web app's master chain: volume, warmth low-shelf, silk high-shelf, gentle roll-off,
// glue compressor (Web Audio DynamicsCompressor behaviour incl. its auto make-up) and limiter.
#pragma once

#include "Biquad.h"
#include "../Common.h"

namespace tta
{
class Dynamics
{
public:
    void set (double sr, float thresholdDb, float kneeDb, float ratio, float attackS, float releaseS, bool autoMakeup) noexcept;
    void reset() noexcept { grDb = 0; }
    /** Stereo-linked; returns the current gain reduction in dB (positive). */
    float process (float* L, float* R, int n) noexcept;

private:
    float curve (float xDb) const noexcept;
    float T = -24, W = 30, Ratio = 12, attCoef = 0, relCoef = 0, makeup = 1;
    float grDb = 0;
};

class MasterBus
{
public:
    void prepare (double sampleRate);
    void reset();
    void setTargets (float volume, float warmthDb, float silkDb, bool compOn, bool limiterOn) noexcept;
    void process (float* L, float* R, int n) noexcept;

    float compReductionDb() const noexcept { return compGr; }
    float limiterReductionDb() const noexcept { return limGr; }

private:
    double sr = 48000;
    Smoothed gain;
    Biquad warmL, warmR, silkL, silkR, lpL, lpR;
    float warmDb = 0.8f, silkDbV = -3.2f;
    bool comp = true, lim = true, coeffsSet = false;
    Dynamics compressor, limiter;
    float compGr = 0, limGr = 0;
};
} // namespace tta
