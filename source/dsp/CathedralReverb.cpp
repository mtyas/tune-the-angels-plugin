#include "CathedralReverb.h"

namespace tta
{
ReverbStage reverbStage (int levelIn)
{
    static const ReverbStage stages[] = {
        { 0, 0.55, 0.14, 0.00, 6 },  { 1, 1.25, 0.22, 0.08, 14 }, { 2, 2.15, 0.30, 0.16, 22 },
        { 3, 3.25, 0.38, 0.24, 32 }, { 4, 4.60, 0.45, 0.34, 42 }, { 5, 6.30, 0.52, 0.44, 54 },
        { 6, 8.20, 0.58, 0.54, 64 }, { 7, 10.5, 0.64, 0.65, 74 }, { 8, 13.0, 0.70, 0.76, 85 },
    };
    const int level = clampv (levelIn, 0, 12);
    if (level <= 8)
        return stages[level];
    const int extra = level - 8;
    const auto& b = stages[8];
    return { level, std::min (18.0, b.rt60 + extra * 1.4), std::min (0.78, b.wetMix + extra * 0.02),
             std::min (0.90, b.shimmerMix + extra * 0.04), std::min (110.0, b.preDelayMs + extra * 5) };
}

juce::AudioBuffer<float> buildCathedralIR (const ReverbStage& info, double fs)
{
    const double duration = std::min (14.0, std::max (0.6, info.rt60 * 1.15));
    const int length = (int) std::floor (fs * duration);
    juce::AudioBuffer<float> buffer (2, length);
    buffer.clear();
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    const int preSamples = (int) std::floor (info.preDelayMs / 1000.0 * fs);
    const double decayRate = std::log (1000.0) / std::max (0.3, info.rt60 * fs);
    const double airDecayRate = decayRate * 2.1;

    // the web app's deterministic LCG, so every level sounds exactly like it does there
    uint32_t seed = (uint32_t) (12252026 + info.level * 7919);
    auto rand = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return (double) seed / 4294967295.0 * 2.0 - 1.0;
    };

    const int numEarly = 18 + std::min (16, info.level * 2);
    for (int r = 0; r < numEarly; ++r)
    {
        const double tMs = info.preDelayMs + 4 + std::pow ((double) r / numEarly, 1.55) * (45 + info.level * 14);
        const int idx = (int) std::floor (tMs / 1000.0 * fs);
        if (idx >= 0 && idx < length)
        {
            const double amp = (0.48 / std::sqrt (r + 1.0)) * std::exp (-r * 0.08);
            if (r % 2 == 0)
            {
                left[idx] += (float) amp;
                right[idx] += (float) (amp * 0.35);
            }
            else
            {
                right[idx] += (float) amp;
                left[idx] += (float) (amp * 0.35);
            }
        }
    }

    double lpL = 0, lpR = 0;
    const double dampCoef = std::max (0.12, 0.58 - info.level * 0.032);
    const double fadeSamples = 0.018 * fs;
    const double decayStep = std::exp (-decayRate), airStep = std::exp (-airDecayRate);
    double envBody = 1, envAir = 1;
    for (int i = preSamples; i < length; ++i)
    {
        const double t = i - preSamples;
        const double fadeIn = t < fadeSamples ? t / fadeSamples : 1.0;
        const double nL = rand(), nR = rand();
        lpL += dampCoef * (nL - lpL);
        lpR += dampCoef * (nR - lpR);
        left[i] += (float) ((0.65 * lpL * envBody + 0.35 * nL * envAir) * fadeIn);
        right[i] += (float) ((0.65 * lpR * envBody + 0.35 * nR * envAir) * fadeIn);
        envBody *= decayStep;
        envAir *= airStep;
    }

    double energy = 0;
    for (int i = 0; i < length; ++i)
        energy += (double) left[i] * left[i] + (double) right[i] * right[i];
    energy = std::sqrt (energy * 0.5);
    // L2 normalisation keeps the wet loudness consistent across lengths (as in the web app)
    const double norm = energy > 1e-6 ? 0.55 / energy : 1.0;
    buffer.applyGain ((float) norm);
    return buffer;
}

// Builds impulse responses away from the audio thread, which loads them into the convolution;
// that crossfades to the new space by itself.
class CathedralReverb::Loader : public juce::Thread
{
public:
    explicit Loader (CathedralReverb& r) : juce::Thread ("TTA cathedral builder"), owner (r) { startThread (juce::Thread::Priority::low); }
    ~Loader() override { stopThread (4000); }

    void poke() { notify(); }

    void run() override
    {
        int built = owner.appliedLevel.load();
        while (! threadShouldExit())
        {
            const int want = owner.requestedLevel.load();
            if (want >= 0 && want != built)
            {
                auto ir = buildCathedralIR (reverbStage (want), owner.sr);
                if (threadShouldExit())
                    return;
                owner.handover.offer (std::move (ir), owner.sr, juce::dsp::Convolution::Stereo::yes,
                                      juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no, want);
                built = want;
                continue;
            }
            wait (200);
        }
    }

private:
    CathedralReverb& owner;
};

CathedralReverb::CathedralReverb() = default;
CathedralReverb::~CathedralReverb() { loader.reset(); }

