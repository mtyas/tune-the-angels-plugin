// Port of the web app's HarmonyDetector: recognises the chord the angels sing, how pure it is,
// and when it "locks" into a miracle. Allocation-free so it can run on the audio thread.
#pragma once

#include "../Common.h"

namespace tta
{
enum class Instrument { Celesta, Harp, Bells, Organ, Glockenspiel, Sleigh };

struct HarmonyDef
{
    const char* id;
    const char* name;
    const char* shortLabel;
    const char* poeticName;
    const char* description;
    int intervals[4];
    int nIntervals;
    uint32_t colour, secondary;
    Instrument instrument;
};

constexpr int kHarmonies = 12;
const std::array<HarmonyDef, kHarmonies>& harmonyDefs();
const char* noteName (int pc);

struct HarmonyInput
{
    std::array<double, kAngels> midi {};   // pitch each angel sings (fractional)
    std::array<double, kAngels> health {}; // 0..1 vocal health
    std::array<bool, kAngels> audible {};
    std::array<int, kAngels> low {}, high {}; // ranges for target suggestions
};

struct HarmonyResult
{
    int detected = -1, nearMatch = -1; // indices into harmonyDefs()
    int rootPc = 0, bassPc = 0;
    bool inverted = false;
    int alias = 0; // 0 none, 1 "Sus2" (sus4 over its 4th), 2 "m6" (half-dim over its 3rd)
    double pitchPrecision = 0, choirHealth = 0, quality = 0, proximity = 0, lockProgress = 0;
    double maxCents = 0, avgCents = 0;
    std::array<int, kAngels> deviationCents {};
    std::array<int, kAngels> targetMidi {};
    int activeCount = 0;
    bool cleanPitch = false, healthy = false;
    bool triggered = false, isRepeat = false; // a miracle fired on this evaluation
};

class HarmonyDetector
{
public:
    void reset() noexcept;
    HarmonyResult evaluate (const HarmonyInput&, double dtSeconds, double nowSeconds) noexcept;

private:
    double lockProgress = 0, lastTriggerTime = -100;
    int activeHarmony = -1, lastDetected = -1;
    int lastSigHarmony = -1, lastSigRoot = -1, lastSigBass = -1;
};
} // namespace tta
