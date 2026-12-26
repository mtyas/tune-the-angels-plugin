// Headless smoke test of the complete plugin processor: plays MIDI through every mode and allocation,
// checks the audio is finite, audible and bounded, round-trips the state, loads every factory preset,
// exercises undo, opens/closes the editor and checks shutdown does not hang.
#if defined (__APPLE__)
 #include <CoreFoundation/CoreFoundation.h>
#endif
#include <atomic>
#include <cstdio>
#include <thread>

#include "dsp/CathedralReverb.h"
#include "PluginProcessor.h"

static int failures = 0, checks = 0;
#define CHECK(cond)                                                          \
    do                                                                       \
    {                                                                        \
        ++checks;                                                            \
        if (! (cond))                                                        \
        {                                                                    \
            ++failures;                                                      \
            std::printf ("  FAILED line %d: %s\n", __LINE__, #cond);         \
        }                                                                    \
    } while (0)

namespace
{
constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

struct Stats
{
    float peak = 0;
    double rms = 0;
    bool finite = true;
};

void setParam (TuneTheAngelsProcessor& p, const char* id, float plain)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
}

// The test body runs on its own thread (playing the part of the audio thread and the host);
// the main thread runs the JUCE message loop, so the processor's timers work as in a real host.
void pumpMessages (int ms) { juce::Thread::sleep (ms); }

template <typename Fn>
void onMessageThread (Fn&& fn)
{
    juce::MessageManager::getInstance()->callFunctionOnMessageThread (
        [] (void* ctx) -> void* {
            (*static_cast<Fn*> (ctx))();
            return nullptr;
        },
        &fn);
}

/** Renders `seconds` of audio, sending `midi` at the start. */
Stats render (TuneTheAngelsProcessor& p, double seconds, juce::MidiBuffer first = {})
{
    juce::AudioBuffer<float> buf (2, kBlock);
    Stats s;
    double sum = 0;
    long n = 0;
    const int blocks = (int) (seconds * kRate / kBlock);
    for (int b = 0; b < blocks; ++b)
    {
        buf.clear();
        juce::MidiBuffer midi;
        if (b == 0)
            midi = first;
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < kBlock; ++i)
            {
                const float v = buf.getSample (c, i);
                if (! std::isfinite (v))
                    s.finite = false;
                s.peak = std::max (s.peak, std::abs (v));
                sum += (double) v * v;
                ++n;
            }
        if (b % 8 == 0)
            pumpMessages (1);
    }
    s.rms = n > 0 ? std::sqrt (sum / (double) n) : 0;
    return s;
}

/** One held note, dry: its level in dB, and how far its pitch swings, in cents. */
struct Held
{
    double level = 0, vibrato = 0;
};

Held holdNote (TuneTheAngelsProcessor& p, int velocity, int wheel)
{
    constexpr int key = 55;
    const double period = kRate / 195.998;
    juce::MidiBuffer m;
    m.addEvent (juce::MidiMessage::controllerEvent (1, 121, 0), 0); // no bend left over from before
    m.addEvent (juce::MidiMessage::controllerEvent (1, 1, wheel), 1);
    m.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) velocity), 2);
    std::vector<float> x;
    juce::AudioBuffer<float> buf (2, kBlock);
    const auto blocks = (int) (2.2 * kRate / kBlock);
    for (int b = 0; b < blocks; ++b)
    {
        buf.clear();
        p.processBlock (buf, m);
        m.clear();
        x.insert (x.end(), buf.getReadPointer (0), buf.getReadPointer (0) + kBlock);
    }
    m.addEvent (juce::MidiMessage::controllerEvent (1, 1, 0), 0);
    m.addEvent (juce::MidiMessage::allNotesOff (1), 1);
    render (p, 1.5, m);

    Held h;
    const auto from = (size_t) kRate;
    double sum = 0;
    for (size_t i = from; i < x.size(); ++i)
        sum += (double) x[i] * x[i];
    h.level = 10.0 * std::log10 (sum / (double) (x.size() - from) + 1e-20);

    // the lag at which the sound repeats, every 10 ms
    constexpr int window = 1200;
    std::vector<double> cents;
    for (size_t at = from; at + window + (size_t) (period * 1.3) < x.size(); at += 480)
    {
        const int lo = (int) (period * 0.85), hi = (int) (period * 1.18);
        std::vector<double> c ((size_t) (hi - lo + 1));
        for (int lag = lo; lag <= hi; ++lag)
        {
            double xy = 0, yy = 1e-20;
            for (size_t i = at; i < at + window; ++i)
            {
                xy += (double) x[i] * x[i + (size_t) lag];
                yy += (double) x[i + (size_t) lag] * x[i + (size_t) lag];
            }
            c[(size_t) (lag - lo)] = xy / std::sqrt (yy);
        }
        const auto k = (size_t) (std::max_element (c.begin(), c.end()) - c.begin());
        if (k == 0 || k + 1 == c.size())
            continue;
        const double d = 0.5 * (c[k - 1] - c[k + 1]) / (c[k - 1] - 2 * c[k] + c[k + 1]);
        cents.push_back (1200.0 * std::log2 (((double) lo + (double) k + d) / period));
    }
    double mean = 0, var = 0;
    for (double c : cents)
        mean += c / (double) cents.size();
    for (double c : cents)
        var += (c - mean) * (c - mean) / (double) cents.size();
    h.vibrato = std::sqrt (2.0 * var);
    return h;
}

juce::MidiBuffer chord (std::initializer_list<int> keys, bool on = true, int channel = 1)
{
    juce::MidiBuffer m;
    int t = 0;
    for (int k : keys)
        m.addEvent (on ? juce::MidiMessage::noteOn (channel, k, (juce::uint8) 100) : juce::MidiMessage::noteOff (channel, k), t++);
    return m;
}
} // namespace


