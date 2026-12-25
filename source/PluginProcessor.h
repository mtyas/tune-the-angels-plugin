#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "Params.h"
#include "engine/ChoirEngine.h"
#include "state/MidiLearn.h"
#include "state/PresetManager.h"

class TuneTheAngelsProcessor final : public juce::AudioProcessor,
                                     private juce::ValueTree::Listener,
                                     private juce::AudioProcessorListener,
                                     private juce::Timer,
                                     private juce::AsyncUpdater
{
public:
    TuneTheAngelsProcessor();
    ~TuneTheAngelsProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return 14.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ------------------------------------------------------------------ for the editor
    juce::UndoManager undo;

    // Parameter changes reach the undo history on a timer, up to half a second late. Record them
    // first, so that undoing straight after a change takes back that change and not the one before.
    bool undoLastChange()
    {
        apvts.copyState();
        return undo.undo();
    }
    juce::AudioProcessorValueTreeState apvts;
    tta::ChoirEngine engine;
    tta::MidiLearn midiLearn;
    tta::PresetManager presets;
    juce::MidiKeyboardState keyboardState;

    juce::ValueTree textState();
    void setText (const juce::String& property, const juce::var& value);
    juce::String getLyrics() { return textState().getProperty ("lyrics").toString(); }
    juce::String getSpeech() { return textState().getProperty ("speech").toString(); }
    int getLanguage() { return (int) textState().getProperty ("lang", 0); }

    /** UI-only settings saved with the session (current page, stage view...). */
    juce::ValueTree uiState;

private:
    static BusesProperties makeBuses();
    std::atomic<int> pendingProgram { -1 };
    int currentProgram = 0;
    juce::AudioBuffer<float> monoScratch;
    tta::StageSnapshot growthSnap;
    uint32_t lastCelebrations = ~0u;
    void updateGrowth (const tta::StageSnapshot&);

    void pushTexts();
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override { pushTexts(); }
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override;
    void timerCallback() override;
    void handleAsyncUpdate() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TuneTheAngelsProcessor)
};
