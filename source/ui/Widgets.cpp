#include "Widgets.h"

namespace tta
{
// ====================================================================== right-click menu

void ParamMenu::show (juce::Component& target, Ui& ui, const juce::String& paramId)
{
    auto* prm = ui.param (paramId);
    if (prm == nullptr)
        return;
    auto& learn = ui.proc.midiLearn;
    const auto mapped = learn.describe (paramId);
    const bool learningThis = learn.learningParam() == paramId;

    juce::PopupMenu m;
    m.addSectionHeader (prm->getName (64));
    m.addItem (1, learningThis ? "Cancel MIDI learn" : "MIDI learn (move a controller)");
    if (mapped.isNotEmpty())
        m.addItem (2, "Forget " + mapped);
    m.addSeparator();
    m.addItem (3, "Reset to default (" + prm->getText (prm->getDefaultValue(), 32) + ")");
    m.addItem (4, "Type a value...");

    juce::Component::SafePointer<juce::Component> safe (&target);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target), [&ui, paramId, safe, learningThis] (int r) {
        auto* p = ui.param (paramId);
        if (p == nullptr)
            return;
        switch (r)
        {
            case 1:
                if (learningThis)
                    ui.proc.midiLearn.cancelLearning();
                else
                    ui.proc.midiLearn.startLearning (paramId);
                break;
            case 2: ui.proc.midiLearn.clear (paramId); break;
            case 3:
                ui.proc.undo.beginNewTransaction ("Reset " + p->getName (32));
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->getDefaultValue());
                p->endChangeGesture();
                break;
            case 4:
            {
                auto* w = new juce::AlertWindow (p->getName (64), "Enter a value", juce::MessageBoxIconType::NoIcon);
                w->addTextEditor ("v", p->getCurrentValueAsText());
                w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                w->enterModalState (true, juce::ModalCallbackFunction::create ([w, &ui, paramId] (int res) {
                    if (res == 1)
                        if (auto* q = ui.param (paramId))
                        {
                            ui.proc.undo.beginNewTransaction();
                            q->beginChangeGesture();
                            q->setValueNotifyingHost (q->getValueForText (w->getTextEditorContents ("v")));
                            q->endChangeGesture();
                        }
                }),
                                    true);
                break;
            }
            default: break;
        }
        if (safe != nullptr)
            safe->repaint();
    });
}

static void drawLearnState (juce::Graphics& g, juce::Component& c, Ui& ui, const juce::String& id)
{
    if (ui.proc.midiLearn.learningParam() == id)
    {
        const float a = 0.5f + 0.5f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.008f);
        g.setColour (Colours::gold.withAlpha (0.35f + 0.5f * a));
        g.drawRoundedRectangle (c.getLocalBounds().toFloat().reduced (1.0f), 6.0f, 2.0f);
    }
}

// ====================================================================== Knob

Knob::Knob (Ui& u, const juce::String& id, const juce::String& text, Style st, juce::Colour accent) : paramId (id), ui (u), style (st)
{
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (13.0f));
    label.setColour (juce::Label::textColourId, Colours::textDim);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    s.setSliderStyle (style == Rotary ? juce::Slider::RotaryHorizontalVerticalDrag
                                      : (style == Horizontal ? juce::Slider::LinearHorizontal : juce::Slider::LinearVertical));
    s.setTextBoxStyle (style == Horizontal ? juce::Slider::TextBoxRight : juce::Slider::TextBoxBelow, false, style == Horizontal ? 74 : 80, 18);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    setAccent (accent);
    addAndMakeVisible (s);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (ui.apvts(), id, s);
    if (auto* p = ui.param (id))
    {
        s.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        auto unit = p->getLabel();
        if (id == pid::bendRange || id == pid::mpeBendRange || id == pid::transpose)
            unit = "st";
        if (unit.isNotEmpty())
        {
            s.textFromValueFunction = [p, unit] (double v) { return p->getText (p->convertTo0to1 ((float) v), 0) + (unit == "%" ? "" : " ") + (unit == "c" ? "ct" : unit); };
            s.updateText();
        }
        s.setTooltip (p->getName (64) + "  (double-click: default, right-click: MIDI learn)");
    }
}

