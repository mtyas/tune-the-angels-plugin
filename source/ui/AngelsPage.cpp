#include "Pages.h"

namespace tta
{
namespace
{
    juce::String P (int a, const char* n) { return angelParam (a, n); }

    void setParam (Ui& ui, const juce::String& id, float plain)
    {
        if (auto* p = ui.param (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plain));
            p->endChangeGesture();
        }
    }

    // the web app's "broken" angels (the tuning game starts from these)
    const float kBroken[kAngels][4] = { { 0.07f, 0.14f, 0.16f, 0.14f }, { 0.96f, 0.18f, 0.22f, 0.20f }, { 0.09f, 0.95f, 0.93f, 0.17f }, { 0.97f, 0.15f, 0.19f, 0.12f } };
} // namespace

AngelCard::AngelCard (Ui& u, int i)
    : ui (u), index (i),
      onBtn (u, P (i, pid::on), "On", true, Colours::angel (i)),
      mute (u, P (i, pid::mute), "M", true, Colours::bad),
      solo (u, P (i, pid::solo), "S", true, Colours::warn),
      vowel (u, P (i, pid::vowel), "Vowel", Knob::Rotary, Colours::angel (i)),
      breath (u, P (i, pid::breath), "Breath", Knob::Rotary, Colours::angel (i)),
      purity (u, P (i, pid::purity), "Purity", Knob::Rotary, Colours::angel (i)),
      grace (u, P (i, pid::grace), "Grace", Knob::Rotary, Colours::angel (i)),
      vol (u, P (i, pid::vol), "Volume"),
      pan (u, P (i, pid::pan), "Pan"),
      detune (u, P (i, pid::detune), "Detune"),
      octave (u, P (i, pid::octave), "Octave"),
      female (u, P (i, pid::female), "Femininity"),
      child (u, P (i, pid::child), "Youth"),
      low (u, P (i, pid::low), "Range low"),
      high (u, P (i, pid::high), "Range high"),
      chan (u, P (i, pid::chan), "MIDI channel")
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &onBtn, &mute, &solo, &vowel, &breath, &purity, &grace, &vol, &pan, &detune,
                                                                         &octave, &female, &child, &low, &high, &chan, &tract, &menu })
        addAndMakeVisible (c);
    for (auto& m : healths)
        addAndMakeVisible (m);
    vowel.setTooltip ("Oo - Oh - Ah - Eh - Ee. Too far either side pinches into a nasal whine or a grimace.");
    breath.setTooltip ("Lung pressure: too little gasps, too much is over-blown.");
    purity.setTooltip ("Clean vocal folds: too low is raspy fry, too high a pinched throat.");
    grace.setTooltip ("Steadiness: low grace wobbles like a tipsy carol singer.");
    female.setTooltip ("Body: from a deep male tract to a female one. Changing it rebuilds the voice (no click, ~0.1 s).");
    child.setTooltip ("Body: adds a child's smaller tract.");
    menu.onClick = [this] {
        juce::PopupMenu m;
        m.addItem (1, "Heavenly (factory tuning)");
        m.addItem (2, "Broken (the web app's starting puzzle)");
        m.addItem (3, "Scramble");
        m.addSeparator();
        m.addItem (4, "Copy this tuning to every angel");
        m.addItem (5, "Select on stage");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menu), [this] (int r) {
            const auto& info = angelInfos()[(size_t) index];
            ui.proc.undo.beginNewTransaction();
            if (r == 1)
                setTune (info.vowel, info.breath, info.purity, info.grace);
            else if (r == 2)
                setTune (kBroken[index][0], kBroken[index][1], kBroken[index][2], kBroken[index][3]);
            else if (r == 3)
            {
                auto& rnd = juce::Random::getSystemRandom();
                setTune (rnd.nextFloat(), rnd.nextFloat(), rnd.nextFloat(), rnd.nextFloat());
            }
            else if (r == 4)
            {
                const auto get = [this] (const char* n) { return ui.apvts().getRawParameterValue (P (index, n))->load(); };
                const float v = get (pid::vowel), b = get (pid::breath), p = get (pid::purity), g = get (pid::grace);
                for (int a = 0; a < kAngels; ++a)
                    if (a != index)
                    {
                        setParam (ui, P (a, pid::vowel), v);
                        setParam (ui, P (a, pid::breath), b);
                        setParam (ui, P (a, pid::purity), p);
                        setParam (ui, P (a, pid::grace), g);
                    }
            }
            else if (r == 5 && ui.selectAngel)
                ui.selectAngel (index);
        });
    };
}

