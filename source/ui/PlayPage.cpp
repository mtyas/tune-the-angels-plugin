#include "Pages.h"

namespace tta
{
PlayPage::PlayPage (Ui& u)
    : Page (u),
      alloc (u, pid::alloc, "Voice allocation"),
      steal (u, pid::steal, "When every angel is busy"),
      legato (u, pid::legato, "Legato (slur instead of re-attack)"),
      fold (u, pid::rangeFold, "Fold notes into each angel's range"),
      glide (u, pid::glide, "Glide", Knob::Horizontal),
      window (u, pid::chordWindow, "Chord window", Knob::Horizontal),
      bend (u, pid::bendRange, "Bend range"),
      vib (u, pid::vibrato, "Sung vibrato"),
      modVib (u, pid::modVibrato, "Mod wheel vib."),
      press (u, pid::pressureAmt, "Pressure/breath"),
      vel (u, pid::velSens, "Velocity sens."),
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
      harmony (u, pid::harmony, "Parts under your melody"),
      harmonyKey (u, pid::harmonyKey, "Key"),
      harmonyScale (u, pid::harmonyScale, "Scale"),
      tuning (u.proc.engine.tuning, "Tuning...")
{
    for (auto* c : std::initializer_list<juce::Component*> { &alloc, &steal, &legato, &fold, &glide, &window, &bend, &vib, &modVib, &press, &vel,
                                                             &transpose, &fine, &a4, &brilliance, &quality, &multicore, &learnList, &clearAll,
                                                             &allocHelp, &engineInfo, &mpe, &slide, &mpeBend, &slideAmt, &mpeInfo,
                                                             &harmony, &harmonyKey, &harmonyScale, &tuning })
        addAndMakeVisible (c);
    allocHelp.setFont (juce::FontOptions (14.0f));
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
    learnList.setModel (this);
    learnList.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    learnList.setOpaque (false);
    learnList.setRowHeight (26);
    clearAll.onClick = [this] { ui.proc.midiLearn.clearAll(); };
    harmony.setTooltip ("Play a melody with one finger and the other angels add the parts below it. Choir order gives each part "
                        "to the angel that suits it. Not used with Unison or one MIDI channel per angel.");
    tuning.onTuningChanged = [this] { ui.proc.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); };
}

void PlayPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (10);
    auto col1 = r.removeFromLeft (r.getWidth() / 3);
    r.removeFromLeft (10);
    auto col2 = r.removeFromLeft ((r.getWidth() - 10) / 2);
    r.removeFromLeft (10);
    drawSection (g, col1.removeFromBottom (harmonyHeight), "Auto harmony");
    col1.removeFromBottom (10);
    drawSection (g, col1, "Voice allocation");
    auto expr = col2.removeFromTop (col2.getHeight() / 2);
    drawSection (g, expr, "Expression");
    col2.removeFromTop (10);
    drawSection (g, col2, "Tuning and engine");
    drawSection (g, r.removeFromTop (mpeHeight), "MPE (per-note expression)");
    r.removeFromTop (10);
    drawSection (g, r, "MIDI learn (right-click any control)");
    if (maps.empty())
    {
        g.setColour (Colours::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText ("No controller mapped yet.\nRight-click a knob, choose MIDI learn, then move a knob or fader on your keyboard.",
                          learnList.getBounds().reduced (10), juce::Justification::centredTop, 4);
    }
}

