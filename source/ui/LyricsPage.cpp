#include "Pages.h"

namespace tta
{
namespace
{
    constexpr int kJumpHeight = 288;
}

LyricsPage::LyricsPage (Ui& u)
    : Page (u),
      rate (u, pid::speechRate, "Speech rate", Knob::Horizontal),
      advance (u, pid::lyricAdvance, "Lyric advance"),
      keyswitch (u, pid::keyswitch, "Jump with keys on the keyboard"),
      ksBase (u, pid::ksBase, "First key", Knob::Horizontal)
{
    for (auto* e : { &lyrics, &speech })
    {
        e->setMultiLine (true, true);
        e->setReturnKeyStartsNewLine (true);
        e->setFont (juce::FontOptions (17.0f));
        e->setIndents (10, 8);
        e->addListener (this);
        addAndMakeVisible (e);
    }
    lang.addItemList (languageNames(), 1);
    lang.onChange = [this] { ui.proc.setText ("lang", lang.getSelectedItemIndex()); };
    addAndMakeVisible (lang);

    help.setText (juce::String::fromUTF8 (
                      "One syllable per note: split words with hyphens (Glo-ri-a). A lone - _ or ~ keeps the vowel over extra notes (melisma). "
                      "Write /ipa/ for exact sounds. Each line is a phrase: keyswitches jump between lines. "
                      "Start a line with [9] to sing it from bar 9 while your DAW plays ([9.3]: beat 3). "
                      "Auto reads English and French; choose the language yourself for the others."),
                  juce::dontSendNotification);
    help.setFont (juce::FontOptions (13.0f));
    help.setColour (juce::Label::textColourId, Colours::textDim);
    help.setJustificationType (juce::Justification::topLeft);
    help.setMinimumHorizontalScale (1.0f);
    error.setColour (juce::Label::textColourId, Colours::bad);
    for (auto* l : { &help, &error })
        addAndMakeVisible (l);

    for (auto* c : std::initializer_list<juce::Component*> { &rate, &advance, &keyswitch, &ksBase })
        addAndMakeVisible (c);
    for (int i = 0; i < 12; ++i)
    {
        jumps[(size_t) i].onClick = [this, i] { ui.proc.engine.cursorCommand (i); };
        jumps[(size_t) i].setTooltip ("Click, or play this key, to jump there. The next note sings from that place.");
        addAndMakeVisible (jumps[(size_t) i]);
    }
    advance.setTooltip ("Per chord: notes started together share a syllable. Per note: every note sings the next one. "
                        "Per angel: each angel walks through the lyrics on its own (counterpoint).");
    keyswitch.setTooltip ("12 keys from the base note: restart, previous line, next line, previous syllable, repeat, then lines 1-7.");
    pullTexts();
}

void LyricsPage::pullTexts()
{
    const juce::ScopedValueSetter<bool> guard (pushing, true);
    if (! lyrics.hasKeyboardFocus (true) && lyrics.getText() != ui.proc.getLyrics())
        lyrics.setText (ui.proc.getLyrics(), false);
    if (! speech.hasKeyboardFocus (true) && speech.getText() != ui.proc.getSpeech())
        speech.setText (ui.proc.getSpeech(), false);
    lang.setSelectedItemIndex (ui.proc.getLanguage(), juce::dontSendNotification);
}

void LyricsPage::timerCallback()
{
    stopTimer();
    if (pushing)
        return;
    ui.proc.setText ("lyrics", lyrics.getText());
    ui.proc.setText ("speech", speech.getText());
}

void LyricsPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (10);
    auto right = r.removeFromRight (r.getWidth() * 42 / 100);
    r.removeFromRight (10);
    drawSection (g, r, "Sung lyrics");
    auto sp = right.removeFromTop (right.getHeight() - kJumpHeight - 10);
    drawSection (g, sp, "Spoken text (Speak mode, one line per key)");
    right.removeFromTop (10);
    drawSection (g, right, "Jump to a place in the words");

