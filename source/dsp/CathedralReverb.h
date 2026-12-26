// The web app's progressive cathedral: 13 sacred spaces from a snowy clearing to an infinite
// celestial choir, a convolution with procedurally sculpted impulse responses, a stereo shimmer
// halo and the "proximity bloom" that swells as the choir nears a harmony.
#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Biquad.h"
#include "ImpulseHandover.h"
#include "../Common.h"

namespace tta
{
struct ReverbStage
{
    int level;
    double rt60, wetMix, shimmerMix, preDelayMs;
};

ReverbStage reverbStage (int level);
juce::AudioBuffer<float> buildCathedralIR (const ReverbStage&, double sampleRate);

class CathedralReverb
{
public:
    CathedralReverb();
    ~CathedralReverb();

    void prepare (double sampleRate, int maxBlock);
    void reset();

    /** Audio thread. level 0..12; mix/shimmer are user multipliers (1 = the web app); bloom 0..1. */
    void setTargets (int level, float mix, float shimmer, float bloom) noexcept;

    /** In-place stereo processing. */
    void process (float* left, float* right, int n) noexcept;

    /** Nothing goes in and the last echo has faded: process() leaves the (silent) signal alone. */
    bool isAsleep() const noexcept { return quietSamples >= (int) (0.5 * sr); }
    int currentLevel() const noexcept { return appliedLevel.load(); }

private:
    class Loader;
    std::unique_ptr<Loader> loader;
    juce::dsp::Convolution conv { juce::dsp::Convolution::NonUniform { 1024 } };
    ImpulseHandover handover;

    double sr = 48000;
    std::atomic<int> requestedLevel { -1 }, appliedLevel { -1 };
    int level = 0;
    float mixMul = 1, shimmerMul = 1, bloom = 0;

    Biquad hpL, hpR, lpL, lpR, shimmerBp;
    ModDelay shimL, shimR;
    double lfoPhaseL = 0, lfoPhaseR = 0;
    int quietSamples = 0;
    juce::AudioBuffer<float> wet;
    tta::Smoothed dryG, wetG, sendG, fbG;
};
} // namespace tta
