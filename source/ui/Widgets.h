// Parameter-bound controls. Every one has a right-click menu: MIDI learn, forget, reset, type a value.
#pragma once

#include "../PluginProcessor.h"
#include "LookAndFeel.h"

namespace tta
{
/** What every page shares: the processor and the latest picture of the choir. */
struct Ui
{
    explicit Ui (TuneTheAngelsProcessor& p) : proc (p) {}
    TuneTheAngelsProcessor& proc;
    StageSnapshot snap;
    int selected = 0;
    std::function<void (int)> selectAngel;
    juce::AudioProcessorValueTreeState& apvts() { return proc.apvts; }
    juce::RangedAudioParameter* param (const juce::String& id) { return proc.apvts.getParameter (id); }
};

namespace ParamMenu
{
    /** MIDI learn, forget and reset for one or more parameters. `typeIn`, if given, opens the type-in box. */
    void show (juce::Component& target, Ui&, const juce::StringArray& paramIds, std::function<void()> typeIn = {});
}

class Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Style { Rotary, Horizontal, Vertical };
    Knob (Ui&, const juce::String& paramId, const juce::String& label, Style = Rotary, juce::Colour accent = Colours::gold);
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void setAccent (juce::Colour);
    void setLabel (const juce::String& t) { label.setText (t, juce::dontSendNotification); }
    /** Faint, but still usable: it does nothing with the present settings. */
    void setInUse (bool);
    /** A dot on the ring where the playing has moved this value to (0..1), or nothing (-1). */
    void setLive (float normalised);
    /** The largest dial, in points. */
    void setLargest (int d) { largest = d; resized(); }
    juce::Slider& slider() { return s; }
    const juce::String paramId;

private:
    struct LearnSlider : juce::Slider
    {
        LearnSlider (Knob& k) : owner (k) {}
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        Knob& owner;
        std::unique_ptr<ScopedDragNotification> gesture;
        juce::Point<float> last;
        double position = 0;
    };
    Ui& ui;
    Style style;
    int largest = 96;
    float live = -1.0f;
    LearnSlider s { *this };
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Toggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    /** pill: a TextButton-style toggle (mute/solo/on); otherwise a switch with text. */
    Toggle (Ui&, const juce::String& paramId, const juce::String& text, bool pill = false, juce::Colour onColour = Colours::gold);
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    juce::Button& button() { return *btn; }
    const juce::String paramId;

private:
    struct LearnText : juce::TextButton
    {
        LearnText (Toggle& t) : owner (t) {}
        void mouseDown (const juce::MouseEvent&) override;
        Toggle& owner;
    };
    struct LearnSwitch : juce::ToggleButton
    {
        LearnSwitch (Toggle& t) : owner (t) {}
        void mouseDown (const juce::MouseEvent&) override;
        Toggle& owner;
    };
    Ui& ui;
    std::unique_ptr<juce::Button> btn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

class Choice : public juce::Component, public juce::SettableTooltipClient
{
public:
    Choice (Ui&, const juce::String& paramId, const juce::String& label);
    void setInUse (bool b) { setAlpha (b ? 1.0f : 0.45f); }
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    juce::ComboBox& combo() { return box; }
    const juce::String paramId;

private:
    struct LearnCombo : juce::ComboBox
    {
        LearnCombo (Choice& c) : owner (c) {}
        void mouseDown (const juce::MouseEvent&) override;
        Choice& owner;
    };
    Ui& ui;
    LearnCombo box { *this };
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

/** A thin labelled 0..1 bar (vocal health, levels). */
class Meter : public juce::Component
{
public:
    explicit Meter (juce::String label = {}) : text (std::move (label)) {}
    void set (float v, juce::Colour c);
    void paint (juce::Graphics&) override;

private:
    juce::String text;
    float value = 0;
    juce::Colour colour = Colours::gold;
};

/** X-ray of the vocal tract: the area function as a glowing tube, glottis left, lips right. */
class TractView : public juce::Component
{
public:
    void set (const TtaTelemetry&, juce::Colour);
    void paint (juce::Graphics&) override;

private:
    std::vector<float> areas;
    int nPh = 0;
    float velum = 0, level = 0;
    bool sleeping = true;
    juce::Colour colour = Colours::gold;
};

/** The on-screen keyboard: keys tinted by the angel singing them, keyswitch zone marked. */
class ChoirKeyboard : public juce::MidiKeyboardComponent
{
public:
    ChoirKeyboard (Ui&, juce::MidiKeyboardState&);
    void update();

private:
    Ui& ui;
    std::array<int, kAngels> keys { -1, -1, -1, -1 };
    int ksBase = -1;
    void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float>, bool down, bool over, juce::Colour line, juce::Colour text) override;
    void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float>, bool down, bool over, juce::Colour fill) override;
    juce::Colour tint (int note) const;
};

/** Lay out components in a grid of equal cells. */
void layoutRow (juce::Rectangle<int> area, std::initializer_list<juce::Component*> items, int gap = 8);

juce::String chordDisplayName (const HarmonyResult&);
juce::String hintText (int hint);
juce::String vowelText (int label);
} // namespace tta
