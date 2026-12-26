// The choir: MIDI in, four physically modelled angels rendered in parallel, the web app's
// mixing desk and cathedral out. Everything on the audio thread is allocation- and lock-free;
// anything heavy (lyrics, speech, new voices) is built on the message thread and swapped in.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <limits>
#include <tta_core.h>

#include "../Params.h"
#include "../dsp/CathedralReverb.h"
#include "../dsp/FestiveSynth.h"
#include "../dsp/MasterBus.h"
#include "HarmonyDetector.h"
#include "Harmonizer.h"
#include "MpeZones.h"
#include "NoteTuning.h"
#include "SongFollower.h"
#include "TextBank.h"
#include "VoiceAllocator.h"
#include "WorkerPool.h"

namespace tta
{
/** What the editor draws, published ~30 times a second. */
struct StageSnapshot
{
    struct Angel
    {
        bool enabled = true, audible = true, voiced = false, sleeping = true;
        int key = -1, channel = 0, syllable = -1;
        float pitch = 0;    // sung pitch (MIDI, fractional, incl. bend)
        float level = 0;    // output RMS
        float health = 1;   // vocal health 0..1
        int hint = 0, vowelLabel = 3;
        float healths[4] {}; // vowel, breath, purity, grace
        float vowel = 0.5f;  // the vowel sung now, with the finger's slide
        // what the player's hands do to this angel: bend and slide -1..1, wheel and pressure 0..1
        float bend = 0, slide = 0, wheel = 0, pressure = 0;
        TtaTelemetry tele {};
    };
    std::array<Angel, kAngels> angels {};
    HarmonyResult harmony {};
    uint32_t celebrations = 0; // increments on each miracle
    int celebrationHarmony = -1, celebrationRoot = 0;
    int cursor = -1, lyricsCount = 0, speechLines = 0;
    int next = -1; // the syllable chosen for the next note, if the player jumped
    uint32_t lyricsGeneration = 0;
    int mode = 1, reverbLevel = 0, alloc = 0;
    bool fun = false, backingActive = false;
    bool mpe = false;          // MPE is in effect
    int mpeLower = 0, mpeUpper = 0; // member channels per zone
    float cpu = 0;     // time spent computing, as a share of the whole computer
    float cpuCore = 0; // the same, as a share of one core
    float compGr = 0, peakL = 0, peakR = 0;
    double internalRate = 0;
};

class ChoirEngine
{
public:
    ChoirEngine (juce::AudioProcessorValueTreeState&);
    ~ChoirEngine();

    // ---------------------------------------------------------------- audio side
    void prepare (double sampleRate, int maxBlock);
    void releaseResources();

    struct HostInfo
    {
        double bpm = 0, ppq = -1; // ppq < 0: transport stopped
        SongPosition song;
    };

    /** aux: up to four per-angel stereo buffers (may be null). */
    void process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const HostInfo&,
                  std::array<juce::AudioBuffer<float>*, kAngels> aux) noexcept;

    // ---------------------------------------------------------------- message thread
    void setTexts (const juce::String& lyrics, const juce::String& speech, int lang);
    /** Housekeeping: frees what the audio thread let go of, rebuilds voices and texts. ~30 Hz. */
    void messageTick();
    /** 0 restart, 1 previous line, 2 next line, 3 previous syllable, 4 repeat, 5 + n: line n, 99: item `value` */
    void cursorCommand (int op, int value = 0);
    void panic();

    bool readSnapshot (StageSnapshot& s) const noexcept { return snapshot.load (s); }
    const std::vector<SyllableView>& syllables() const noexcept { return syllableView; }
    uint32_t lyricsGeneration() const noexcept { return msLyricsGeneration; }
    juce::String textError() const { return lastTextError; }