void PlayPage::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto col1 = r.removeFromLeft (r.getWidth() / 3);
    auto harm = col1.removeFromBottom (harmonyHeight).reduced (12, 0).withTrimmedTop (30).withTrimmedBottom (8);
    col1 = col1.reduced (12, 0).withTrimmedTop (30);
    r.removeFromLeft (10);
    auto col2 = r.removeFromLeft ((r.getWidth() - 10) / 2);
    r.removeFromLeft (10);

    harmony.setBounds (harm.removeFromTop (48));
    harm.removeFromTop (6);
    layoutRow (harm.removeFromTop (48), { &harmonyKey, &harmonyScale });

    const int air = juce::jlimit (2, 14, (col1.getHeight() - 278) / 5); // more air in a taller window
    alloc.setBounds (col1.removeFromTop (48));
    col1.removeFromTop (air);
    allocHelp.setBounds (col1.removeFromTop (74));
    steal.setBounds (col1.removeFromTop (48));
    col1.removeFromTop (air);
    legato.setBounds (col1.removeFromTop (25));
    fold.setBounds (col1.removeFromTop (25));
    col1.removeFromTop (air);
    glide.setBounds (col1.removeFromTop (24));
    window.setBounds (col1.removeFromTop (24));

    auto expr = col2.removeFromTop (col2.getHeight() / 2).reduced (12, 30);
    const int kh = juce::jmin (100, expr.getHeight() / 2);
    layoutRow (expr.removeFromTop (kh), { &bend, &vib, &modVib });
    layoutRow (expr.removeFromTop (kh), { &press, &vel });
    col2.removeFromTop (10);
    auto eng = col2.reduced (12, 30);
    layoutRow (eng.removeFromTop (kh), { &transpose, &fine, &a4, &brilliance });
    eng.removeFromTop (6);
    quality.setBounds (eng.removeFromTop (48));
    auto engRow = eng.removeFromTop (26);
    tuning.setBounds (engRow.removeFromRight (110));
    multicore.setBounds (engRow);
    engineInfo.setBounds (eng);

    auto mpeArea = r.removeFromTop (mpeHeight).reduced (12, 30);
    r.removeFromTop (10);
    layoutRow (mpeArea.removeFromTop (48), { &mpe, &slide });
    mpeArea.removeFromTop (4);
    auto knobs = mpeArea.removeFromLeft (juce::jmin (180, mpeArea.getWidth() / 2));
    layoutRow (knobs, { &mpeBend, &slideAmt });
    mpeArea.removeFromLeft (8);
    mpeInfo.setBounds (mpeArea);

    auto learn = r.reduced (12, 30);
    clearAll.setBounds (learn.removeFromBottom (28).removeFromRight (120));
    learn.removeFromBottom (6);
    learnList.setBounds (learn);
}

