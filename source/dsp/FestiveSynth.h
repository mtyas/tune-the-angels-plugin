// Real-time port of the web app's FestiveSynth: celesta, harp, tubular bells, organ pedal,
// warm pads, glockenspiel and sleigh chimes for harmony "miracles", plus the festive backing
// band that follows the locked chord (synced to the host tempo).
#pragma once

#include "Biquad.h"
#include "../Common.h"

namespace tta
{
class FestiveSynth
{
public:
    void prepare (double sampleRate);
    void reset();

    /** A one-shot celebration burst for a newly locked harmony (index into harmonyDefs()). */
    void celebrate (int harmony, int rootPc, int bassPc, const double* angelMidis, int nMidis) noexcept;

    /** Keep the backing band playing over this chord (call repeatedly while it holds). */
    void updateBacking (int harmony, int rootPc, int bassPc, const double* angelMidis, int nMidis) noexcept;
    void stopBacking() noexcept;
    bool backingActive() const noexcept { return backingOn; }

    void setGains (float celebration, float backing) noexcept
    {
        celebrationGain = celebration;
        backingUserGain = backing;
    }

    /** Adds mono output. `ppq` < 0 when the host transport is stopped. */
    void process (float* out, int n, double bpm, double ppq) noexcept;

    bool isSilent() const noexcept { return nActive == 0 && backingBus.value < 1e-5f; }

private:
    struct Point
    {
        float t, v;
        uint8_t type; // 0 linear, 1 exponential, 2 step
    };

    struct Voice
    {
        bool active = false;
        bool toBacking = false;
        int delay = 0;
        int64_t age = 0;
        // oscillators: wave 0 sine, 1 triangle, 2 noise
        uint8_t wave1 = 0, wave2 = 0;
        bool hasOsc2 = false;
        double ph1 = 0, ph2 = 0, inc1 = 0, inc2 = 0;
        float g2 = 0, g2End = 0, g2Mul = 1;
        int g2Samples = 0;
        // filter
        uint8_t filter = 0; // 0 none, 1 lowpass, 2 bandpass
        Biquad bq;
        float fStart = 0, fEnd = 0, fq = 1;
        int fSweep = 0;
        // envelope
        std::array<Point, 5> pts {};
        int nPts = 0, seg = 0, segLeft = 0;
        float env = 0, envAdd = 0, envMul = 1;
        bool envExp = false;
        int64_t length = 0;
    };

    struct VoiceSpec
    {
        uint8_t wave1 = 0, wave2 = 0;
        bool hasOsc2 = false;
        double hz = 440, hz2 = 0;
        float g2 = 0, g2End = 0, g2Time = 0;
        uint8_t filter = 0;
        float fStart = 0, fEnd = 0, fq = 1, fSweepTime = 0;
        std::array<Point, 5> pts {};
        int nPts = 0;
        float stopAt = 0;
    };

    static constexpr int kVoices = 256;
    std::array<Voice, kVoices> voices {};
    int nActive = 0;
    double sr = 48000;
    uint32_t noiseState = 0x9e3779b9u;
    float celebrationGain = 1, backingUserGain = 1;

    // backing band
    bool backingOn = false;
    int bHarmony = 0, bRoot = 0, bBass = 0, bBassMidi = 36, bRootBassMidi = 36;
    std::array<int, 24> chord {};
    int nChord = 0;
    int step = 0;
    int64_t lastEighth = -1;
    double freeRunEighths = 0;
    tta::Smoothed backingBus;

    void start (const VoiceSpec&, float delaySec, bool toBacking) noexcept;
    void tickBacking (double eighthSec, float delaySec) noexcept;
    float noise() noexcept;
    void segmentEnter (Voice&) noexcept;

    // instruments (port of the web building blocks)
    void bass (int midi, float t, float dur, float peak, bool backing) noexcept;
    void pad (const int* midis, int n, float t, float dur, float peakPerNote, bool backing) noexcept;
    void harp (int midi, float t, float dur, float peak, bool backing) noexcept;
    void celesta (int midi, float t, float dur, float peak, bool backing) noexcept;
    void tubularBell (int midi, float t, float dur, float peak, bool backing) noexcept;
    void sleighChime (float t, float peak, bool backing) noexcept;
    void glockenspiel (const int* notes, int n, float t) noexcept;
};
} // namespace tta