void AngelCard::setTune (float v, float b, float p, float g)
{
    setParam (ui, P (index, pid::vowel), v);
    setParam (ui, P (index, pid::breath), b);
    setParam (ui, P (index, pid::purity), p);
    setParam (ui, P (index, pid::grace), g);
}

void AngelCard::mouseDown (const juce::MouseEvent&)
{
    if (ui.selectAngel)
        ui.selectAngel (index);
}

void AngelCard::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const auto c = Colours::angel (index);
    g.setColour (Colours::panel);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (ui.selected == index ? c : Colours::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, ui.selected == index ? 2.0f : 1.0f);
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.35f), r.getX(), r.getY(), c.withAlpha (0.0f), r.getX(), r.getY() + 70, false));
    g.fillRoundedRectangle (r.withHeight (70), 12.0f);
    const auto& info = angelInfos()[(size_t) index];
    g.setColour (c);
    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.drawText (info.name, 14, 8, getWidth() - 28, 24, juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String (info.role) + "  -  " + status, 14, 30, getWidth() - 28, 18, juce::Justification::centredLeft);
}

void AngelCard::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (40);
    auto btns = r.removeFromTop (26);
    menu.setBounds (btns.removeFromRight (32));
    btns.removeFromRight (6);
    layoutRow (btns, { &onBtn, &mute, &solo }, 6);
    r.removeFromTop (8);
    const int big = juce::jlimit (80, 120, r.getHeight() / 6);
    layoutRow (r.removeFromTop (big), { &vowel, &breath });
    layoutRow (r.removeFromTop (big), { &purity, &grace });
    r.removeFromTop (4);
    for (auto& m : healths)
        m.setBounds (r.removeFromTop (16));
    r.removeFromTop (6);
    tract.setBounds (r.removeFromTop (juce::jlimit (40, 80, r.getHeight() / 6)));
    r.removeFromTop (6);
    const int small = juce::jlimit (60, 76, r.getHeight() / 4);
    layoutRow (r.removeFromTop (small), { &vol, &pan, &detune });
    layoutRow (r.removeFromTop (small), { &octave, &female, &child });
    layoutRow (r.removeFromTop (small), { &low, &high });
    r.removeFromTop (4);
    chan.setBounds (r.removeFromTop (46));
}

void AngelCard::refresh()
{
    const auto& an = ui.snap.angels[(size_t) index];
    for (int k = 0; k < 4; ++k)
    {
        const float v = an.healths[k];
        healths[(size_t) k].set (v, v > 0.75f ? Colours::good : (v > 0.5f ? Colours::warn : Colours::bad));
    }
    if (isShowing())
        tract.set (an.tele, Colours::angel (index));
    const auto s = (an.voiced ? juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, (int) std::lround (an.pitch)), true, true, 4) + "  " : juce::String())
                   + vowelText (an.vowelLabel) + "  " + hintText (an.hint);
    if (s != status)
    {
        status = s;
        repaint (0, 0, getWidth(), 56);
    }
}

AngelsPage::AngelsPage (Ui& u) : Page (u)
{
    for (int a = 0; a < kAngels; ++a)
    {
        cards[(size_t) a] = std::make_unique<AngelCard> (ui, a);
        addAndMakeVisible (*cards[(size_t) a]);
    }
}

void AngelsPage::resized() { layoutRow (getLocalBounds().reduced (10), { cards[0].get(), cards[1].get(), cards[2].get(), cards[3].get() }, 10); }

void AngelsPage::refresh()
{
    if (! isVisible())
        return;
    for (auto& c : cards)
        c->refresh();
}
} // namespace tta
