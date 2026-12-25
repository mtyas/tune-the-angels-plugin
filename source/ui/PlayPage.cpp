#include "Pages.h"

namespace tta
{
PlayPage::PlayPage (Ui& u)
    : Page (u),
      alloc (u, pid::alloc, "Voice allocation"),
      steal (u, pid::steal, "When every angel is busy"),
      legato (u, pid::legato, "Legato: slur instead of a new attack"),
      fold (u, pid::rangeFold, "Fold notes into each angel's range"),
      glide (u, pid::glide, "Glide", Knob::Horizontal),
      window (u, pid::chordWindow, "Chord window", Knob::Horizontal),
      bend (u, pid::bendRange, "Bend range"),
      vib (u, pid::vibrato, "Sung vibrato"),
      modVib (u, pid::modVibrato, "Wheel vibrato"),
      press (u, pid::pressureAmt, "Pressure"),
      vel (u, pid::velSens, "Velocity"),
      transpose (u, pid::transpose, "Transpose"),
      fine (u, pid::fineTune, "Fine tune"),
      a4 (u, pid::a4, "A4"),
      brilliance (u, pid::brilliance, "Brilliance"),
      quality (u, pid::quality, "Voice quality"),
      multicore (u, pid::multicore, "Multicore rendering"),
      mpe (u, pid::mpe, "MPE"),
      slide (u, pid::slideTarget, "Slide (CC74) moves"),
      mpeBend (u, pid::mpeBendRange, "Note bend"),
      slideAmt (u, pid::slideAmt, "Slide amount"),
      ranges (u, -1),
      harmony (u, pid::harmony, "Parts under your melody"),
      harmonyKey (u, pid::harmonyKey, "Key"),
      harmonyScale (u, pid::harmonyScale, "Scale"),
      tuning (u.proc.engine.tuning, "Tuning...")
{
    for (auto* c : std::initializer_list<juce::Component*> { &alloc, &steal, &legato, &fold, &glide, &window, &bend, &vib, &modVib, &press, &vel,
                                                             &transpose, &fine, &a4, &brilliance, &quality, &multicore, &learnList, &clearAll,
                                                             &allocHelp, &engineInfo, &mpe, &slide, &mpeBend, &slideAmt, &mpeInfo,
                                                             &harmony, &harmonyKey, &harmonyScale, &tuning, &ranges })
        addAndMakeVisible (c);
    allocHelp.setFont (juce::FontOptions (13.0f));
    allocHelp.setColour (juce::Label::textColourId, Colours::textDim);
    allocHelp.setJustificationType (juce::Justification::topLeft);
    engineInfo.setFont (juce::FontOptions (13.0f));
    engineInfo.setColour (juce::Label::textColourId, Colours::textDim);
    engineInfo.setJustificationType (juce::Justification::topLeft);
    window.setTooltip ("Notes starting within this time count as one chord: they share a syllable and re-voice without sliding.");
    press.setTooltip ("Channel/poly aftertouch and breath controller (CC2) push more air and brightness.");
    brilliance.setTooltip ("The voice's top-end smoothing (the web app used 3770 Hz).");
    mpeInfo.setFont (juce::FontOptions (13.0f));
    mpeInfo.setColour (juce::Label::textColourId, Colours::textDim);
    mpeInfo.setJustificationType (juce::Justification::topLeft);
    mpe.setTooltip ("MPE controllers (ROLI Seaboard, Expressive E Osmose, LinnStrument...) play each note on its own MIDI channel, "
                    "so every angel gets its own pitch bend, pressure and slide. Auto switches on when the controller or host sends an "
                    "MPE configuration message; choose On if yours does not.");
    mpeBend.setTooltip ("Pitch bend range of each MPE note, in semitones (48 is the MPE standard). The ordinary Bend range "
                        "applies to the zone's master channel. A controller that sends its range (RPN 0) overrides this.");
    slide.setTooltip ("What sliding a finger along the key (CC74) does: in Vowel mode it can move the angel's vowel from Ooh to Ee; "
                      "with lyrics or speech it brightens the voice.");
    // the long names do not fit in half a column: the tooltip has the rest
    for (auto* c : { &mpe, &slide })
    {
        const int chosen = c->combo().getSelectedId(); // changeItemText forgets it
        for (int i = 0; i < c->combo().getNumItems(); ++i)
            c->combo().changeItemText (c->combo().getItemId (i), c->combo().getItemText (i).upToFirstOccurrenceOf (" (", false, false));
        c->combo().setSelectedId (chosen, juce::dontSendNotification);
    }
    for (auto* l : { &allocHelp, &engineInfo, &mpeInfo })
        l->setMinimumHorizontalScale (1.0f);
    learnList.setModel (this);
    learnList.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    learnList.setOpaque (false);
    learnList.setRowHeight (24);
    clearAll.setVisible (false);
    clearAll.onClick = [this] { ui.proc.midiLearn.clearAll(); };
    harmony.setTooltip ("Play a melody with one finger and the other angels add the parts below it. Choir order gives each part "
                        "to the angel that suits it. Not used with Unison or one MIDI channel per angel.");
    tuning.onTuningChanged = [this] { ui.proc.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); };
}

