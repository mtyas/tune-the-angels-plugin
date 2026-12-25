#include "PluginEditor.h"

using namespace tta;

TuneTheAngelsEditor::TuneTheAngelsEditor (TuneTheAngelsProcessor& p)
    : AudioProcessorEditor (p), proc (p), ui (p), header (ui), modeBar (ui), keyboard (ui, p.keyboardState)
{
    setLookAndFeel (&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf); // popups and alert windows

    ui.selected = (int) proc.uiState.getProperty ("selected", 0);
    ui.selectAngel = [this] (int i) {
        ui.selected = juce::jlimit (0, kAngels - 1, i);
        proc.uiState.setProperty ("selected", ui.selected, nullptr);
        if (stage != nullptr)
            stage->selectAngel (ui.selected);
        repaint();
        tabs.repaint();
    };

    auto add = [this] (const juce::String& name, Page* page) {
        pages.push_back (page);
        tabs.addTab (name, Colours::bg, page, true);
    };
    stage = new StagePage (ui);
    add ("Stage", stage);
    add ("Angels", new AngelsPage (ui));
    add ("Lyrics & Speech", new LyricsPage (ui));
    add ("Play & MIDI", new PlayPage (ui));
    add ("Effects", new EffectsPage (ui));
    add ("About", new AboutPage (ui));
    tabs.setTabBarDepth (34);
    tabs.setOutline (0);
    tabs.setCurrentTabIndex (juce::jlimit (0, (int) pages.size() - 1, (int) proc.uiState.getProperty ("page", 0)));

    header.onBrowse = [this] { showBrowser (browser == nullptr); };
    addAndMakeVisible (content);
    content.addAndMakeVisible (header);
    content.addAndMakeVisible (tabs);
    content.addAndMakeVisible (modeBar); // over the empty right-hand end of the tab row

    keyboard.setWantsKeyboardFocus (false);
    content.addAndMakeVisible (keyboard);

    const int lastWidth = (int) proc.uiState.getProperty ("w", 1280), lastHeight = (int) proc.uiState.getProperty ("h", 820); // setResizeLimits calls resized(), which stores the smallest size
    setResizable (true, true);
    setResizeLimits (980, 640, 2600, 1700);
    if (auto* c = getConstrainer())
        c->setMinimumOnscreenAmounts (60, 60, 60, 60);
    setSize (lastWidth, lastHeight);
    setWantsKeyboardFocus (true);
    startTimerHz (30);
}

TuneTheAngelsEditor::~TuneTheAngelsEditor()
{
    stopTimer();
    browser.reset();
    tabs.clearTabs();
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void TuneTheAngelsEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::bg);
}

void TuneTheAngelsEditor::resized()
{
    const float scale = juce::jlimit (0.86f, 2.2f, juce::jmin ((float) getWidth() / 1280.0f, (float) getHeight() / 820.0f));
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, (int) std::ceil ((float) getWidth() / scale), (int) std::ceil ((float) getHeight() / scale));
    auto r = content.getLocalBounds();
    header.setBounds (r.removeFromTop (52));
    keyboard.setBounds (r.removeFromBottom (juce::jlimit (60, 96, r.getHeight() / 10)));
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 52.0f); // the full 88 keys (52 white) fill the width
    keyboard.setLowestVisibleKey (21);
    tabs.setBounds (r);
    modeBar.setBounds (r.removeFromTop (34).removeFromRight (290).withTrimmedRight (10));
    if (browser != nullptr)
        browser->setBounds (content.getLocalBounds().withTrimmedTop (52));
    proc.uiState.setProperty ("w", getWidth(), nullptr);
    proc.uiState.setProperty ("h", getHeight(), nullptr);
}

void TuneTheAngelsEditor::showBrowser (bool show)
{
    if (! show)
    {
        browser.reset();
        return;
    }
    browser = std::make_unique<PresetBrowser> (ui);
    browser->onClose = [this] { juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<TuneTheAngelsEditor> (this)] {
                                    if (sp != nullptr)
                                        sp->showBrowser (false);
                                }); };
    content.addAndMakeVisible (*browser);
    resized();
}

bool TuneTheAngelsEditor::keyPressed (const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();
    if (mods.isCommandDown() && k.getKeyCode() == 'Z')
    {
        mods.isShiftDown() ? proc.undo.redo() : proc.undoLastChange();
        return true;
    }
    if (mods.isCommandDown() && k.getKeyCode() == 'Y')
    {
        proc.undo.redo();
        return true;
    }
    if (k == juce::KeyPress::escapeKey && browser != nullptr)
    {
        showBrowser (false);
        return true;
    }
    return false;
}

void TuneTheAngelsEditor::timerCallback()
{
    proc.engine.readSnapshot (ui.snap);
    header.refresh();
    keyboard.update();
    const int cur = tabs.getCurrentTabIndex();
    if ((int) proc.uiState.getProperty ("page", 0) != cur)
        proc.uiState.setProperty ("page", cur, nullptr);
    for (int i = 0; i < (int) pages.size(); ++i)
        if (i == cur || pages[(size_t) i] == stage) // the stage keeps its web view fed
            pages[(size_t) i]->refresh();

    // while MIDI learn waits, the target control blinks (Knob paints its own learn ring)
    const bool learning = proc.midiLearn.learningParam().isNotEmpty();
    if (learning || wasLearning)
        tabs.getCurrentContentComponent()->repaint();
    wasLearning = learning;
}
