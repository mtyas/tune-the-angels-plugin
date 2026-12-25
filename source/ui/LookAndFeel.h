// Night slate and candle gold: quiet grounds, one accent, and a soft colour for each angel.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>

namespace tta
{
namespace Colours
{
    const juce::Colour bg { 0xff0d1118 };
    const juce::Colour well { 0xff0b0f16 };    // the ground of pictures and tracks
    const juce::Colour panel { 0xff151b26 };
    const juce::Colour panelHi { 0xff202836 };
    const juce::Colour line { 0xff303a4b };
    const juce::Colour gold { 0xffd6bb80 };
    const juce::Colour text { 0xffe2e6ee };
    const juce::Colour textDim { 0xff97a2b6 };
    const juce::Colour good { 0xff86b396 };
    const juce::Colour warn { 0xffd6a36c };
    const juce::Colour bad { 0xffc97b7b };
    juce::Colour angel (int index);
} // namespace Colours

class TtaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TtaLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::FontOptions (juce::jmin (14.0f, h * 0.55f)); }
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool over, bool down) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

/** A panel with its heading. */
void drawSection (juce::Graphics&, juce::Rectangle<int> area, const juce::String& title);
} // namespace tta