void PlayPage::paint (juce::Graphics& g)
{
    drawSection (g, allocArea, "Who sings which note");
    drawSection (g, harmonyArea, "Auto harmony");
    drawSection (g, exprArea, "Expression");
    drawSection (g, tuneArea, "Tuning");
    drawSection (g, mpeArea, "MPE: expression for each note");
    drawSection (g, engineArea, "Voice engine");
    drawSection (g, learnArea, "MIDI learn");
    if (maps.empty())
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText ("Right-click any control, choose MIDI learn, then move a knob or fader on your keyboard. It will be listed here.",
                          learnList.getBounds().getUnion (clearAll.getBounds()), juce::Justification::topLeft, 6, 1.0f);
    }
}

void PlayPage::resized()
{
    auto r = getLocalBounds().reduced (10);
    const int gap = 10;
    auto col1 = r.removeFromLeft ((r.getWidth() - 2 * gap) * 36 / 100);
    r.removeFromLeft (gap);
    auto col2 = r.removeFromLeft ((r.getWidth() - gap) / 2);
    r.removeFromLeft (gap);
    const auto inner = [] (juce::Rectangle<int> a) { return a.withTrimmedTop (30).reduced (12, 0).withTrimmedBottom (10); };

    harmonyArea = col1.removeFromBottom (136);
    col1.removeFromBottom (gap);
    allocArea = col1;
    auto a = inner (allocArea);
    alloc.setBounds (a.removeFromTop (46));
    allocHelp.setBounds (a.removeFromTop (54));
    steal.setBounds (a.removeFromTop (46));
    a.removeFromTop (6);
    legato.setBounds (a.removeFromTop (24));
    fold.setBounds (a.removeFromTop (24));
    a.removeFromTop (4);
    glide.setBounds (a.removeFromTop (26));
    window.setBounds (a.removeFromTop (26));
    a.removeFromTop (6);
    ranges.setBounds (a);
    auto h = inner (harmonyArea);
    harmony.setBounds (h.removeFromTop (46));
    h.removeFromTop (4);
    layoutRow (h.removeFromTop (46), { &harmonyKey, &harmonyScale });

    exprArea = col2.removeFromTop ((col2.getHeight() - gap) * 56 / 100);
    col2.removeFromTop (gap);
    tuneArea = col2;
    auto e = inner (exprArea);
    const int row = (e.getHeight() - 6) / 2;
    layoutRow (e.removeFromTop (row), { &vib, &modVib, &bend });
    e.removeFromTop (6);
    layoutRow (e, { &press, &vel, &brilliance });
    auto t = inner (tuneArea);
    tuning.setBounds (t.removeFromBottom (28));
    t.removeFromBottom (8);
    layoutRow (t, { &transpose, &fine, &a4 });

    mpeArea = r.removeFromTop (208);
    r.removeFromTop (gap);
    engineArea = r.removeFromTop (166);
    r.removeFromTop (gap);
    learnArea = r;
    auto m = inner (mpeArea);
    layoutRow (m.removeFromTop (46), { &mpe, &slide });
    m.removeFromTop (6);
    auto knobs = m.removeFromLeft (m.getWidth() / 2);
    layoutRow (knobs, { &mpeBend, &slideAmt });
    m.removeFromLeft (8);
    mpeInfo.setBounds (m);
    auto en = inner (engineArea);
    quality.setBounds (en.removeFromTop (46));
    en.removeFromTop (4);
    multicore.setBounds (en.removeFromTop (24));
    engineInfo.setBounds (en);
    auto l = inner (learnArea);
    clearAll.setBounds (l.removeFromBottom (26).removeFromRight (100));
    l.removeFromBottom (4);
    learnList.setBounds (l);
}

