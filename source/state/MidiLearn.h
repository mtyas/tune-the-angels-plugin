// MIDI learn: right-click any control, "Learn", move a knob on your controller. Mappings are
// global to the plugin instance (kept across preset changes) and saved with the session.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../Common.h"

namespace tta
{
class MidiLearn
{
public:
    explicit MidiLearn (juce::AudioProcessor&);

    struct Mapping
    {
        int cc = -1;
        int channel = 0; // 0 = any
        juce::String paramId;
        float min = 0.0f, max = 1.0f; // normalised range the CC sweeps
    };

    // ---------------------------------------------------------- message thread
    void startLearning (const juce::String& paramId);
    void cancelLearning();
    juce::String learningParam() const;
    void clear (const juce::String& paramId);
    void clearAll();
    std::vector<Mapping> mappings() const;
    juce::String describe (const juce::String& paramId) const; // e.g. "CC 74 (ch 1)"
    void setRange (const juce::String& paramId, float min, float max);

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

    /** Finalises a learn that the audio thread caught. Call ~30 Hz. Returns true if something changed. */
    bool messageTick();

    // ---------------------------------------------------------- audio thread
    /** Consumes learned CCs from `midi` and applies them. Real-time safe. */
    void process (juce::MidiBuffer& midi) noexcept;

private:
    juce::AudioProcessor& processor;
    std::vector<juce::RangedAudioParameter*> params; // by index

    struct Slot
    {
        std::atomic<int> param { -1 };
        std::atomic<float> min { 0.0f }, max { 1.0f };
        std::atomic<int> channel { 0 };
    };
    std::array<Slot, 128> slots; // by CC number

    std::atomic<int> learning { -1 }; // param index being learned
    struct Caught { int first, second; }; // (cc, channel); trivially copyable, unlike std::pair
    SpscQueue<Caught, 16> caught;
    juce::MidiBuffer scratch;

    int indexOf (const juce::String& id) const;
    void assign (int cc, int channel, int param, float mn, float mx);
};
} // namespace tta