// ------------------------------------------------------------------ render mode (TTA_RENDER_DIR)
// Writes scripted performances to WAV files for listening and click/resonance analysis.
namespace
{
struct Ev
{
    double t;
    bool on;
    int key, vel;
};

std::vector<Ev> scenario (const juce::String& name)
{
    std::vector<Ev> e;
    auto chordAt = [&] (double t, double len, std::initializer_list<int> keys, int vel, double roll = 0.0) {
        double dt = 0;
        for (int k : keys)
        {
            e.push_back ({ t + dt, true, k, vel });
            e.push_back ({ t + len, false, k, 0 });
            dt += roll;
        }
    };
    const std::initializer_list<int> prog[] = { { 48, 55, 64, 72 }, { 45, 57, 64, 72 }, { 41, 57, 65, 69 }, { 43, 55, 62, 71 } };
    if (name == "staccato")
        for (int i = 0; i < 12; ++i)
            chordAt (0.3 + i * 0.7, 0.35, prog[i % 4], 60 + (i * 17) % 67);
    else if (name == "legato")
        for (int i = 0; i < 10; ++i)
            chordAt (0.3 + i * 0.9, 0.93, prog[i % 4], 90); // 30 ms overlap: re-voicing
    else if (name == "repeat")
        for (int i = 0; i < 16; ++i)
            chordAt (0.3 + i * 0.18, 0.12, prog[0], 100);
    else if (name == "roll")
        for (int i = 0; i < 8; ++i)
            chordAt (0.3 + i * 1.1, 0.8, prog[i % 4], 100, 0.012); // inside the chord window
    else if (name == "single")
        for (int i = 0; i < 12; ++i)
        {
            const int k = 52 + (i * 5) % 24;
            e.push_back ({ 0.3 + i * 0.6, true, k, 110 });
            e.push_back ({ 0.3 + i * 0.6 + (i % 2 ? 0.25 : 0.55), false, k, 0 });
        }
    else if (name == "human") // chords as fingers really play them: staggered on and off
        for (int i = 0; i < 6; ++i)
        {
            int j = 0;
            for (int k : prog[i % 4])
            {
                e.push_back ({ 0.3 + i * 1.6 + j * 0.011, true, k, 95 });
                e.push_back ({ 0.3 + i * 1.6 + 0.8 + ((j * 3) % 4) * 0.055, false, k, 0 });
                ++j;
            }
        }
    else if (name == "layer") // notes added one by one, then released one by one
    {
        const int keys[] = { 60, 55, 67, 48 };
        for (int r = 0; r < 2; ++r)
            for (int j = 0; j < 4; ++j)
            {
                e.push_back ({ 0.3 + r * 4.6 + j * 0.45, true, keys[j], 100 });
                e.push_back ({ 0.3 + r * 4.6 + 2.2 + j * 0.45, false, keys[j], 0 });
            }
    }
    std::sort (e.begin(), e.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t || (a.t == b.t && ! a.on && b.on); });
    return e;
}

double worstBlockMs = 0, totalBlockMs = 0;
long nBlocks = 0;

void renderScenario (TuneTheAngelsProcessor& p, const std::vector<Ev>& evs, double seconds, const juce::File& out)
{
    juce::AudioBuffer<float> all (2, (int) (seconds * kRate) + kBlock);
    all.clear();
    juce::AudioBuffer<float> buf (2, kBlock);
    size_t next = 0;
    for (int pos = 0; pos + kBlock <= all.getNumSamples(); pos += kBlock)
    {
        juce::MidiBuffer midi;
        while (next < evs.size() && (int) (evs[next].t * kRate) < pos + kBlock)
        {
            const auto& e = evs[next++];
            const int off = juce::jlimit (0, kBlock - 1, (int) (e.t * kRate) - pos);
            midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.key, (juce::uint8) e.vel) : juce::MidiMessage::noteOff (1, e.key), off);
        }
        buf.clear();
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        p.processBlock (buf, midi);
        const auto took = juce::Time::getMillisecondCounterHiRes() - t0;
        worstBlockMs = std::max (worstBlockMs, took);
        totalBlockMs += took;
        ++nBlocks;
        for (int c = 0; c < 2; ++c)
            all.copyFrom (c, pos, buf, c, 0, kBlock);
        if ((pos / kBlock) % 16 == 0)
            pumpMessages (1);
    }
    out.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (out), kRate, 2, 32, {}, 0));
    w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
}

// A held chord while one control moves between 2 s and 4 s, as a knob drag or the mod wheel would.
void renderControls (TuneTheAngelsProcessor& p, const juce::File& dir)
{
    for (auto what : { "none", "vowel", "breath", "purity", "grace", "volume", "wheel" })
    {
        juce::AudioBuffer<float> all (2, (int) (6.0 * kRate));
        all.clear();
        // TTA_BLOCK: fixed host block size; 0 = random 1..96, as hosts that split at automation do
        const int fixed = juce::SystemStats::getEnvironmentVariable ("TTA_BLOCK", "256").getIntValue();
        juce::Random rnd (7);
        double worst = 0, total = 0;
        int n = 0, lastCc = -1;
        for (int pos = 0, len = 0; pos + 512 <= all.getNumSamples(); pos += len)
        {
            len = fixed > 0 ? fixed : 1 + rnd.nextInt (96);
            juce::AudioBuffer<float> buf (2, len);
            const double t = pos / kRate;
            juce::MidiBuffer midi;
            if (pos == 0)
                midi = chord ({ 48, 55, 64, 72 });
            if (t >= 2.0 && t < 4.0)
            {
                const auto x = (float) (0.5 + 0.5 * std::sin ((t - 2.0) * juce::MathConstants<double>::twoPi));
                const juce::String w (what);
                if (w == "wheel")
                    for (int off = 0; off < len; off += 64)
                    {
                        const int cc = juce::roundToInt (x * 127.0f);
                        if (cc != lastCc)
                            midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, lastCc = cc), off);
                    }
                else if (w != "none")
                    for (int a = 1; a <= 4; ++a)
                    {
                        const auto id = "a" + juce::String (a) + "_" + (w == "volume" ? juce::String ("vol") : w);
                        if (auto* prm = p.apvts.getParameter (id))
                            prm->setValueNotifyingHost (0.35f + 0.4f * x);
                    }
            }
            buf.clear();
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            p.processBlock (buf, midi);
            const auto took = juce::Time::getMillisecondCounterHiRes() - t0;
            worst = std::max (worst, took);
            total += took;
            ++n;
            for (int c = 0; c < 2; ++c)
                all.copyFrom (c, pos, buf, c, 0, len);
            if (n % 64 == 0)
                pumpMessages (1);
        }
        auto out = dir.getChildFile (juce::String ("ctl_") + what + ".wav");
        out.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> wr (wav.createWriterFor (new juce::FileOutputStream (out), kRate, 2, 32, {}, 0));
        wr->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
        std::printf ("ctl %s: cpu %.0f%% of real time, block mean %.3f ms, worst %.2f ms", what, total / 60.0, total / n, worst);
        std::puts ("");
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::allSoundOff (1), 0);
        off.addEvent (juce::MidiMessage::controllerEvent (1, 1, 0), 1);
        render (p, 0.1, off);
        onMessageThread ([&] { p.presets.initialise(); });
        setParam (p, "reverbMix", 0.0f);
        setParam (p, "shimmer", 0.0f);
        setParam (p, "ensemble", 0.0f);
        setParam (p, "mode", 0.0f);
        render (p, 2.0);
    }
}