void PlayPage::refresh()
{
    if (! isVisible())
        return;
    if (ui.snap.alloc != shownAlloc)
    {
        shownAlloc = ui.snap.alloc;
        allocHelp.setText (allocDescriptions()[juce::jlimit (0, allocDescriptions().size() - 1, shownAlloc)], juce::dontSendNotification);
        const auto mode = (AllocMode) shownAlloc;
        const bool parts = mode != AllocMode::Unison && mode != AllocMode::MidiChannel;
        for (auto* c : { &harmony, &harmonyKey, &harmonyScale })
            c->setInUse (parts);
        steal.setInUse (mode != AllocMode::Unison);
    }
    ranges.refresh();
    // where the player's hands have taken each setting: a dot on its ring
    float bendNow = -1, wheelNow = -1, pressNow = -1, slideNow = -1;
    for (auto& an : ui.snap.angels)
        if (an.voiced)
        {
            if (std::abs (an.bend) > 0.001f)
                bendNow = juce::jmax (bendNow, std::abs (an.bend));
            if (an.wheel > 0.001f)
                wheelNow = juce::jmax (wheelNow, an.wheel);
            if (an.pressure > 0.001f)
                pressNow = juce::jmax (pressNow, an.pressure);
            if (std::abs (an.slide) > 0.001f)
                slideNow = juce::jmax (slideNow, std::abs (an.slide));
        }
    const auto live = [this] (Knob& k, float amount) { k.setLive (amount < 0 ? -1.0f : amount * ui.param (k.paramId)->getValue()); };
    live (bend, ui.snap.mpe ? -1.0f : bendNow);
    live (mpeBend, ui.snap.mpe ? bendNow : -1.0f);
    live (modVib, wheelNow);
    live (press, pressNow);
    live (slideAmt, slideNow);
    const auto& tn = ui.proc.engine.tuning;
    if (const auto t = tn.isMtsConnected() ? juce::String ("MTS-ESP") : tn.getName(); t != shownTuning)
    {
        shownTuning = t;
        tuning.setButtonText ("Scale: " + t);
    }
    const bool mpeUsed = (MpeMode) (int) ui.apvts().getRawParameterValue (pid::mpe)->load() != MpeMode::Off;
    slide.setInUse (mpeUsed);
    mpeBend.setInUse (mpeUsed);
    slideAmt.setInUse (mpeUsed && (SlideTarget) (int) ui.apvts().getRawParameterValue (pid::slideTarget)->load() != SlideTarget::Off);
    auto m = ui.proc.midiLearn.mappings();
    const bool changed = m.size() != maps.size()
                         || ! std::equal (m.begin(), m.end(), maps.begin(), [] (const auto& x, const auto& y) { return x.cc == y.cc && x.paramId == y.paramId; });
    if (changed)
    {
        maps = std::move (m);
        learnList.updateContent();
        clearAll.setVisible (! maps.empty());
        repaint();
    }
    juce::String mi;
    if (ui.snap.mpe)
    {
        mi << "MPE active.\n";
        if (ui.snap.mpeLower > 0)
            mi << "Lower zone: master 1, notes on 2-" << (1 + ui.snap.mpeLower) << ".\n";
        if (ui.snap.mpeUpper > 0)
            mi << "Upper zone: master 16, notes on " << (16 - ui.snap.mpeUpper) << "-15.\n";
        mi << "Tip: Round robin or Tessitura keeps each finger on one angel.";
    }
    else
        mi << "MPE off: one pitch bend and pressure per MIDI channel.";
    mpeInfo.setText (mi, juce::dontSendNotification);

    const auto learning = ui.proc.midiLearn.learningParam();
    juce::String info;
    info << "Voices run at " << juce::String (ui.snap.internalRate / 1000.0, 1) << " kHz. Classic sounds like the web app and costs least; High follows the host's rate. "
         << "Each angel also has its own dry output, which you can switch on in your host.";
    if (learning.isNotEmpty())
        if (auto* p = ui.param (learning))
            info = "Move a controller for \"" + p->getName (64) + "\"...";
    engineInfo.setText (info, juce::dontSendNotification);
}

void PlayPage::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) maps.size())
        return;
    const auto& m = maps[(size_t) row];
    if (selected)
        g.fillAll (Colours::gold.withAlpha (0.15f));
    g.setColour (Colours::gold);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText ("CC " + juce::String (m.cc), 8, 0, 70, h, juce::Justification::centredLeft);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (14.0f));
    auto* p = ui.param (m.paramId);
    g.drawText (p != nullptr ? p->getName (64) : m.paramId, 80, 0, w - 130, h, juce::Justification::centredLeft);
    g.setColour (Colours::bad);
    g.drawText ("forget", w - 56, 0, 50, h, juce::Justification::centredRight);
}

void PlayPage::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (row >= 0 && row < (int) maps.size() && e.x > learnList.getWidth() - 64)
        ui.proc.midiLearn.clear (maps[(size_t) row].paramId);
}