void Knob::setAccent (juce::Colour c)
{
    s.setColour (juce::Slider::rotarySliderFillColourId, c);
    s.setColour (juce::Slider::trackColourId, c);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    if (style == Horizontal)
    {
        label.setJustificationType (juce::Justification::centredLeft);
        label.setBounds (r.removeFromLeft (juce::jmin (130, r.getWidth() / 3)));
        s.setBounds (r);
        return;
    }
    if (style == Rotary) // keep the name and the value next to the dial, however tall the space is
        r = r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), 16 + juce::jmin (170, r.getWidth()) + 18));
    label.setBounds (r.removeFromTop (16));
    s.setBounds (r);
}

void Knob::paintOverChildren (juce::Graphics& g) { drawLearnState (g, *this, ui, paramId); }

void Knob::LearnSlider::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        ParamMenu::show (owner, owner.ui, owner.paramId);
        return;
    }
    juce::Slider::mouseDown (e);
}

// ====================================================================== Toggle

Toggle::Toggle (Ui& u, const juce::String& id, const juce::String& text, bool pill, juce::Colour onColour) : paramId (id), ui (u)
{
    if (pill)
    {
        auto b = std::make_unique<LearnText> (*this);
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, onColour);
        btn = std::move (b);
    }
    else
        btn = std::make_unique<LearnSwitch> (*this);
    btn->setButtonText (text);
    addAndMakeVisible (*btn);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (ui.apvts(), id, *btn);
    if (auto* p = ui.param (id))
        btn->setTooltip (p->getName (64) + "  (right-click: MIDI learn)");
}

void Toggle::resized() { btn->setBounds (getLocalBounds()); }
void Toggle::paintOverChildren (juce::Graphics& g) { drawLearnState (g, *this, ui, paramId); }

void Toggle::LearnText::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        ParamMenu::show (owner, owner.ui, owner.paramId);
    else
        juce::TextButton::mouseDown (e);
}

void Toggle::LearnSwitch::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        ParamMenu::show (owner, owner.ui, owner.paramId);
    else
        juce::ToggleButton::mouseDown (e);
}

// ====================================================================== Choice

Choice::Choice (Ui& u, const juce::String& id, const juce::String& text) : paramId (id), ui (u)
{
    label.setText (text, juce::dontSendNotification);
    label.setFont (juce::FontOptions (13.0f));
    label.setColour (juce::Label::textColourId, Colours::textDim);
    addAndMakeVisible (label);
    addAndMakeVisible (box);
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (ui.param (id)))
        box.addItemList (p->choices, 1);
    else if (auto* pi = dynamic_cast<juce::AudioParameterInt*> (ui.param (id)))
        for (int v = pi->getRange().getStart(); v <= pi->getRange().getEnd(); ++v)
            box.addItem (static_cast<juce::RangedAudioParameter*> (pi)->getText (pi->convertTo0to1 ((float) v), 64), v - pi->getRange().getStart() + 1);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (ui.apvts(), id, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    if (label.getText().isNotEmpty())
        label.setBounds (r.removeFromTop (16));
    box.setBounds (r.removeFromTop (juce::jmin (28, r.getHeight())));
}

void Choice::paintOverChildren (juce::Graphics& g) { drawLearnState (g, *this, ui, paramId); }

void Choice::LearnCombo::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        ParamMenu::show (owner, owner.ui, owner.paramId);
    else
        juce::ComboBox::mouseDown (e);
}

// ====================================================================== Meter

void Meter::set (float v, juce::Colour c)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    if (std::abs (v - value) > 0.004f || c != colour)
    {
        value = v;
        colour = c;
        repaint();
    }
}