void runRenders (const juce::File& dir)
{
    std::unique_ptr<TuneTheAngelsProcessor> proc;
    onMessageThread ([&] { proc = std::make_unique<TuneTheAngelsProcessor>(); });
    auto& p = *proc;
    p.setPlayConfigDetails (0, 2, kRate, kBlock);
    p.prepareToPlay (kRate, kBlock);
    const auto lyr = juce::SystemStats::getEnvironmentVariable ("TTA_RENDER_LYRICS", {});
    if (lyr.isNotEmpty())
        onMessageThread ([&] { p.setText ("lyrics", lyr); });
    pumpMessages (800);
    const auto only = juce::SystemStats::getEnvironmentVariable ("TTA_RENDER_ONLY", {});
    if (only == "ctl")
    {
        setParam (p, "reverbMix", 0.0f);
        setParam (p, "shimmer", 0.0f);
        setParam (p, "ensemble", 0.0f);
        setParam (p, "mode", 0.0f);
        pumpMessages (300);
        renderControls (p, dir);
        onMessageThread ([&] { proc.reset(); });
        return;
    }
    for (int fx = 0; fx < 2; ++fx)
    {
        setParam (p, "reverbMix", fx ? 1.0f : 0.0f);
        setParam (p, "shimmer", fx ? 1.0f : 0.0f);
        setParam (p, "ensemble", fx ? 0.08f : 0.0f);
        for (int mode = 0; mode < 2; ++mode)
        {
            setParam (p, "mode", (float) mode);
            pumpMessages (300);
            for (auto name : { "staccato", "legato", "repeat", "roll", "single", "human", "layer" })
            {
                const auto tag = juce::String (mode == 0 ? "vowel" : "sing") + "_" + name + (fx ? "_fx" : "_dry");
                if (only.isNotEmpty() && ! tag.contains (only))
                    continue;
                renderScenario (p, scenario (name), 10.0, dir.getChildFile (tag + ".wav"));
                std::printf ("rendered %s\n", tag.toRawUTF8());
                std::printf ("   block mean %.2f ms, worst %.2f ms (budget %.2f)", totalBlockMs / (double) nBlocks, worstBlockMs, 1000.0 * kBlock / kRate);
                std::puts ("");
                worstBlockMs = totalBlockMs = 0;
                nBlocks = 0;
                juce::MidiBuffer off;
                off.addEvent (juce::MidiMessage::allSoundOff (1), 0);
                render (p, 0.1, off);
                render (p, 2.0);
            }
        }
    }
    onMessageThread ([&] { proc.reset(); });
}
} // namespace

static void runTests (const juce::String& part);

// No argument runs everything; "features" (harmony, tuning, words in time) and "basics" are the two halves
int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0); // if it crashes, what it said is not lost
    juce::ScopedJuceInitialiser_GUI gui;
    std::atomic<bool> finished { false };
    const juce::String part (argc > 1 ? argv[1] : "");
    std::thread t ([&finished, part] {
        const auto dir = juce::SystemStats::getEnvironmentVariable ("TTA_RENDER_DIR", {});
        if (dir.isNotEmpty())
            runRenders (juce::File (dir));
        else
            runTests (part);
        finished = true;
        juce::MessageManager::getInstance()->stopDispatchLoop();
    });
   #if defined (__APPLE__)
    // In a console program JUCE's dispatch loop returns at once on macOS, so run the main loop directly
    while (! finished)
        CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.02, false);
   #else
    juce::MessageManager::getInstance()->runDispatchLoop();
   #endif
    t.join();
    return failures == 0 ? 0 : 1;
}