// ====================================================================== effects

EffectsPage::EffectsPage (Ui& u)
    : Page (u),
      building (u, pid::reverbLevel, {}),
      reverb (u),
      plan (u),
      tone (u),
      meter (u),
      mix (u, pid::reverbMix, "Amount"),
      shimmer (u, pid::shimmer, "Shimmer"),
      ensemble (u, pid::ensemble, "Ensemble"),
      warmth (u, pid::warmth, "Warmth"),
      silk (u, pid::silk, "Silk"),
      master (u, pid::masterVol, "Master"),
      width (u, pid::width, "Stereo width"),
      festive (u, pid::festiveVol, "Miracles", Knob::Horizontal),
      backingVol (u, pid::backingVol, "Band", Knob::Horizontal),
      comp (u, pid::comp, "Glue compressor"),
      limiter (u, pid::limiter, "Safety limiter"),
      bloom (u, pid::bloom, "Reverb blooms near a harmony"),
      growth (u, pid::growth, "Cathedral grows with discoveries"),
      miracles (u, pid::harmonyFx, "Miracles on a pure harmony"),
      backing (u, pid::backing, "Festive band (host tempo)"),
      experience (u, pid::experience, {})
{
    for (auto* c : std::initializer_list<juce::Component*> { &building, &reverb, &plan, &tone, &meter, &mix, &shimmer, &ensemble, &warmth, &silk, &master, &width, &festive, &backingVol,
                                                             &comp, &limiter, &bloom, &growth, &miracles, &backing, &experience, &funHelp,
                                                             &resetGrimoire })
        addAndMakeVisible (c);
    funHelp.setFont (juce::FontOptions (13.0f));
    funHelp.setColour (juce::Label::textColourId, Colours::textDim);
    funHelp.setJustificationType (juce::Justification::topLeft);
    resetGrimoire.onClick = [this] { ui.proc.uiState.setProperty ("grimoire", 0, nullptr); };
}

void EffectsPage::paint (juce::Graphics& g)
{
    drawSection (g, cathArea, "Cathedral");
    drawSection (g, planArea, "Stage plan: pan and volume");
    drawSection (g, toneArea, "Tone and master");
    drawSection (g, gameArea, "Harmony game");

    // grimoire: the twelve harmonies, found or not
    const int found = (int) ui.proc.uiState.getProperty ("grimoire", 0);
    const int gap = 4, cw = (bookArea.getWidth() - 3 * gap) / 4, ch = (bookArea.getHeight() - 2 * gap) / 3;
    for (int i = 0; i < kHarmonies; ++i)
    {
        juce::Rectangle<int> cell (bookArea.getX() + (i % 4) * (cw + gap), bookArea.getY() + (i / 4) * (ch + gap), cw, ch);
        const auto& d = harmonyDefs()[(size_t) i];
        const bool has = (found >> i) & 1;
        const auto c = juce::Colour (d.colour).withMultipliedSaturation (0.55f).withMultipliedBrightness (0.88f);
        g.setColour (has ? c.withAlpha (0.2f) : Colours::well);
        g.fillRoundedRectangle (cell.toFloat(), 5.0f);
        g.setColour (has ? c : Colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (has ? juce::String (d.poeticName) : juce::String (d.name), cell.reduced (4, 2), juce::Justification::centred, 2, 0.85f);
    }
}

void EffectsPage::resized()
{
    auto r = getLocalBounds().reduced (10);
    const int gap = 10;
    auto left = r.removeFromLeft ((r.getWidth() - gap) * 54 / 100);
    r.removeFromLeft (gap);
    const auto inner = [] (juce::Rectangle<int> a) { return a.withTrimmedTop (34).reduced (12, 0).withTrimmedBottom (10); };
    const int topHeight = (left.getHeight() - gap) * 52 / 100;

    cathArea = left.removeFromTop (topHeight);
    left.removeFromTop (gap);
    toneArea = left;
    planArea = r.removeFromTop (topHeight - 30);
    r.removeFromTop (gap);
    gameArea = r;

    building.setBounds (cathArea.withHeight (34).withTrimmedTop (5).removeFromRight (250).withTrimmedRight (12));
    auto c = inner (cathArea);
    const int kh = juce::jlimit (84, 116, c.getHeight() / 3);
    layoutRow (c.removeFromBottom (kh), { &mix, &shimmer, &ensemble });
    c.removeFromBottom (6);
    reverb.setBounds (c);

    auto t = inner (toneArea);
    layoutRow (t.removeFromBottom (kh), { &warmth, &silk, &width, &master });
    t.removeFromBottom (6);
    auto side = t.removeFromRight (t.getWidth() * 44 / 100).withTrimmedLeft (14);
    tone.setBounds (t);
    meter.setBounds (side.removeFromBottom (54));
    comp.setBounds (side.removeFromTop (26));
    limiter.setBounds (side.removeFromTop (26));

    plan.setBounds (inner (planArea));

    experience.setBounds (gameArea.withHeight (34).withTrimmedTop (5).removeFromRight (210).withTrimmedRight (12));
    auto f = inner (gameArea);
    funHelp.setBounds (f.removeFromTop (34));
    auto row = f.removeFromTop (26);
    layoutRow (row, { &bloom, &miracles });
    row = f.removeFromTop (26);
    layoutRow (row, { &growth, &backing });
    row = f.removeFromTop (28);
    layoutRow (row, { &festive, &backingVol }, 16);
    f.removeFromTop (4);
    resetGrimoire.setBounds (f.removeFromBottom (24).removeFromRight (150));
    f.removeFromBottom (6);
    bookArea = f;
}

void EffectsPage::refresh()
{
    if (! isVisible())
        return;
    reverb.refresh();
    plan.refresh();
    tone.refresh();
    meter.refresh();
    const bool fun = ui.snap.fun;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &bloom, &growth, &miracles, &backing, &festive, &backingVol })
        c->setAlpha (fun ? 1.0f : 0.45f);
    funHelp.setText (fun ? "Sing pure, healthy chords: the cathedral swells, the angels celebrate and new harmonies enlarge it."
                         : "Professional: nothing reacts to the harmony. The switches below work once you choose Fun.",
                     juce::dontSendNotification);
    const int found = (int) ui.proc.uiState.getProperty ("grimoire", 0);
    if (found != lastFound)
    {
        lastFound = found;
        repaint();
    }
}