void Meter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    if (text.isNotEmpty())
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (text, r.removeFromLeft (juce::jmin (64.0f, r.getWidth() * 0.4f)), juce::Justification::centredLeft);
    }
    auto bar = r.withSizeKeepingCentre (r.getWidth(), juce::jmin (6.0f, r.getHeight()));
    g.setColour (Colours::line);
    g.fillRoundedRectangle (bar, 3.0f);
    g.setColour (colour);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * value), 3.0f);
}

// ====================================================================== TractView

void TractView::set (const TtaTelemetry& t, juce::Colour c)
{
    const int n = juce::jlimit (0, (int) TTA_TELE_AREAS, t.n_ph + t.n_or);
    areas.assign (t.areas, t.areas + n);
    nPh = t.n_ph;
    velum = (float) t.velum_port;
    level = (float) juce::jlimit (0.0, 1.0, t.out_rms * 12.0);
    sleeping = t.sleeping != 0;
    colour = c;
    repaint();
}

void TractView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (6.0f);
    g.setColour (Colours::bg.withAlpha (0.6f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    if (areas.size() < 4)
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("x-ray: sing a note", r, juce::Justification::centred);
        return;
    }
    const float cy = r.getCentreY();
    const float maxR = r.getHeight() * 0.48f;
    const float scale = maxR / std::sqrt (8.0f); // ~8 cm^2 fills the view
    const int n = (int) areas.size();
    juce::Path upper, tube;
    for (int i = 0; i < n; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1);
        const float rad = juce::jlimit (1.0f, maxR, std::sqrt (juce::jmax (0.0f, areas[(size_t) i])) * scale);
        if (i == 0)
            tube.startNewSubPath (x, cy - rad);
        else
            tube.lineTo (x, cy - rad);
    }
    for (int i = n - 1; i >= 0; --i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1);
        const float rad = juce::jlimit (1.0f, maxR, std::sqrt (juce::jmax (0.0f, areas[(size_t) i])) * scale);
        tube.lineTo (x, cy + rad);
    }
    tube.closeSubPath();
    const float glow = sleeping ? 0.25f : 0.45f + level * 0.55f;
    g.setGradientFill (juce::ColourGradient (colour.withAlpha (glow), r.getX(), cy, colour.brighter (0.4f).withAlpha (glow * 0.8f), r.getRight(), cy, false));
    g.fillPath (tube);
    g.setColour (colour.brighter (0.3f));
    g.strokePath (tube, juce::PathStrokeType (1.2f));
    // pharynx | mouth boundary, and the nasal port when open
    const float bx = r.getX() + r.getWidth() * (float) nPh / (float) juce::jmax (1, n - 1);
    g.setColour (Colours::textDim.withAlpha (0.5f));
    g.drawVerticalLine ((int) bx, r.getY(), r.getBottom());
    if (velum > 0.02f)
    {
        g.setColour (Colours::warn.withAlpha (juce::jmin (1.0f, velum * 4.0f)));
        g.fillEllipse (bx - 4, r.getY(), 8, 8);
    }
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText ("glottis", r.removeFromBottom (12), juce::Justification::bottomLeft);
    g.drawText ("lips", getLocalBounds().toFloat().reduced (6.0f).removeFromBottom (12), juce::Justification::bottomRight);
}

// ====================================================================== keyboard

ChoirKeyboard::ChoirKeyboard (Ui& u, juce::MidiKeyboardState& s) : juce::MidiKeyboardComponent (s, horizontalKeyboard), ui (u)
{
    setAvailableRange (21, 108);
    setOctaveForMiddleC (4); // C4 = middle C (MIDI 60), as in the manual
    setScrollButtonsVisible (false);
    setMidiChannel (1);
}