namespace
{
/** The keys being sung, lowest first */
std::vector<int> sungKeys (TuneTheAngelsProcessor& p, double seconds, juce::MidiBuffer m)
{
    render (p, seconds, m);
    tta::StageSnapshot snap;
    CHECK (p.engine.readSnapshot (snap));
    std::vector<int> keys;
    for (const auto& a : snap.angels)
        if (a.voiced)
            keys.push_back (a.key);
    std::sort (keys.begin(), keys.end());
    return keys;
}

void testHarmony (TuneTheAngelsProcessor& p)
{
    std::printf ("auto harmony\n");
    using V = std::vector<int>;
    setParam (p, "mode", 0.0f);
    setParam (p, "alloc", 0.0f);
    setParam (p, "harmony", 6.0f); // hymn, in C major
    pumpMessages (20);
    CHECK (sungKeys (p, 0.2, chord ({ 72 })) == (V { 48, 64, 67, 72 }));

    // the next note before the first is let go, as in legato playing
    CHECK (sungKeys (p, 0.2, chord ({ 71 })).size() == 4);
    CHECK (sungKeys (p, 0.2, chord ({ 72 }, false)) == (V { 55, 62, 67, 71 }));
    CHECK (sungKeys (p, 0.2, chord ({ 71 }, false)).empty());

    // switching harmony off while a note is held must not leave a part hanging
    CHECK (sungKeys (p, 0.2, chord ({ 72 })).size() == 4);
    setParam (p, "harmony", 0.0f);
    CHECK (sungKeys (p, 0.2, chord ({ 72 }, false)).empty());

    // playing a key that is already sounding as a harmony part, then letting it go
    setParam (p, "harmony", 1.0f); // octave below
    CHECK (sungKeys (p, 0.2, chord ({ 72 })) == (V { 60, 72 }));
    CHECK (sungKeys (p, 0.2, chord ({ 60 })).size() >= 2);
    sungKeys (p, 0.2, chord ({ 60 }, false));
    CHECK (sungKeys (p, 0.2, chord ({ 72 }, false)).empty());

    // a long random performance ends in silence
    for (int alloc : { 0, 1, 2, 3, 4, 5, 6, 7, 8 })
    {
        setParam (p, "alloc", (float) alloc);
        juce::Random rng (alloc + 1);
        std::array<bool, 128> down {};
        for (int i = 0; i < 300; ++i)
        {
            setParam (p, "harmony", (float) (i / 40 % 7));
            const int k = 48 + rng.nextInt (36);
            down[(size_t) k] = ! down[(size_t) k];
            render (p, 0.006, chord ({ k }, down[(size_t) k]));
        }
        juce::MidiBuffer off;
        for (int k = 0; k < 128; ++k)
            if (down[(size_t) k])
                off.addEvent (juce::MidiMessage::noteOff (1, k), 0);
        CHECK (sungKeys (p, 0.1, off).empty());
    }
    setParam (p, "alloc", 0.0f);
    setParam (p, "harmony", 0.0f);
    render (p, 0.1);
}

void testTuning (TuneTheAngelsProcessor& p)
{
    std::printf ("tuning\n");
    tta::StageSnapshot snap;
    auto pitch = [&] {
        CHECK (p.engine.readSnapshot (snap));
        for (const auto& a : snap.angels)
            if (a.voiced)
                return (double) a.pitch;
        return -1.0;
    };
    setParam (p, "glide", 0.0f);
    render (p, 0.3, chord ({ 64 }));
    CHECK (std::abs (pitch() - 64.0) < 0.01);

    // quarter-comma meantone while the note sounds: E is 386.3 cents above C, and A keeps its 440 Hz
    onMessageThread ([&] {
        CHECK (p.engine.tuning.setScale ("! m.scl\nmeantone\n12\n76.0\n193.2\n310.3\n386.3\n503.4\n579.5\n696.6\n772.6\n889.7\n1006.8\n1082.9\n2/1\n", "Meantone").isEmpty());
    });
    render (p, 0.3);
    CHECK (std::abs (pitch() - (69.0 - 8.897 + 3.863)) < 0.01);
    render (p, 0.3, chord ({ 64 }, false));

    juce::MemoryBlock state;
    onMessageThread ([&] {
        p.getStateInformation (state);
        TuneTheAngelsProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        CHECK (q.engine.tuning.toText() == p.engine.tuning.toText() && q.engine.tuning.getName() != "Standard");
        p.setCurrentProgram (1); // a preset leaves the tuning alone
        CHECK (p.engine.tuning.getName() != "Standard");
        p.engine.tuning.setStandard();
    });
    pumpMessages (50);
}

struct Transport : juce::AudioPlayHead
{
    double ppq = 0;
    bool playing = true, countsBars = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setIsPlaying (playing);
        i.setBpm (120.0);
        i.setTimeSignature (TimeSignature { 4, 4 });
        i.setPpqPosition (ppq);
        if (countsBars)
        {
            i.setPpqPositionOfLastBarStart (std::floor (ppq / 4) * 4);
            i.setBarCount ((juce::int64) std::floor (ppq / 4));
        }
        return i;
    }
};

void testSong (TuneTheAngelsProcessor& p)
{
    std::printf ("languages, and words in time with the song\n");
    setParam (p, "mode", 1.0f);
    setParam (p, "alloc", 0.0f);
    setParam (p, "lyricAdvance", 0.0f);
    onMessageThread ([&] {
        p.setText ("lang", 5); // Latin
        p.setText ("lyrics", "[1] Gloria in excelsis\n[3] Ky-ri-e\n[5.3] Sanctus");
    });
    pumpMessages (300);
    onMessageThread ([&] {
        const auto& s = p.engine.syllables();
        CHECK (s.size() == 12);
        if (s.size() == 12)
        {
            CHECK (s[0].text == "Glo" && s[0].ipa == juce::String::fromUTF8 ("glɔ") && s[0].start == 4);
            CHECK (s[7].text == "Ky" && s[7].line == 1 && s[10].text == "Sanc" && s[10].line == 2);
        }
    });

    Transport t;
    p.setPlayHead (&t);
    auto play = [&] (double fromBar, double toBar) { // counted from 0
        juce::AudioBuffer<float> b (2, kBlock);
        juce::MidiBuffer none;
        for (t.ppq = fromBar * 4; t.ppq < toBar * 4; t.ppq += kBlock / kRate * 2.0)
        {
            b.clear();
            p.processBlock (b, none);
        }
    };
    tta::StageSnapshot snap;
    auto next = [&] { // the syllable a note played now would sing
        juce::AudioBuffer<float> b (2, kBlock);
        auto on = chord ({ 60 }), off = chord ({ 60 }, false);
        p.processBlock (b, on);
        t.ppq += kBlock / kRate * 2.0;
        for (int i = 0; i < 12; ++i, t.ppq += kBlock / kRate * 2.0)
        {
            juce::MidiBuffer none;
            b.clear();
            p.processBlock (b, i == 11 ? off : none);
        }
        CHECK (p.engine.readSnapshot (snap));
        return snap.cursor;
    };
    for (const bool counts : { false, true })
    {
        t.countsBars = counts;
        play (0.0, 1.0);
        CHECK (next() == 0);
        CHECK (next() == 1);
        play (t.ppq / 4, 2.1);
        CHECK (next() == 7); // bar 3
        CHECK (next() == 8);
        play (t.ppq / 4, 4.4);
        CHECK (next() == 9); // bar 5, but not yet beat 3
        play (t.ppq / 4, 4.6);
        CHECK (next() == 10);
        play (2.5, 2.6); // the user goes back
        CHECK (next() == 7);
        play (0.0, 0.1);
        CHECK (next() == 0);
    }
    t.playing = false;
    CHECK (next() == 1); // stopped: the words go on as before

    // spoken lines follow too
    setParam (p, "mode", 2.0f);
    onMessageThread ([&] { p.setText ("speech", "one\n\n[2] two\nthree"); });
    pumpMessages (300);
    CHECK (render (p, 0.3, chord ({ 60 })).finite);
    render (p, 0.1, chord ({ 60 }, false));
    p.setPlayHead (nullptr);
    setParam (p, "mode", 1.0f);
}
} // namespace