// ====================================================================== about

AboutPage::AboutPage (Ui& u) : Page (u)
{
    for (auto* l : { &site, &kofi, &github, &chimera })
    {
        l->setFont (juce::FontOptions (15.0f), false);
        l->setColour (juce::HyperlinkButton::textColourId, Colours::gold);
        addAndMakeVisible (l);
    }
    credits.setMultiLine (true);
    credits.setReadOnly (true);
    credits.setFont (juce::FontOptions (14.0f));
    credits.setText (juce::String::fromUTF8 (
        "Tune the Angels " TTA_VERSION_STRING " - a physically modelled singing choir.\n"
        "Created by Matthew Tyas (mtyas.com). Free and open source under the MIT licence.\n\n"
        "Voice engine: CHIMERA vocal synth by Jameson Hodge (jamesondh), MIT licence - an articulatory model of the human voice: "
        "lungs, vocal folds, a 2D vocal tract with nasal coupling, and a singing/speech planner. Each angel is one CHIMERA voice.\n"
        "Pronunciation: the CMU Pronouncing Dictionary (Carnegie Mellon University, BSD-style licence).\n"
        "Plugin framework: JUCE (juce.com), CLAP via clap-juce-extensions (free-audio).\n"
        "3D stage: three.js (MIT), from the Tune the Angels web app.\n\n"
        "Playing tips\n"
        "  - Lyrics: one syllable per note, hyphenate words, - holds a vowel across notes.\n"
        "  - Keyswitches (default C1): restart, previous/next line, previous syllable, repeat, lines 1-7.\n"
        "  - Mod wheel = vibrato, aftertouch / breath (CC2) = air and brightness, CC11 = expression, sustain pedal holds the choir.\n"
        "  - Right-click any control or picture for MIDI learn. Drag with Shift for fine steps, double-click for the default.\n"
        "  - Undo and redo: Ctrl+Z / Ctrl+Y (Cmd on a Mac). Program changes load factory presets.\n"
        "  - Fun mode is the web app's harmony game; Professional mode keeps the instrument still and predictable.\n"),
                     false);
    addAndMakeVisible (credits);
}

void AboutPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (10);
    drawSection (g, r, "About and credits");
    g.setColour (Colours::gold);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("Tune the Angels", r.reduced (24, 36).removeFromTop (44), juce::Justification::centredLeft);
}

void AboutPage::resized()
{
    auto r = getLocalBounds().reduced (10).reduced (24, 36);
    r.removeFromTop (54);
    auto links = r.removeFromTop (28);
    layoutRow (links.removeFromLeft (juce::jmin (links.getWidth(), 760)), { &site, &kofi, &github, &chimera }, 10);
    r.removeFromTop (12);
    credits.setBounds (r);
}
} // namespace tta
