#include "Pages.h"

namespace tta
{
LyricsPage::LyricsPage (Ui& u)
    : Page (u),
      rate (u, pid::speechRate, "Speech rate"),
      window (u, pid::chordWindow, "Chord window"),
      advance (u, pid::lyricAdvance, "Lyric advance"),
      keyswitch (u, pid::keyswitch, "Lyric keyswitches"),
      ksBase (u, pid::ksBase, "Keyswitch base")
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
    error.setColour (juce::Label::textColourId, Colours::bad);
    for (auto* l : { &help, &error })
        addAndMakeVisible (l);

    for (auto* c : std::initializer_list<juce::Component*> { &rate, &window, &advance, &keyswitch, &ksBase, &restart, &prevLine, &nextLine, &prevSyl, &repeat })
        addAndMakeVisible (c);
    restart.onClick = [this] { ui.proc.engine.cursorCommand (0); };
    prevLine.onClick = [this] { ui.proc.engine.cursorCommand (1); };
    nextLine.onClick = [this] { ui.proc.engine.cursorCommand (2); };
    prevSyl.onClick = [this] { ui.proc.engine.cursorCommand (3); };
    repeat.onClick = [this] { ui.proc.engine.cursorCommand (4); };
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
    auto right = r.removeFromRight (r.getWidth() * 2 / 5);
    r.removeFromRight (10);
    drawSection (g, r, "Sung lyrics");
    auto sp = right.removeFromTop (right.getHeight() / 2);
    drawSection (g, sp, "Spoken text (Speak mode: one line per key)");
    right.removeFromTop (10);
    drawSection (g, right, "Lyric cursor");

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
    auto right = r.removeFromRight (r.getWidth() * 2 / 5);
    r.removeFromRight (10);

    auto left = r.reduced (12, 30);
    auto top = left.removeFromTop (28);
    lang.setBounds (top.removeFromRight (160));
    left.removeFromTop (6);
    help.setBounds (left.removeFromTop (70));
    lyrics.setBounds (left.removeFromTop (left.getHeight() / 2));
    error.setBounds (left.removeFromTop (20));
    left.removeFromTop (6);
    chipsArea = left;

    auto sp = right.removeFromTop (right.getHeight() / 2).reduced (12, 30);
    rate.setBounds (sp.removeFromRight (100).withHeight (100));
    sp.removeFromRight (8);
    speech.setBounds (sp);
    right.removeFromTop (10);
    auto cur = right.reduced (12, 30);
    layoutRow (cur.removeFromTop (30), { &restart, &prevLine, &nextLine, &prevSyl, &repeat }, 6);
    cur.removeFromTop (10);
    auto row = cur.removeFromTop (100);
    layoutRow (row, { &advance, &window, &ksBase }, 10);
    advance.setBounds (advance.getBounds().withHeight (48));
    keyswitch.setBounds (cur.removeFromTop (28).withWidth (220));
}

void LyricsPage::refresh()
{
    if (! isVisible())
        return;
    if (! isTimerRunning())
        pullTexts();
    error.setText (ui.proc.engine.textError(), juce::dontSendNotification);
    if (ui.snap.cursor != lastCursor || ui.proc.engine.lyricsGeneration() != lastGen)
    {
        lastCursor = ui.snap.cursor;
        lastGen = ui.proc.engine.lyricsGeneration();
        repaint (chipsArea.expanded (4));
    }
}
} // namespace tta