    // syllable chips: the current one glows, click to jump
    chips.clear();
    const auto& syl = ui.proc.engine.syllables();
    auto area = chipsArea;
    int x = area.getX(), y = area.getY();
    int line = 0;
    g.setFont (juce::FontOptions (14.0f));
    for (size_t i = 0; i < syl.size(); ++i)
    {
        const auto& s = syl[i];
        if (s.line != line)
        {
            line = s.line;
            x = area.getX();
            y += 30;
        }
        const auto txt = s.melisma ? juce::String ("~") : s.text;
        const int w = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (14.0f), txt) + 16;
        if (x + w > area.getRight())
        {
            x = area.getX();
            y += 30;
        }
        if (y + 24 > area.getBottom())
            break;
        juce::Rectangle<int> chip (x, y, w, 24);
        const bool cur = (int) i == ui.snap.cursor && ui.snap.mode == (int) Mode::Sing;
        g.setColour (cur ? Colours::gold : (s.melisma ? Colours::panelHi.darker (0.3f) : Colours::panelHi));
        g.fillRoundedRectangle (chip.toFloat(), 12.0f);
        if ((int) i == ui.snap.next && ui.snap.mode == (int) Mode::Sing) // the next note starts here
        {
            g.setColour (Colours::gold);
            g.drawRoundedRectangle (chip.toFloat().reduced (0.8f), 11.0f, 1.6f);
        }
        g.setColour (cur ? Colours::bg : (s.melisma ? Colours::textDim : Colours::text));
        g.drawText (txt, chip, juce::Justification::centred);
        if (s.wordEnd && ! s.melisma)
            x += 6;
        chips.push_back ({ chip, (int) i });
        x += w + 4;
    }
    if (syl.empty())
    {
        g.setColour (Colours::textDim);
        g.drawText ("No syllables yet", area, juce::Justification::centredTop);
    }
}

void LyricsPage::mouseDown (const juce::MouseEvent& e)
{
    for (auto& [r, i] : chips)
        if (r.contains (e.getPosition()))
            ui.proc.engine.cursorCommand (99, i);
}

void LyricsPage::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto right = r.removeFromRight (r.getWidth() * 42 / 100);
    r.removeFromRight (10);

    auto left = r.reduced (12, 8);
    auto top = left.removeFromTop (26);
    lang.setBounds (top.removeFromRight (160));
    left.removeFromTop (6);
    auto words = left.removeFromTop (juce::jmax (150, left.getHeight() * 45 / 100));
    lyrics.setBounds (words);
    help.setBounds (left.removeFromTop (58));
    left.removeFromTop (2);
    error.setBounds (left.removeFromTop (18));
    left.removeFromTop (4);
    chipsArea = left;

    auto sp = right.removeFromTop (right.getHeight() - kJumpHeight - 10).reduced (12, 8).withTrimmedTop (28);
    rate.setBounds (sp.removeFromBottom (26));
    sp.removeFromBottom (6);
    speech.setBounds (sp);
    right.removeFromTop (10);
    auto cur = right.reduced (12, 8).withTrimmedTop (26);
    auto low = cur.removeFromBottom (50);
    advance.setBounds (low.removeFromRight (low.getWidth() * 2 / 5).withTrimmedTop (2));
    low.removeFromRight (14);
    keyswitch.setBounds (low.removeFromTop (24));
    ksBase.setBounds (low);
    cur.removeFromBottom (8);
    const int gap = 6, w = (cur.getWidth() - 2 * gap) / 3, h = (cur.getHeight() - 3 * gap) / 4;
    for (int i = 0; i < 12; ++i)
        jumps[(size_t) i].setBounds (cur.getX() + (i / 4) * (w + gap), cur.getY() + (i % 4) * (h + gap), w, h);
}

void LyricsPage::refresh()
{
    if (! isVisible())
        return;
    if (! isTimerRunning())
        pullTexts();
    error.setText (ui.proc.engine.textError(), juce::dontSendNotification);
    const int base = (int) ui.apvts().getRawParameterValue (pid::ksBase)->load();
    const bool switches = ui.apvts().getRawParameterValue (pid::keyswitch)->load() > 0.5f;
    if (base != lastBase || switches != lastSwitches)
    {
        static const char* what[] = { "Restart", "Previous line", "Next line", "Previous syllable", "Repeat", "Line 1", "Line 2", "Line 3", "Line 4", "Line 5", "Line 6", "Line 7" };
        for (int i = 0; i < 12; ++i)
            jumps[(size_t) i].setButtonText ((switches ? juce::MidiMessage::getMidiNoteName (base + i, true, true, 4) + "   " : juce::String()) + what[i]);
        lastBase = base;
        lastSwitches = switches;
        ksBase.setInUse (switches);
    }
    if (ui.snap.mode != lastMode)
    {
        lastMode = ui.snap.mode;
        rate.setInUse (lastMode == (int) Mode::Speak);
        advance.setInUse (lastMode != (int) Mode::Vowel);
        lastCursor = -2;
    }
    if (ui.snap.cursor != lastCursor || ui.snap.next != lastNext || ui.proc.engine.lyricsGeneration() != lastGen)
    {
        lastCursor = ui.snap.cursor;
        lastNext = ui.snap.next;
        lastGen = ui.proc.engine.lyricsGeneration();
        repaint (chipsArea.expanded (4));
    }
}
} // namespace tta