void PlayPage::refresh()
{
    if (! isVisible())
        return;
    allocHelp.setText (allocDescriptions()[juce::jlimit (0, allocDescriptions().size() - 1, ui.snap.alloc)], juce::dontSendNotification);
    auto m = ui.proc.midiLearn.mappings();
    const bool changed = m.size() != maps.size()
                         || ! std::equal (m.begin(), m.end(), maps.begin(), [] (const auto& x, const auto& y) { return x.cc == y.cc && x.paramId == y.paramId; });
    if (changed)
    {
        maps = std::move (m);
        learnList.updateContent();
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
    info << "Voice rendered at " << juce::String (ui.snap.internalRate / 1000.0, 1) << " kHz, "
         << (int) std::thread::hardware_concurrency() << " CPU threads available.\n"
         << "Classic quality matches the web app exactly and costs least; High renders at the host rate.\n"
         << "Per-angel direct outputs can be enabled in your host (dry copies; the main mix stays complete).";
    if (learning.isNotEmpty())
        if (auto* p = ui.param (learning))
            info = "Waiting for a controller for \"" + p->getName (64) + "\"...\n\n" + info;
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
      level (u, pid::reverbLevel, "Cathedral", Knob::Horizontal),
      mix (u, pid::reverbMix, "Reverb amount"),
      shimmer (u, pid::shimmer, "Shimmer"),
      ensemble (u, pid::ensemble, "Ensemble"),
      warmth (u, pid::warmth, "Warmth"),
      silk (u, pid::silk, "Silk"),
      master (u, pid::masterVol, "Master"),
      width (u, pid::width, "Stereo width"),
      festive (u, pid::festiveVol, "Miracle volume", Knob::Horizontal),
      backingVol (u, pid::backingVol, "Backing volume", Knob::Horizontal),
      comp (u, pid::comp, "Glue compressor"),
      limiter (u, pid::limiter, "Safety limiter"),
      bloom (u, pid::bloom, "Reverb blooms as a harmony nears"),
      growth (u, pid::growth, "Cathedral grows with each new harmony"),
      miracles (u, pid::harmonyFx, "Miracle sounds on a locked harmony"),
      backing (u, pid::backing, "Festive backing band (follows host tempo)"),
      experience (u, pid::experience, "Experience")
{
    for (auto* c : std::initializer_list<juce::Component*> { &level, &mix, &shimmer, &ensemble, &warmth, &silk, &master, &width, &festive, &backingVol,
                                                             &comp, &limiter, &bloom, &growth, &miracles, &backing, &experience, &stageName, &funHelp,
                                                             &resetGrimoire })
        addAndMakeVisible (c);
    stageName.setFont (juce::FontOptions (17.0f));
    stageName.setColour (juce::Label::textColourId, Colours::gold);
    funHelp.setFont (juce::FontOptions (13.0f));
    funHelp.setColour (juce::Label::textColourId, Colours::textDim);
    funHelp.setJustificationType (juce::Justification::topLeft);
    resetGrimoire.onClick = [this] { ui.proc.uiState.setProperty ("grimoire", 0, nullptr); };
}

void EffectsPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (10);
    auto left = r.removeFromLeft (r.getWidth() / 2);
    r.removeFromLeft (10);
    auto cath = left.removeFromTop (left.getHeight() / 2);
    drawSection (g, cath, "Cathedral");
    left.removeFromTop (10);
    drawSection (g, left, "Mix and master");
    drawSection (g, r, "Harmony game (Fun mode)");

    // grimoire: the twelve harmonies, found or not
    const int found = (int) ui.proc.uiState.getProperty ("grimoire", 0);
    auto gr = r.reduced (12, 30).removeFromBottom (150);
    gr.removeFromBottom (36);
    const int cw = gr.getWidth() / 4, ch = gr.getHeight() / 3;
    for (int i = 0; i < kHarmonies; ++i)
    {
        juce::Rectangle<int> cell (gr.getX() + (i % 4) * cw, gr.getY() + (i / 4) * ch, cw - 4, ch - 4);
        const auto& d = harmonyDefs()[(size_t) i];
        const bool has = (found >> i) & 1;
        g.setColour (has ? juce::Colour (d.colour).withAlpha (0.25f) : Colours::panelHi);
        g.fillRoundedRectangle (cell.toFloat(), 6.0f);
        g.setColour (has ? juce::Colour (d.colour) : Colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (has ? juce::String (d.poeticName) : juce::String (d.name) + " ?", cell.reduced (4), juce::Justification::centred, 2);
    }
}

void EffectsPage::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto left = r.removeFromLeft (r.getWidth() / 2);
    r.removeFromLeft (10);
    auto cath = left.removeFromTop (left.getHeight() / 2).reduced (12, 30);
    stageName.setBounds (cath.removeFromTop (24));
    level.setBounds (cath.removeFromTop (34));
    cath.removeFromTop (6);
    layoutRow (cath.removeFromTop (juce::jmin (100, cath.getHeight())), { &mix, &shimmer, &ensemble });
    left.removeFromTop (10);
    auto mixA = left.reduced (12, 30);
    const int kh = juce::jmin (100, mixA.getHeight() / 2);
    layoutRow (mixA.removeFromTop (kh), { &warmth, &silk, &width, &master });
    mixA.removeFromTop (8);
    comp.setBounds (mixA.removeFromTop (26).withWidth (240));
    limiter.setBounds (mixA.removeFromTop (26).withWidth (240));

    auto fun = r.reduced (12, 30);
    experience.setBounds (fun.removeFromTop (48).withWidth (240));
    fun.removeFromTop (4);
    funHelp.setBounds (fun.removeFromTop (36));
    for (auto* t : { &bloom, &growth, &miracles, &backing })
        t->setBounds (fun.removeFromTop (26));
    fun.removeFromTop (4);
    festive.setBounds (fun.removeFromTop (24));
    backingVol.setBounds (fun.removeFromTop (24));
    resetGrimoire.setBounds (r.reduced (12, 30).removeFromBottom (28).removeFromRight (170));
}

void EffectsPage::refresh()
{
    if (! isVisible())
        return;
    stageName.setText (reverbStageNames()[juce::jlimit (0, 12, ui.snap.reverbLevel)], juce::dontSendNotification);
    const bool fun = ui.snap.fun;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &bloom, &growth, &miracles, &backing, &festive, &backingVol })
        c->setAlpha (fun ? 1.0f : 0.45f);
    funHelp.setText (fun ? "Tune pure, healthy chords: the cathedral swells, angels celebrate, new harmonies enlarge the cathedral."
                         : "Professional mode: nothing reacts to the harmony. These switches take effect when you choose Fun.",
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
        "  - Right-click any control for MIDI learn. Ctrl+Z / Ctrl+Y undo and redo. Program changes load factory presets.\n"
        "  - Fun mode is the web app's harmony game; Professional mode keeps the instrument still and predictable.\n"),
                     false);
    addAndMakeVisible (credits);
}

void AboutPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (10);
    drawSection (g, r, "About and credits");
    g.setColour (Colours::gold);
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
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