// The space changes over and over while the audio runs: its impulse responses come from another thread
static void testSpaceChanges()
{
    std::printf ("the space changes while it plays\n");
    tta::CathedralReverb reverb;
    juce::AudioBuffer<float> b (2, 64);
    bool finite = true;
    int heard = 0;
    for (int round = 0; round < 4; ++round)
    {
        reverb.prepare (8000.0, 64); // a low rate: short impulse responses, so many of them
        const auto until = juce::Time::getMillisecondCounter() + 250;
        while (juce::Time::getMillisecondCounter() < until)
        {
            if (reverb.currentLevel() == (round + heard) % 2)
                ++heard;
            reverb.setTargets ((round + heard) % 2, 1.0f, 1.0f, 0.0f);
            b.clear();
            b.setSample (0, 0, 0.5f);
            reverb.process (b.getWritePointer (0), b.getWritePointer (1), 64);
            finite &= std::isfinite (b.getMagnitude (0, 64));
        }
    }
    std::printf ("   %d changes\n", heard);
    CHECK (finite);
    CHECK (heard > 24);
}

static void runTests (const juce::String& part)
{
    if (part.isEmpty() || part == "spaces")
        testSpaceChanges();
    if (part == "spaces")
    {
        std::printf ("\n%d checks, %d failed\n", checks, failures);
        return;
    }
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    {
        std::unique_ptr<TuneTheAngelsProcessor> proc;
        onMessageThread ([&] { proc = std::make_unique<TuneTheAngelsProcessor>(); });
        auto& p = *proc;
        p.setPlayConfigDetails (0, 2, kRate, kBlock);
        p.prepareToPlay (kRate, kBlock);
        pumpMessages (300); // voices, lyrics, dictionary

        if (part != "basics")
        {
            testHarmony (p);
            testTuning (p);
            testSong (p);
        }
        if (part == "features")
        {
            onMessageThread ([&] { proc.reset(); });
            std::printf ("\n%d checks, %d failed\n", checks, failures);
            return;
        }
        for (int second = 0; second < 25 && render (p, 1.0).peak > 1e-4f; ++second) {} // let the cathedral die away

        std::printf ("silence before notes\n");
        auto s = render (p, 0.5);
        CHECK (s.finite);
        CHECK (s.peak < 1e-3f);

        const char* modes[] = { "Vowel", "Sing", "Speak" };
        for (int mode = 0; mode < 3; ++mode)
        {
            std::printf ("mode %s\n", modes[mode]);
            setParam (p, "mode", (float) mode);
            pumpMessages (200);
            s = render (p, 1.5, chord ({ 48, 55, 64, 72 }));
            std::printf ("   peak %.3f rms %.4f\n", s.peak, s.rms);
            CHECK (s.finite);
            CHECK (s.peak > 0.01f);
            CHECK (s.peak <= 1.0f);
            render (p, 0.1, chord ({ 48, 55, 64, 72 }, false));
            s = render (p, 6.0);
            CHECK (s.finite);
        }

        std::printf ("every allocation mode\n");
        setParam (p, "mode", 1.0f);
        for (int a = 0; a < 9; ++a)
        {
            setParam (p, "alloc", (float) a);
            pumpMessages (20);
            juce::MidiBuffer m = chord ({ 50, 57, 62, 66, 69 }); // five keys on four angels
            m.addEvent (juce::MidiMessage::pitchWheel (1, 12000), 10);
            m.addEvent (juce::MidiMessage::controllerEvent (1, 1, 100), 11);
            m.addEvent (juce::MidiMessage::channelPressureChange (1, 90), 12);
            s = render (p, 0.6, m);
            CHECK (s.finite);
            CHECK (s.peak <= 1.0f);
            juce::MidiBuffer off;
            off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            off.addEvent (juce::MidiMessage::pitchWheel (1, 8192), 1);
            render (p, 0.2, off);
        }

        std::printf ("keyswitches, sustain, panic\n");
        {
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::noteOn (1, 24, (juce::uint8) 100), 0); // restart
            m.addEvent (juce::MidiMessage::noteOn (1, 26, (juce::uint8) 100), 1); // next line
            m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 2);
            m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 3);
            m.addEvent (juce::MidiMessage::noteOff (1, 60), 200);
            s = render (p, 1.0, m);
            CHECK (s.finite);
            CHECK (s.peak > 0.005f); // held by the pedal
            juce::MidiBuffer up;
            up.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0);
            up.addEvent (juce::MidiMessage::allSoundOff (1), 1);
            render (p, 0.2, up);
        }

        std::printf ("mpe: per-note bend on member channels, master bend on top\n");
        {
            setParam (p, "mode", 0.0f);  // Vowel
            setParam (p, "alloc", 2.0f); // round robin
            setParam (p, "mpe", 2.0f);   // On
            setParam (p, "mpeBendRange", 12.0f);
            setParam (p, "bendRange", 2.0f);
            pumpMessages (20);
            tta::StageSnapshot snap;
            auto pitchOfKey = [&] (int key) {
                for (const auto& a : snap.angels)
                    if (a.voiced && a.key == key)
                        return (double) a.pitch;
                return -1.0;
            };

            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::pitchWheel (2, 8192), 0);
            m.addEvent (juce::MidiMessage::pitchWheel (3, 8192), 0);
            m.addEvent (juce::MidiMessage::noteOn (2, 60, (juce::uint8) 100), 1);
            m.addEvent (juce::MidiMessage::noteOn (3, 64, (juce::uint8) 100), 2);
            m.addEvent (juce::MidiMessage::pitchWheel (2, 8192 + 4096), 10); // +6 semitones on note 60 only
            m.addEvent (juce::MidiMessage::controllerEvent (3, 74, 127), 11);
            m.addEvent (juce::MidiMessage::channelPressureChange (3, 100), 12);
            s = render (p, 0.5, m);
            CHECK (s.finite);
            CHECK (s.peak > 0.005f);
            CHECK (p.engine.readSnapshot (snap));
            CHECK (snap.mpe);
            CHECK (std::abs (pitchOfKey (60) - 66.0) < 0.05);
            CHECK (std::abs (pitchOfKey (64) - 64.0) < 0.05);

            juce::MidiBuffer master;
            master.addEvent (juce::MidiMessage::pitchWheel (1, 0), 0); // master: -2 semitones for everyone
            render (p, 0.2, master);
            CHECK (p.engine.readSnapshot (snap));
            CHECK (std::abs (pitchOfKey (60) - 64.0) < 0.05);
            CHECK (std::abs (pitchOfKey (64) - 62.0) < 0.05);

            // note 60 ends and the controller reuses its channel: the released angel must not follow
            juce::MidiBuffer reuse;
            reuse.addEvent (juce::MidiMessage::noteOff (2, 60), 0);
            reuse.addEvent (juce::MidiMessage::pitchWheel (2, 16383), 1);
            reuse.addEvent (juce::MidiMessage::noteOn (2, 67, (juce::uint8) 100), 2);
            render (p, 0.2, reuse);
            CHECK (p.engine.readSnapshot (snap));
            CHECK (std::abs (pitchOfKey (67) - (67.0 + 12.0 - 2.0)) < 0.05);
            CHECK (std::abs (pitchOfKey (64) - 62.0) < 0.05);

            // RPN 0 from the controller overrides the note range
            juce::MidiBuffer rpn;
            rpn.addEvent (juce::MidiMessage::controllerEvent (2, 101, 0), 0);
            rpn.addEvent (juce::MidiMessage::controllerEvent (2, 100, 0), 1);
            rpn.addEvent (juce::MidiMessage::controllerEvent (2, 6, 24), 2);
            render (p, 0.2, rpn);
            CHECK (p.engine.readSnapshot (snap));
            CHECK (std::abs (pitchOfKey (67) - (67.0 + 24.0 - 2.0)) < 0.05);

            juce::MidiBuffer off;
            for (int c = 1; c <= 16; ++c)
            {
                off.addEvent (juce::MidiMessage::allNotesOff (c), 0);
                off.addEvent (juce::MidiMessage::controllerEvent (c, 121, 0), 0);
            }
            render (p, 0.2, off);
            setParam (p, "mpe", 1.0f);
            setParam (p, "mode", 1.0f);
            setParam (p, "alloc", 0.0f);
        }

        std::printf ("fun mode with every harmony effect\n");
        setParam (p, "experience", 0.0f);
        setParam (p, "backing", 1.0f);
        s = render (p, 3.0, chord ({ 48, 60, 64, 67 }));
        CHECK (s.finite);
        CHECK (s.peak <= 1.0f);
        render (p, 0.1, chord ({ 48, 60, 64, 67 }, false));
        setParam (p, "experience", 1.0f);
        setParam (p, "backing", 0.0f);

        std::printf ("a project from before auto harmony\n");
        onMessageThread ([&] {
            TuneTheAngelsProcessor q;
            juce::MemoryBlock old;
            q.getStateInformation (old);
            auto xml = juce::AudioProcessor::getXmlFromBinary (old.getData(), (int) old.getSize());
            CHECK (xml != nullptr);
            if (xml != nullptr)
            {
                for (const char* gone : { "harmony", "harmonyKey", "harmonyScale" })
                    xml->removeChildElement (xml->getChildByAttribute ("id", gone), true);
                xml->removeAttribute ("tuning");
                juce::AudioProcessor::copyXmlToBinary (*xml, old);
                setParam (q, "harmony", 4.0f);
                q.setStateInformation (old.getData(), (int) old.getSize());
                CHECK ((int) q.apvts.getRawParameterValue ("harmony")->load() == 0);
                CHECK (q.engine.tuning.getName() == "Standard");
            }
        });

        std::printf ("state round trip\n");
        setParam (p, "reverbLevel", 9.0f);
        onMessageThread ([&] { p.setText ("lyrics", "Hal-le-lu-jah"); });
        juce::MemoryBlock state;
        p.getStateInformation (state);
        CHECK (state.getSize() > 100);
        onMessageThread ([&] {
            TuneTheAngelsProcessor q;
            q.setStateInformation (state.getData(), (int) state.getSize());
            CHECK ((int) q.apvts.getRawParameterValue ("reverbLevel")->load() == 9);
            CHECK (q.getLyrics() == "Hal-le-lu-jah");
        });

        std::printf ("reverb asleep\n");
        {
            // in silence the cathedral stops computing, and it wakes sounding exactly as it did
            const auto ring = [] (int silentSeconds, bool& slept) {
                tta::CathedralReverb r;
                r.setTargets (0, 1.0f, 0.0f, 0.0f); // no shimmer: its slow movement never repeats
                r.prepare (48000.0, 480);
                std::vector<float> l (480), rr (480), out;
                const auto run = [&] (int blocks, bool click) {
                    for (int b = 0; b < blocks; ++b)
                    {
                        std::fill (l.begin(), l.end(), 0.0f);
                        std::fill (rr.begin(), rr.end(), 0.0f);
                        if (click && b == 0)
                            l[7] = rr[7] = 0.5f;
                        r.process (l.data(), rr.data(), 480);
                        if (click)
                            out.insert (out.end(), l.begin(), l.end());
                    }
                };
                for (int i = 0; i < 30; ++i) // the convolution loads its space on a thread of its own
                {
                    run (1, false);
                    juce::Thread::sleep (10);
                }
                run (100, true);
                out.clear();
                run (100 * silentSeconds, false);
                slept = r.isAsleep();
                run (100, true);
                return out;
            };
            bool a1 = false, a2 = false;
            const auto once = ring (2, a1), later = ring (5, a2);
            CHECK (a1 && a2);
            float loudest = 0, apart = 0;
            for (size_t i = 0; i < once.size(); ++i)
            {
                loudest = std::max (loudest, std::abs (once[i]));
                apart = std::max (apart, std::abs (once[i] - later[i]));
            }
            float tail = 0;
            for (size_t i = 4800; i < 24000; ++i)
                tail = std::max (tail, std::abs (later[i]));
            CHECK (loudest > 0.1f);
            CHECK (tail > 1.0e-4f);
            CHECK (apart < 1.0e-4f);
        }
        std::printf ("typed values\n");
        {
            const auto typed = [&] (const char* id, const char* text) {
                auto* prm = p.apvts.getParameter (id);
                return prm->getText (prm->getValueForText (text), 32);
            };
            CHECK (typed ("a1_low", "F#2") == "F#2");
            CHECK (typed ("a1_low", "bb3") == "A#3");
            CHECK (typed ("a1_low", "60") == "C4");
            CHECK (typed ("a1_pan", "L30") == "L30");
            CHECK (typed ("a1_pan", "-30") == "L30");
            CHECK (typed ("a1_pan", "r 100") == "R100");
            CHECK (typed ("reverbLevel", "Gothic Cathedral") == "Gothic Cathedral");
            CHECK (typed ("fineTune", "-0.02") == "0.0");
        }
        std::printf ("undo\n");
        onMessageThread ([&] { p.undo.beginNewTransaction(); });
        setParam (p, "glide", 500.0f);
        onMessageThread ([&] { p.undoLastChange(); }); // straight away, as a quick Ctrl+Z would
        pumpMessages (100);
        CHECK (std::abs (p.apvts.getRawParameterValue ("glide")->load() - 500.0f) > 1.0f);

        std::printf ("factory presets: %d\n", p.getNumPrograms());
        CHECK (p.getNumPrograms() >= 20);
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            onMessageThread ([&] { p.setCurrentProgram (i); });
            pumpMessages (30);
            s = render (p, 0.4, chord ({ 52, 59, 64, 71 }));
            if (! s.finite || s.peak > 1.0f)
                std::printf ("   preset %d (%s) bad output\n", i, p.getProgramName (i).toRawUTF8());
            CHECK (s.finite);
            CHECK (s.peak <= 1.0f);
            render (p, 0.1, chord ({ 52, 59, 64, 71 }, false));
        }
        onMessageThread ([&] { p.undo.undo(); }); // a preset load is undoable
        CHECK (p.undo.canRedo());

        std::printf ("preset browser\n");
        onMessageThread ([&] {
            using PM = tta::PresetManager;
            auto& pm = p.presets;
            const auto keep = pm.group();
            pm.setGroup ("Pad");
            const auto pads = pm.listed ("Pad");
            CHECK (pads.size() > 2);
            pm.load (pads.back());
            pm.loadNext(); // from the last to the first of the category
            CHECK (pm.currentIndex() == pads.front());
            pm.loadPrevious();
            CHECK (pm.currentIndex() == pads.back());
            for (int i = 0; i < 20; ++i)
            {
                const int before = pm.currentIndex();
                CHECK (pm.loadRandom() && pm.currentIndex() != before && pm.presets()[(size_t) pm.currentIndex()].category == "Pad");
            }
            CHECK (pm.listed (PM::lastUsed).front() == pm.currentIndex());
            const auto fav = pm.presets()[(size_t) pads.front()];
            const bool was = pm.isFavourite (fav);
            if (! was)
                pm.toggleFavourite (fav);
            const auto favourites = pm.listed (PM::favouriteOnes);
            CHECK (std::find (favourites.begin(), favourites.end(), pads.front()) != favourites.end());
            if (! was)
                pm.toggleFavourite (fav);

            const juce::String name = "Smoke test " + juce::Uuid().toString().substring (0, 8);
            CHECK (pm.save (name, "User", {}, {}));
            const int mine = pm.currentIndex();
            CHECK (mine >= 0 && pm.isIn (pm.presets()[(size_t) mine], PM::ownOnes) && ! pm.isIn (fav, PM::ownOnes));
            CHECK (! pm.rename (pads.front(), "Nope"));
            CHECK (pm.rename (mine, name + " b") && pm.currentName() == name + " b");
            pm.presets()[(size_t) pm.currentIndex()].file.deleteFile();
            pm.rescan();
            pm.setGroup (keep);
        });

        std::printf ("editor open/close\n");
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed;
            onMessageThread ([&] {
                ed.reset (p.createEditor());
                ed->setSize (1280, 820);
                ed->addToDesktop (0);
                ed->setVisible (true);
            });
            CHECK (ed != nullptr);
            pumpMessages (500);
            render (p, 0.5, chord ({ 60, 64, 67 }));
            // visit every page; with TTA_SNAPSHOT_DIR set, save a picture of each
            const auto snapDir = juce::SystemStats::getEnvironmentVariable ("TTA_SNAPSHOT_DIR", {});
            juce::TabbedComponent* tabs = nullptr;
            onMessageThread ([&] {
                std::function<void (juce::Component&)> look = [&] (juce::Component& parent) {
                    for (auto* c : parent.getChildren())
                    {
                        if (auto* t = dynamic_cast<juce::TabbedComponent*> (c))
                            tabs = t;
                        if (tabs == nullptr)
                            look (*c);
                    }
                };
                look (*ed);
            });
            CHECK (tabs != nullptr);
            for (int i = 0; tabs != nullptr && i < tabs->getNumTabs(); ++i)
            {
                onMessageThread ([&] { tabs->setCurrentTabIndex (i); });
                render (p, 0.6, chord ({ 48, 55, 64, 72 }));
                pumpMessages (300);
                onMessageThread ([&] {
                    if (snapDir.isNotEmpty())
                    {
                        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
                        juce::File f (juce::File (snapDir).getChildFile ("page" + juce::String (i) + ".png"));
                        f.deleteFile();
                        juce::FileOutputStream os (f);
                        juce::PNGImageFormat().writeImageToStream (img, os);
                    }
                });
                render (p, 0.1, chord ({ 48, 55, 64, 72 }, false));
            }
            pumpMessages (500);
            onMessageThread ([&] { ed.reset(); });
        }
        render (p, 0.1, chord ({ 60, 64, 67 }, false));

        std::printf ("sample rate and block size changes\n");
        p.releaseResources();
        p.setPlayConfigDetails (0, 2, 96000.0, 64);
        p.prepareToPlay (96000.0, 64);
        {
            juce::AudioBuffer<float> b (2, 64);
            juce::MidiBuffer m = chord ({ 60 });
            float peak = 0;
            bool finite = true;
            for (int i = 0; i < 2000; ++i)
            {
                b.clear();
                p.processBlock (b, m);
                m.clear();
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < 64; ++k)
                    {
                        finite &= std::isfinite (b.getSample (c, k));
                        peak = std::max (peak, std::abs (b.getSample (c, k)));
                    }
            }
            CHECK (finite);
            CHECK (peak > 0.005f);
        }

        std::printf ("velocity and the mod wheel\n");
        {
            p.releaseResources();
            p.setRateAndBufferSizeDetails (kRate, kBlock);
            p.prepareToPlay (kRate, kBlock);
            onMessageThread ([&] { p.presets.initialise(); });
            for (auto* id : { "reverbMix", "shimmer", "ensemble", "alloc" })
                setParam (p, id, 0.0f);
            for (int mode = 0; mode < 3; ++mode)
            {
                setParam (p, "mode", (float) mode);
                render (p, 0.5);
                const auto soft = holdNote (p, 20, 0), normal = holdNote (p, 96, 0), hard = holdNote (p, 127, 0), wheel = holdNote (p, 96, 127);
                std::printf ("   mode %d: velocity 20 %.1f dB, 96 %.1f dB, 127 %.1f dB; vibrato %.0f c, with the wheel %.0f c\n", mode, soft.level, normal.level, hard.level, normal.vibrato, wheel.vibrato);
                if (mode == 2)
                    continue; // each note says another line: they can't be compared
                CHECK (normal.level > soft.level + 8);
                CHECK (hard.level > normal.level + 0.8);
                CHECK (wheel.vibrato > normal.vibrato + 25);
            }
            setParam (p, "velSens", 0.0f);
            setParam (p, "mode", 0.0f);
            render (p, 0.5);
            const auto soft = holdNote (p, 20, 0), hard = holdNote (p, 127, 0);
            std::printf ("   without sensitivity: %.1f and %.1f dB\n", soft.level, hard.level);
            CHECK (std::abs (soft.level - hard.level) < 1.0);
            onMessageThread ([&] { p.presets.initialise(); });
        }

        std::printf ("direct outputs enabled: the main mix still carries the choir\n");
        {
            p.releaseResources();
            CHECK (p.enableAllBuses());
            p.setRateAndBufferSizeDetails (kRate, kBlock);
            p.prepareToPlay (kRate, kBlock);
            pumpMessages (200);
            const int channels = p.getTotalNumOutputChannels();
            CHECK (channels == 10);
            setParam (p, "mode", 0.0f);
            setParam (p, "alloc", 0.0f);
            setParam (p, "reverbMix", 0.0f); // dry, so only the voices can reach the main mix
            pumpMessages (100);
            juce::AudioBuffer<float> b (channels, kBlock);
            juce::MidiBuffer m = chord ({ 48, 55, 64, 72 });
            std::array<float, 10> peak {};
            for (int i = 0; i < 300; ++i)
            {
                b.clear();
                p.processBlock (b, m);
                m.clear();
                for (int c = 0; c < channels && c < 10; ++c)
                    peak[(size_t) c] = std::max (peak[(size_t) c], b.getMagnitude (c, 0, kBlock));
            }
            std::printf ("   main %.3f %.3f | direct %.3f %.3f %.3f %.3f\n", peak[0], peak[1], peak[2], peak[4], peak[6], peak[8]);
            CHECK (peak[0] > 0.01f);
            CHECK (peak[1] > 0.01f);
            for (int a = 0; a < 4; ++a)
                CHECK (std::max (peak[(size_t) (2 + 2 * a)], peak[(size_t) (3 + 2 * a)]) > 0.01f);
        }

        std::printf ("shutdown\n");
        p.releaseResources();
        const auto td = juce::Time::getMillisecondCounterHiRes();
        onMessageThread ([&] { proc.reset(); });
        const auto dt = juce::Time::getMillisecondCounterHiRes() - td;
        std::printf ("   destroyed in %.0f ms\n", dt);
        CHECK (dt < 3000);
    }
    std::printf ("\n%d checks, %d failed (%.1f s)\n", checks, failures, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);
}
