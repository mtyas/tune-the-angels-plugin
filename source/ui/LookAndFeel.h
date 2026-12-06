// Midnight navy and candle gold, like the web app.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>

namespace tta
{
namespace Colours
{
    const juce::Colour bg { 0xff060b19 };
    const juce::Colour panel { 0xff0d1630 };
    const juce::Colour panelHi { 0xff15214a };
    const juce::Colour line { 0xff27345e };
    const juce::Colour gold { 0xfff6d27a };
    const juce::Colour goldDim { 0xffb8954a };
    const juce::Colour text { 0xffe6ecff };
    const juce::Colour textDim { 0xff8d9bc4 };
    const juce::Colour good { 0xff7ee2a8 };
    const juce::Colour warn { 0xfff6ad55 };
    const juce::Colour bad { 0xfffc8181 };
    juce::Colour angel (int index);
} // namespace Colours

class TtaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TtaLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::FontOptions (juce::jmin (15.0f, h * 0.55f)); }
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool over, bool down) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

/** Section heading drawn in small caps gold. */
void drawSection (juce::Graphics&, juce::Rectangle<int> area, const juce::String& title);
} // namespace tta
