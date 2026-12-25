#include "LookAndFeel.h"

namespace tta
{
juce::Colour Colours::angel (int i)
{
    static const juce::Colour c[] = { juce::Colour (0xff86a8cb), juce::Colour (0xff8db497), juce::Colour (0xffc497ad), juce::Colour (0xffcda375) };
    return c[juce::jlimit (0, 3, i)];
}

TtaLookAndFeel::TtaLookAndFeel()
{
    using namespace juce;
    setColour (ResizableWindow::backgroundColourId, Colours::bg);
    setColour (Slider::textBoxTextColourId, Colours::text);
    setColour (Slider::textBoxOutlineColourId, Colours::line.withAlpha (0.0f));
    setColour (Slider::textBoxBackgroundColourId, Colours::panel.withAlpha (0.0f));
    setColour (Slider::thumbColourId, Colours::gold);
    setColour (Slider::trackColourId, Colours::gold);
    setColour (Slider::rotarySliderFillColourId, Colours::gold);
    setColour (Slider::rotarySliderOutlineColourId, Colours::line);
    setColour (Label::textColourId, Colours::text);
    setColour (TextButton::buttonColourId, Colours::panelHi);
    setColour (TextButton::buttonOnColourId, Colours::gold);
    setColour (TextButton::textColourOffId, Colours::text);
    setColour (TextButton::textColourOnId, Colours::bg);
    setColour (ComboBox::backgroundColourId, Colours::panelHi);
    setColour (ComboBox::textColourId, Colours::text);
    setColour (ComboBox::outlineColourId, Colours::line);
    setColour (ComboBox::arrowColourId, Colours::gold);
    setColour (PopupMenu::backgroundColourId, Colours::panel);
    setColour (PopupMenu::textColourId, Colours::text);
    setColour (PopupMenu::highlightedBackgroundColourId, Colours::line.brighter (0.1f));
    setColour (PopupMenu::highlightedTextColourId, Colours::text);
    setColour (PopupMenu::headerTextColourId, Colours::textDim);
    setColour (TextEditor::backgroundColourId, Colours::panel);
    setColour (TextEditor::textColourId, Colours::text);
    setColour (TextEditor::highlightColourId, Colours::gold.withAlpha (0.35f));
    setColour (TextEditor::outlineColourId, Colours::line);
    setColour (TextEditor::focusedOutlineColourId, Colours::gold);
    setColour (CaretComponent::caretColourId, Colours::gold);
    setColour (ToggleButton::textColourId, Colours::text);
    setColour (ToggleButton::tickColourId, Colours::gold);
    setColour (ScrollBar::thumbColourId, Colours::line);
    setColour (ListBox::backgroundColourId, Colours::panel);
    setColour (TooltipWindow::backgroundColourId, Colours::panel);
    setColour (TooltipWindow::textColourId, Colours::text);
    setColour (TooltipWindow::outlineColourId, Colours::gold.withAlpha (0.5f));
    setColour (AlertWindow::backgroundColourId, Colours::panel);
    setColour (AlertWindow::textColourId, Colours::text);
    setColour (AlertWindow::outlineColourId, Colours::gold);
    setColour (MidiKeyboardComponent::keyDownOverlayColourId, Colours::line.withAlpha (0.45f));
    setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, Colours::line.withAlpha (0.2f));
    setColour (MidiKeyboardComponent::shadowColourId, Colours::bg.withAlpha (0.5f));
    setColour (MidiKeyboardComponent::keySeparatorLineColourId, Colours::line);
    setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xffd5d9e0));
    setColour (MidiKeyboardComponent::blackNoteColourId, Colour (0xff0b0e14));
    setColour (MidiKeyboardComponent::textLabelColourId, Colours::bg);
}

void TtaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    using namespace juce;
    auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const float thick = jmax (2.5f, r * 0.14f);

    Path track;
    track.addCentredArc (c.x, c.y, r - thick, r - thick, 0, start, end, true);
    g.setColour (Colours::line);
    g.strokePath (track, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? start + (float) ((0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) * (end - start) : start;
    Path val;
    val.addCentredArc (c.x, c.y, r - thick, r - thick, 0, jmin (from, angle), jmax (from, angle), true);
    g.setColour (accent.withAlpha (s.isEnabled() ? 1.0f : 0.35f));
    g.strokePath (val, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    const float inner = r - thick * 2.2f;
    g.setGradientFill (ColourGradient (Colours::panelHi.brighter (s.isMouseOverOrDragging (true) ? 0.28f : 0.14f), c.x, c.y - inner, Colours::panelHi.darker (0.25f), c.x, c.y + inner, false));
    g.fillEllipse (c.x - inner, c.y - inner, inner * 2, inner * 2);
    g.setColour (Colours::text);
    const Point<float> tip (c.x + std::sin (angle) * inner * 0.82f, c.y - std::cos (angle) * inner * 0.82f);
    g.drawLine ({ c.x + std::sin (angle) * inner * 0.3f, c.y - std::cos (angle) * inner * 0.3f, tip.x, tip.y }, 2.2f);
}

void TtaLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style,
                                       juce::Slider& s)
{
    using namespace juce;
    const auto accent = s.findColour (Slider::trackColourId);
    if (style == Slider::LinearHorizontal)
    {
        const float cy = y + h * 0.5f;
        g.setColour (Colours::line);
        g.fillRoundedRectangle ((float) x, cy - 2.5f, (float) w, 5.0f, 2.5f);
        g.setColour (accent);
        g.fillRoundedRectangle ((float) x, cy - 2.5f, pos - x, 5.0f, 2.5f);
        g.setColour (s.isMouseOverOrDragging (true) ? Colours::text : Colours::text.darker (0.15f));
        g.fillEllipse (pos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
        return;
    }
    if (style == Slider::LinearVertical)
    {
        const float cx = x + w * 0.5f;
        g.setColour (Colours::line);
        g.fillRoundedRectangle (cx - 2.5f, (float) y, 5.0f, (float) h, 2.5f);
        g.setColour (accent);
        g.fillRoundedRectangle (cx - 2.5f, pos, 5.0f, y + h - pos, 2.5f);
        g.setColour (Colours::text);
        g.fillEllipse (cx - 7.0f, pos - 7.0f, 14.0f, 14.0f);
        return;
    }
    LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
}

void TtaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::TextButton::buttonOnColourId);
    auto c = on ? Colours::panel.interpolatedWith (accent, 0.26f) : base;
    c = down ? c.darker (0.2f) : (over ? c.brighter (0.12f) : c);
    const float alpha = b.isEnabled() ? 1.0f : 0.4f;
    g.setColour (c.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour ((on ? accent.withAlpha (0.7f) : Colours::line).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void TtaLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour ((on ? b.findColour (juce::TextButton::buttonOnColourId).brighter (0.25f) : b.findColour (juce::TextButton::textColourOffId)).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 1), juce::Justification::centred, 1, 0.85f);
}

void TtaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    using namespace juce;
    auto r = b.getLocalBounds().toFloat();
    const float sw = 34.0f, sh = 18.0f;
    Rectangle<float> sw_ (r.getX() + 2, r.getCentreY() - sh / 2, sw, sh);
    const bool on = b.getToggleState();
    g.setColour (on ? Colours::gold : Colours::line);
    g.fillRoundedRectangle (sw_, sh / 2);
    g.setColour (on ? Colours::bg : (over ? Colours::text : Colours::textDim));
    const float kx = on ? sw_.getRight() - sh + 2 : sw_.getX() + 2;
    g.fillEllipse (kx, sw_.getY() + 2, sh - 4, sh - 4);
    g.setColour (b.isEnabled() ? Colours::text : Colours::textDim);
    g.setFont (FontOptions (14.0f));
    g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (sw + 10).toNearestInt(), Justification::centredLeft, 2);
}

void TtaLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    using namespace juce;
    Rectangle<float> r (0, 0, (float) w, (float) h);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r.reduced (0.5f), 6.0f);
    g.setColour (box.isMouseOver (true) ? Colours::line.brighter (0.3f) : Colours::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    Path arrow;
    const float ax = w - 16.0f, ay = h * 0.5f;
    arrow.addTriangle (ax - 5, ay - 2.5f, ax + 5, ay - 2.5f, ax, ay + 3.5f);
    g.setColour (Colours::gold);
    g.fillPath (arrow);
}

void TtaLookAndFeel::drawTabButton (juce::TabBarButton& b, juce::Graphics& g, bool over, bool)
{
    using namespace juce;
    auto r = b.getActiveArea().toFloat();
    const bool front = b.isFrontTab();
    if (front)
    {
        g.setColour (Colours::panel);
        g.fillRoundedRectangle (r.reduced (2, 2).withTrimmedBottom (-4), 7.0f);
        g.setColour (Colours::gold);
        g.fillRect (r.getX() + 14, r.getBottom() - 3, r.getWidth() - 28, 2.5f);
    }
    g.setColour (front ? Colours::gold : (over ? Colours::text : Colours::textDim));
    g.setFont (FontOptions (15.0f, front ? Font::bold : Font::plain));
    g.drawFittedText (b.getButtonText(), r.toNearestInt(), Justification::centred, 1);
}

void TtaLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::gold.withAlpha (0.4f));
    g.drawRect (0, 0, w, h);
}

void TtaLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    g.setColour (e.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, 6.0f);
}

void TtaLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    g.setColour (e.hasKeyboardFocus (true) ? Colours::gold : Colours::line);
    g.drawRoundedRectangle (0.5f, 0.5f, w - 1.0f, h - 1.0f, 6.0f, 1.0f);
}

juce::Label* TtaLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (13.0f));
    l->setColour (juce::Label::textColourId, Colours::text);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return l;
}

void drawSection (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (area.toFloat(), 8.0f);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText (title, area.reduced (12, 7).removeFromTop (18), juce::Justification::centredLeft);
}
} // namespace tta
