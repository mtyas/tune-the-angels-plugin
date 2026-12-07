#pragma once

#include "PluginProcessor.h"
#include "ui/Pages.h"

class TuneTheAngelsEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TuneTheAngelsEditor (TuneTheAngelsProcessor&);
    ~TuneTheAngelsEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    TuneTheAngelsProcessor& proc;
    tta::TtaLookAndFeel lnf;
    tta::Ui ui;
    juce::TooltipWindow tooltips { this, 600 };

    tta::HeaderBar header;
    tta::ModeBar modeBar;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    tta::StagePage* stage = nullptr;
    std::vector<tta::Page*> pages;
    tta::ChoirKeyboard keyboard;
    std::unique_ptr<tta::PresetBrowser> browser;
    bool wasLearning = false;

    void timerCallback() override;
    void showBrowser (bool);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TuneTheAngelsEditor)
};
