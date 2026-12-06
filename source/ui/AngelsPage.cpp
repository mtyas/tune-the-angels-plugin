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
    for (juce::Component* c : std::initializer_list<juce::Component*> { &vowel, &breath, &purity, &grace, &vol, &pan, &detune,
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
    octave.setTooltip ("Sings this many octaves above or below the key played.");
    low.setTooltip ("Lowest key this angel takes (Tessitura and Key split modes, and range folding).");
    high.setTooltip ("Highest key this angel takes.");
    chan.setTooltip ("The MIDI channel this angel listens to in MIDI channel mode.");
    menu.setTooltip ("Factory, broken or scrambled tuning; copy this tuning to the whole choir.");
    menu.onClick = [this] {
        juce::PopupMenu m;
        m.addItem (1, "Heavenly (factory tuning)");
        m.addItem (2, "Broken (the web app's starting puzzle)");
        m.addItem (3, "Scramble");
        m.addSeparator();
        m.addItem (4, "Copy this tuning to every angel");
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

void AngelCard::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const auto c = Colours::angel (index);
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.22f), r.getX(), r.getY(), c.withAlpha (0.0f), r.getX(), r.getY() + 90, false));
    g.fillRoundedRectangle (r.withHeight (90), 12.0f);
    const auto& info = angelInfos()[(size_t) index];
    g.setColour (c);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText (info.name, 16, 8, getWidth() / 2, 32, juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (15.0f));
    g.drawText (juce::String (info.role) + "  -  " + status, 16, 40, getWidth() - 200, 20, juce::Justification::centredLeft);

    drawSection (g, voiceArea, "Voice tuning");
    drawSection (g, healthArea, "Vocal health");
    drawSection (g, bodyArea, "Body");
    drawSection (g, mixArea, "Mix");
    drawSection (g, rangeArea, "Range & MIDI");
}

void AngelCard::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop (66);
    menu.setBounds (head.removeFromRight (130).reduced (8, 16));
    r.removeFromTop (4);

    const int gap = 10;
    auto top = r.removeFromTop (juce::jmax (220, (r.getHeight() - gap) * 58 / 100));
    r.removeFromTop (gap);
    voiceArea = top.removeFromLeft (top.getWidth() * 56 / 100);
    top.removeFromLeft (gap);
    healthArea = top;

    const int w3 = (r.getWidth() - 2 * gap) / 3;
    bodyArea = r.removeFromLeft (w3);
    r.removeFromLeft (gap);
    mixArea = r.removeFromLeft (w3);
    r.removeFromLeft (gap);
    rangeArea = r;

    const auto inner = [] (juce::Rectangle<int> a) { return a.withTrimmedTop (26).reduced (10, 8); };
    layoutRow (inner (voiceArea), { &vowel, &breath, &purity, &grace }, 10);

    auto h = inner (healthArea);
    for (auto& m : healths)
    {
        m.setBounds (h.removeFromTop (20));
        h.removeFromTop (6);
    }
    h.removeFromTop (4);
    tract.setBounds (h);

    layoutRow (inner (bodyArea), { &female, &child, &octave }, 8);
    layoutRow (inner (mixArea), { &vol, &pan, &detune }, 8);
    auto rg = inner (rangeArea);
    const int cw = juce::jmin (150, rg.getWidth() / 3);
    auto cbox = rg.removeFromRight (cw);
    chan.setBounds (cbox.withSizeKeepingCentre (cw, 52));
    rg.removeFromRight (8);
    layoutRow (rg, { &low, &high }, 8);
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
        repaint (0, 0, getWidth(), 66);
    }
}

// ------------------------------------------------------------------ singer list