    /** Scala scales and MTS-ESP. Saved with the project, not with presets. */
    NoteTuning tuning;

private:
    // ------------------------------------------------------------------ cross-thread plumbing
    struct AngelSet
    {
        std::array<TtaAngel*, kAngels> a {};
        double hostRate = 48000, internalRate = 30500;
        uint32_t generation = 0;
        ~AngelSet()
        {
            for (auto* x : a)
                if (x != nullptr)
                    tta_angel_free (x);
        }
    };

    struct Command
    {
        enum Type : uint8_t { Lyrics, Speech, Voice, Angels, Cursor, Panic } type = Panic;
        void* ptr = nullptr;
        int angel = 0, op = 0, value = 0;
        uint32_t generation = 0;
        float female = 0, child = 0;
    };

    struct Garbage
    {
        enum Type : uint8_t { Lyrics, Speech, Voice, Angels } type = Lyrics;
        void* ptr = nullptr;
    };

    struct AEv
    {
        enum Type : uint8_t { On, Off, Retarget, Bend, Expr, AllOff, Touch };
        int offset = 0;
        Type type = On;
        bool flag = false; // On: legato, Off: next is melisma, AllOff: hard
        int syllable = -1;
        double midi = 0, from = 0, value = 0;
        float velocity = 0, gate = 1, press = 1, bright = 0, vib = 0;
        float level = 1, treble = 1; // On, Touch: what the velocity does to loudness and brightness
    };
    static constexpr int kMaxEvents = 256;

    juce::AudioProcessorValueTreeState& apvts;
    ParamRefs p;

    SpscQueue<Command, 256> commands;
    SpscQueue<Garbage, 512> garbage;
    std::vector<Command> pendingCommands; // message thread: commands waiting for queue space

    // audio-thread owned
    AngelSet* angels = nullptr;
    LyricsPack* lyrics = nullptr;
    SpeechPack* speech = nullptr;
    uint32_t lyricsGen = 0;

    WorkerPool pool;
    VoiceAllocator alloc;
    AllocEvents allocEvents;
    std::array<std::array<AEv, kMaxEvents>, kAngels> events {};
    std::array<int, kAngels> nEvents {};

    double sr = 48000;
    int maxBlock = 512;
    int64_t clock = 0;

    struct AngelRt
    {
        double midi = 60;      // pitch last sent to the core
        int pitch = -1;        // allocator pitch (key after fold)
        int syllable = -1, channel = 1, key = -1;
        bool sounding = false;
        int cursor = -1;       // per-angel lyric cursor
        TtaTune tune {};
        TtaTuneInfo info {};
        bool tuneValid = false;
        double pitchOffset = 0;
        float polyPress = 0;
        double bendSemis = 0;  // bend last sent to the core, in semitones
        // MPE: once its key is released the angel stops following its channel, which the
        // controller is about to give to a new note; its release keeps the last expression.
        bool detached = false;
        float frozenExpr = 1;
        float slide = 0, slideSmoothed = 0; // CC74, -1..1 around the centre
        float wheel = 0, pressure = 0;      // as last sent to the core, for the display
        Smoothed touch, treble;             // the key's velocity: loudness, and level of the highs
        float trebleState = 0;
        double bendRatio = 1, waveDepth = 0, waveDepthTarget = 0, wavePhase = 0; // the wheel's vibrato on speech
        double busy = 0;                    // seconds spent on the last chunk
        Biquad hp, body, deHarsh, lp;
        Smoothed gain;
        std::vector<float> buf;
        TtaTelemetry tele {};
    };
    std::array<AngelRt, kAngels> rt;

    std::array<float, 17> chanBend {}, chanMod {}, chanPress {}, chanBreath {}, chanExpr {}, chanSlide {};
    bool softPedal = false;

    // MPE
    MpeZones zones;
    bool mpeOn = false, bendDirty = true;
    float lastBendRange = -1, lastMpeBendRange = -1;

    // lyric cursor
    int cursor = -1, forcedNext = -1;
    int64_t lastAdvance = std::numeric_limits<int64_t>::min() / 2;

    SongFollower songFollower;

