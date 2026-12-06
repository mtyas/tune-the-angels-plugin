// Headless smoke test of the complete plugin processor: plays MIDI through every mode and allocation,
// checks the audio is finite, audible and bounded, round-trips the state, loads every factory preset,
// exercises undo, opens/closes the editor and checks shutdown does not hang.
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

static void runTests();

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::thread t ([] {
        runTests();
        juce::MessageManager::getInstance()->stopDispatchLoop();
    });
    juce::MessageManager::getInstance()->runDispatchLoop();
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