AngelTab::AngelTab (Ui& u, int i)
    : ui (u), index (i),
      onBtn (u, P (i, pid::on), "On", true, Colours::angel (i)),
      mute (u, P (i, pid::mute), "M", true, Colours::bad),
      solo (u, P (i, pid::solo), "S", true, Colours::warn)
{
    addAndMakeVisible (onBtn);
    addAndMakeVisible (mute);
    addAndMakeVisible (solo);
    onBtn.setTooltip ("Angel on or off (an off angel takes no notes).");
    mute.setTooltip ("Mute");
    solo.setTooltip ("Solo");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void AngelTab::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto c = Colours::angel (index);
    const bool sel = ui.selected == index;
    g.setColour (sel ? Colours::panelHi : Colours::panel);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (sel ? c : Colours::line);
    g.drawRoundedRectangle (r, 10.0f, sel ? 2.0f : 1.0f);
    if (sel)
    {
        g.setColour (c);
        g.fillRoundedRectangle (r.withWidth (5.0f).reduced (0, 10), 2.5f);
    }
    // glow dot: brighter while singing
    const float glow = juce::jlimit (0.0f, 1.0f, level * 6.0f);
    const auto dot = juce::Rectangle<float> (16, 16, 18, 18);
    g.setColour (c.withAlpha (0.25f + 0.75f * glow));
    g.fillEllipse (dot);
    g.setColour (c);
    g.drawEllipse (dot, 1.5f);

    const auto& info = angelInfos()[(size_t) index];
    g.setColour (sel ? c : Colours::text);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText (info.name, 44, 10, getWidth() - 54, 24, juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String (info.role) + "  " + status, 44, 32, getWidth() - 54, 18, juce::Justification::centredLeft);

    // health bar along the bottom
    auto bar = juce::Rectangle<float> (16.0f, (float) getHeight() - 12.0f, (float) getWidth() - 32.0f, 4.0f);
    g.setColour (Colours::line);
    g.fillRoundedRectangle (bar, 2.0f);
    g.setColour (health > 0.75f ? Colours::good : (health > 0.5f ? Colours::warn : Colours::bad));
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, health)), 2.0f);
}

void AngelTab::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    r.removeFromTop (56);
    r = r.removeFromTop (26).withTrimmedLeft (32);
    layoutRow (r, { &onBtn, &mute, &solo }, 6);
}

void AngelTab::mouseDown (const juce::MouseEvent&)
{
    if (ui.selectAngel)
        ui.selectAngel (index);
}

void AngelTab::refresh()
{
    const auto& an = ui.snap.angels[(size_t) index];
    const auto s = an.voiced ? juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, (int) std::lround (an.pitch)), true, true, 4) : juce::String();
    if (s != status || std::abs (an.level - level) > 0.005f || std::abs (an.health - health) > 0.01f)
    {
        status = s;
        level = an.level;
        health = an.health;
        repaint();
    }
}

// ------------------------------------------------------------------ page

AngelsPage::AngelsPage (Ui& u) : Page (u)
{
    for (int a = 0; a < kAngels; ++a)
    {
        tabs[(size_t) a] = std::make_unique<AngelTab> (ui, a);
        addAndMakeVisible (*tabs[(size_t) a]);
        cards[(size_t) a] = std::make_unique<AngelCard> (ui, a);
        addChildComponent (*cards[(size_t) a]);
    }
    show (ui.selected);
}

void AngelsPage::show (int a)
{
    a = juce::jlimit (0, kAngels - 1, a);
    if (a == shown)
        return;
    shown = a;
    for (int i = 0; i < kAngels; ++i)
        cards[(size_t) i]->setVisible (i == a);
    for (auto& t : tabs)
        t->repaint();
}

void AngelsPage::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto list = r.removeFromLeft (juce::jlimit (200, 260, r.getWidth() / 5));
    r.removeFromLeft (10);
    const int th = juce::jmin (110, (list.getHeight() - 3 * 8) / kAngels);
    for (auto& t : tabs)
    {
        t->setBounds (list.removeFromTop (th));
        list.removeFromTop (8);
    }
    for (auto& c : cards)
        c->setBounds (r);
}

void AngelsPage::refresh()
{
    if (! isVisible())
        return;
    show (ui.selected);
    for (auto& t : tabs)
        t->refresh();
    cards[(size_t) shown]->refresh();
}
} // namespace tta
