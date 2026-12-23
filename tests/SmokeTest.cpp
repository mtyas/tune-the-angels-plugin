// Headless smoke test of the complete plugin processor: plays MIDI through every mode and allocation,
// checks the audio is finite, audible and bounded, round-trips the state, loads every factory preset,
// exercises undo, opens/closes the editor and checks shutdown does not hang.
#if defined (__APPLE__)
 #include <CoreFoundation/CoreFoundation.h>
#endif
#include <atomic>
#include <cstdio>
#include <thread>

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

static void runTests();

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::atomic<bool> finished { false };
    std::thread t ([&finished] {
        const auto dir = juce::SystemStats::getEnvironmentVariable ("TTA_RENDER_DIR", {});
        if (dir.isNotEmpty())
            runRenders (juce::File (dir));
        else
            runTests();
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

static void runTests()
{
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    {
        std::unique_ptr<TuneTheAngelsProcessor> proc;
        onMessageThread ([&] { proc = std::make_unique<TuneTheAngelsProcessor>(); });
        auto& p = *proc;
        p.setPlayConfigDetails (0, 2, kRate, kBlock);
        p.prepareToPlay (kRate, kBlock);
        pumpMessages (300); // voices, lyrics, dictionary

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

        std::printf ("undo\n");
        onMessageThread ([&] { p.undo.beginNewTransaction(); });
        setParam (p, "glide", 500.0f);
        pumpMessages (200); // the APVTS copies parameter values into its (undoable) tree on a timer
        onMessageThread ([&] {
            p.undo.beginNewTransaction();
            p.undo.undo();
        });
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
                for (auto* c : ed->getChildren())
                    if (auto* t = dynamic_cast<juce::TabbedComponent*> (c))
                        tabs = t;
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