    // auto harmony: the parts below each melody key, and which channel sounds each added key
    struct Added
    {
        std::array<int, Harmonizer::kParts> keys {};
        int n = 0;
    };
    std::array<Added, 128> added {};
    std::array<uint8_t, 128> addedUses {}, addedChannel {};

    // cached settings
    Mode mode = Mode::Sing;
    int lastMode = -1;
    float lastBrilliance = -1;
    bool snapshotDue = false;
    int snapshotCountdown = 0;
    double harmonyClock = 0;

    // mix
    std::array<float, kAngels> panL {}, panR {};
    Biquad ensLp;
    ModDelay ensL, ensR;
    double ensPhaseL = 0, ensPhaseR = 0;
    juce::AudioBuffer<float> mix;
    std::vector<float> festiveBuf;
    CathedralReverb reverb;
    FestiveSynth festive;
    MasterBus master;
    HarmonyDetector harmony;
    HarmonyResult lastHarmony;
    double backingGrace = 0;
    uint32_t celebrations = 0;
    int celebrationHarmony = -1, celebrationRoot = 0;
    float cpuLoad = 0;
    double poolSeconds = 0, jobSeconds = 0;
    float trebleCoef = 0.1f;
    Seqlock<StageSnapshot> snapshot;
    StageSnapshot snap;

    // message-thread state
    std::array<float, kAngels> msFemale {}, msChild {};
    std::array<float, kAngels> pendingFemale {}, pendingChild {};
    std::array<double, kAngels> bodyChangedAt {};
    int msQuality = -1;
    double msHostRate = 0;
    uint32_t msGeneration = 0;
    double msInternalRate = 30500;
    juce::String msLyricsText, msSpeechText;
    int msLang = 0;
    float msSpeechRate = 1;
    bool lyricsBuiltWithDict = false;
    uint32_t msLyricsGeneration = 0;
    std::vector<SyllableView> syllableView;
    juce::String lastTextError;

    // helpers
    std::unique_ptr<AngelSet> makeAngelSet (double hostRate, int quality);
    void send (const Command&);
    void flushPending();
    void freeGarbage (const Garbage&);
    void rebuildLyrics();
    void rebuildSpeech();

    void drainCommands() noexcept;
    void applyAngelSet() noexcept;
    void readParams (int chunk) noexcept;
    void handleMidi (const juce::MidiMessage&, int offset) noexcept;
    void emitAlloc (int offset, int newChannel, int newKey) noexcept;
    void push (int angel, const AEv&) noexcept;
    void pushExpression (int angel, int offset) noexcept;
    void pushBend (int angel, int offset) noexcept;
    bool follows (int angel, int channel) const noexcept;
    double bendSemitones (int channel) const noexcept;
    float zoneValue (const std::array<float, 17>&, int channel) const noexcept;
    float exprGain (int angel) const noexcept;
    void detach (int angel) noexcept;
    void resetChannel (int channel) noexcept;
    void melodyOn (int channel, int key, float velocity, int offset) noexcept;
    void keyOff (int channel, int key, int offset) noexcept;
    void dropHarmony (int melodyKey, int offset) noexcept;
    void silenceAll (AllocEvents& out) noexcept;
    int nextSyllable (int angel, int offset) noexcept;
    int peekNextSyllable (int angel) const noexcept;
    int itemCount() const noexcept;
    bool melismaAt (int index) const noexcept;
    void applyCursorOp (int op, int value) noexcept;
    double pitchOf (int angel, int pitch) const noexcept;
    void renderAngel (int a, int n) noexcept;
    static void renderJob (void* ctx, int index);
    void processChunk (float* L, float* R, int n, const HostInfo&, std::array<juce::AudioBuffer<float>*, kAngels>& aux, int auxOffset) noexcept;
    void updateHarmony (double dt) noexcept;
    void publishSnapshot() noexcept;
    int renderN = 0;
};
} // namespace tta