void CathedralReverb::prepare (double sampleRate, int maxBlock)
{
    loader.reset();
    handover.clear(); // it was built for the old sample rate
    sr = sampleRate;
    conv.prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
    wet.setSize (2, maxBlock);
    for (auto* b : { &hpL, &hpR })
        b->set (Biquad::Type::Highpass, sr, 140, 0.65);
    for (auto* b : { &lpL, &lpR })
        b->set (Biquad::Type::Lowpass, sr, 4200, 0.58);
    shimmerBp.set (Biquad::Type::Bandpass, sr, 1150, 0.65);
    shimL.prepare (sr, 0.2);
    shimR.prepare (sr, 0.2);
    for (auto* s : { &dryG, &wetG, &sendG, &fbG })
        s->prepare (sr, 0.2);
    appliedLevel = -1;
    requestedLevel = level;
    // build the current space synchronously so the first note already sounds right
    conv.loadImpulseResponse (buildCathedralIR (reverbStage (level), sr), sr, juce::dsp::Convolution::Stereo::yes,
                              juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    appliedLevel = level;
    setTargets (level, mixMul, shimmerMul, bloom);
    dryG.reset (dryG.target);
    wetG.reset (wetG.target);
    sendG.reset (sendG.target);
    fbG.reset (fbG.target);
    loader = std::make_unique<Loader> (*this);
    reset();
}

void CathedralReverb::reset()
{
    conv.reset();
    for (auto* b : { &hpL, &hpR, &lpL, &lpR, &shimmerBp })
        b->reset();
    shimL.reset();
    shimR.reset();
    quietSamples = 0;
}

void CathedralReverb::setTargets (int newLevel, float mix, float shimmer, float bloomIn) noexcept
{
    newLevel = clampv (newLevel, 0, 12);
    if (newLevel != level || requestedLevel.load() != newLevel)
    {
        level = newLevel;
        requestedLevel = newLevel;
        quietSamples = 0; // stay awake while the convolution fades over to the new space
        if (loader != nullptr)
            loader->poke();
    }
    mixMul = mix;
    shimmerMul = shimmer;
    bloom = clampv (bloomIn, 0.0f, 1.0f);

    const auto st = reverbStage (level);
    const double wetMix = st.wetMix * mix;
    const double baseDry = std::max (0.58, 0.96 - std::min (wetMix, 0.9) * 0.42);
    const double baseWet = wetMix * 0.72;
    const double baseSend = st.shimmerMix * shimmer * 0.24;
    const double baseFb = 0.20 + st.shimmerMix * std::min (1.5f, shimmer) * 0.24;
    const double p = (double) bloom * bloom;
    dryG.target = (float) std::max (0.48, baseDry - p * 0.14);
    wetG.target = (float) std::min (0.85 * std::max (1.0f, mix), baseWet + p * 0.20);
    sendG.target = (float) std::min (0.36 * std::max (1.0f, shimmer), baseSend + p * 0.12);
    fbG.target = (float) std::min (0.55, baseFb + p * 0.10);
}

void CathedralReverb::process (float* L, float* R, int n) noexcept
{
    if (const int loaded = handover.loadInto (conv); loaded >= 0)
        appliedLevel = loaded;

    auto* wl = wet.getWritePointer (0);
    auto* wr = wet.getWritePointer (1);
    const double incL = 2.0 * juce::MathConstants<double>::pi * 0.27 / sr;
    const double incR = 2.0 * juce::MathConstants<double>::pi * 0.39 / sr;
    const double baseL = 0.023 * sr, baseR = 0.037 * sr, depthL = 0.004 * sr, depthR = 0.005 * sr;

    const auto peak = [n] (const float* x) {
        const auto r = juce::FloatVectorOperations::findMinAndMax (x, n);
        return std::max (-r.getStart(), r.getEnd());
    };
    constexpr float silence = 1.0e-6f; // -120 dB
    const bool quietIn = std::max (peak (L), peak (R)) < silence;
    if (quietIn && isAsleep() && appliedLevel.load() == level)
    {
        lfoPhaseL = std::fmod (lfoPhaseL + incL * n, 2.0 * juce::MathConstants<double>::pi);
        lfoPhaseR = std::fmod (lfoPhaseR + incR * n, 2.0 * juce::MathConstants<double>::pi);
        for (auto* s : { &dryG, &wetG, &sendG, &fbG })
            s->reset (s->target);
        return;
    }

    for (int i = 0; i < n; ++i)
    {
        const float send = sendG.next(), fb = fbG.next();
        const float m = shimmerBp.process (0.5f * (L[i] + R[i]) * send);
        const float oL = shimL.read (baseL + depthL * std::sin (lfoPhaseL));
        const float oR = shimR.read (baseR + depthR * std::sin (lfoPhaseR));
        shimL.write (m + fb * oR);
        shimR.write (m + fb * oL);
        lfoPhaseL += incL;
        lfoPhaseR += incR;
        wl[i] = lpL.process (hpL.process (L[i])) + oL;
        wr[i] = lpR.process (hpR.process (R[i])) + oR;
    }
    if (lfoPhaseL > 1e6)
        lfoPhaseL = std::fmod (lfoPhaseL, 2.0 * juce::MathConstants<double>::pi);
    if (lfoPhaseR > 1e6)
        lfoPhaseR = std::fmod (lfoPhaseR, 2.0 * juce::MathConstants<double>::pi);

    float* chans[] = { wl, wr };
    juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
    conv.process (juce::dsp::ProcessContextReplacing<float> (block));

    // a new space must also have been heard by the convolution before the tail counts as faded
    if (quietIn && appliedLevel.load() == level && std::max (peak (wl), peak (wr)) < silence)
        quietSamples = std::min (quietSamples + n, (int) sr);
    else
        quietSamples = 0;

    for (int i = 0; i < n; ++i)
    {
        const float d = dryG.next(), w = wetG.next();
        L[i] = L[i] * d + wl[i] * w;
        R[i] = R[i] * d + wr[i] * w;
    }
}
} // namespace tta