void ChoirKeyboard::update()
{
    std::array<int, kAngels> k {};
    for (int a = 0; a < kAngels; ++a)
        k[(size_t) a] = ui.snap.angels[(size_t) a].voiced ? ui.snap.angels[(size_t) a].key : -1;
    int ks = -1;
    if (auto* on = ui.apvts().getRawParameterValue (pid::keyswitch); on != nullptr && on->load() > 0.5f && ui.snap.mode != (int) Mode::Vowel)
        ks = (int) ui.apvts().getRawParameterValue (pid::ksBase)->load();
    if (k != keys || ks != ksBase)
    {
        keys = k;
        ksBase = ks;
        repaint();
    }
}

juce::Colour ChoirKeyboard::tint (int note) const
{
    for (int a = kAngels - 1; a >= 0; --a)
        if (keys[(size_t) a] == note)
            return Colours::angel (a);
    return juce::Colours::transparentBlack;
}

void ChoirKeyboard::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool down, bool over, juce::Colour line, juce::Colour text)
{
    juce::MidiKeyboardComponent::drawWhiteNote (note, g, area, down, over, line, text);
    if (const auto c = tint (note); ! c.isTransparent())
    {
        g.setColour (c.withAlpha (0.85f));
        g.fillRect (area.reduced (1.0f, 0.0f).withTrimmedTop (area.getHeight() * 0.35f));
    }
    if (ksBase >= 0 && note >= ksBase && note < ksBase + 12)
    {
        g.setColour (Colours::gold);
        g.fillRect (area.removeFromBottom (5.0f).reduced (1.0f, 0.0f));
    }
}

void ChoirKeyboard::drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool down, bool over, juce::Colour fill)
{
    juce::MidiKeyboardComponent::drawBlackNote (note, g, area, down, over, fill);
    if (const auto c = tint (note); ! c.isTransparent())
    {
        g.setColour (c);
        g.fillRect (area.reduced (2.0f).withTrimmedTop (area.getHeight() * 0.3f));
    }
    if (ksBase >= 0 && note >= ksBase && note < ksBase + 12)
    {
        g.setColour (Colours::gold);
        g.fillRect (area.removeFromBottom (4.0f).reduced (2.0f, 0.0f));
    }
}

// ====================================================================== helpers

void layoutRow (juce::Rectangle<int> area, std::initializer_list<juce::Component*> items, int gap)
{
    const int n = (int) items.size();
    if (n == 0)
        return;
    const int w = (area.getWidth() - gap * (n - 1)) / n;
    for (auto* c : items)
    {
        if (c != nullptr)
            c->setBounds (area.removeFromLeft (w));
        area.removeFromLeft (gap);
    }
}

juce::String chordDisplayName (const HarmonyResult& h)
{
    if (h.activeCount == 0)
        return "The choir is resting";
    if (h.activeCount == 1)
        return "A solo angel sings";
    const int idx = h.detected >= 0 ? h.detected : h.nearMatch;
    if (idx < 0)
        return "Untuned dissonance";
    const auto& def = harmonyDefs()[(size_t) idx];
    juce::String s = juce::String (noteName (h.rootPc)) + " " + def.name;
    if (h.inverted)
        s << " / " << noteName (h.bassPc);
    if (h.alias == 1)
        s << " (" << noteName (h.bassPc) << " Sus2)";
    else if (h.alias == 2)
        s << " (" << noteName (h.bassPc) << " m6)";
    return h.detected >= 0 ? s : "Approaching " + s;
}

juce::String hintText (int hint)
{
    static const char* t[] = { "Heavenly", "Almost pure", "Pinched nasal", "Over-spread", "Gasping", "Over-blown", "Raspy fry", "Pinched throat", "Drunken wobble" };
    return t[juce::jlimit (0, 8, hint)];
}

juce::String vowelText (int label)
{
    static const char* t[] = { "Pinched nasal", "Oo [u]", "Oh [o]", "Ah [\xc9\x91]", "Eh [\xc9\x9b]", "Ee [i]", "Grimace" };
    return juce::String::fromUTF8 (t[juce::jlimit (0, 6, label)]);
}
} // namespace tta
