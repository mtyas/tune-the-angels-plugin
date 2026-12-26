// All editor pages and the header.
#pragma once

#include "Pictures.h"
#include "TuningButton.h"

namespace tta
{
class Page : public juce::Component
{
public:
    explicit Page (Ui& u) : ui (u) {}
    /** ~30 Hz, with ui.snap freshly read. */
    virtual void refresh() {}

protected:
    Ui& ui;
};

// ------------------------------------------------------------------ header + preset browser

class PresetBrowser : public juce::Component, private juce::ListBoxModel, private juce::ChangeListener
{
public:
    explicit PresetBrowser (Ui&);
    ~PresetBrowser() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void resized() override;
    std::function<void()> onClose;

private:
    juce::Rectangle<int> panelArea() const;
    Ui& ui;
    juce::TextEditor search;
    /** The groups on the left: everything, favourites, last used, your own and the categories */
    struct Groups : juce::ListBoxModel
    {
        explicit Groups (PresetBrowser& b) : browser (b) {}
        PresetBrowser& browser;
        std::vector<std::pair<juce::String, juce::String>> rows; // group and what it is called
        int getNumRows() override { return (int) rows.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void selectedRowsChanged (int row) override;
    } groups { *this };
    juce::ListBox groupList, list;
    juce::TextButton random { "Random" }, renameBtn { "Rename..." };
    juce::TextButton close { "Close" }, del { "Delete" }, folder { "Open folder" }, importBtn { "Import..." }, exportBtn { "Export..." };
    std::vector<int> shown;
    std::unique_ptr<juce::FileChooser> chooser;

    void rebuild();
    void updateButtons();
    void askForName();
    bool rebuilding = false;
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int row) override;
    void returnKeyPressed (int row) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebuild(); }
};

/** Vowel / Sing / Speak, always on screen at the right of the tab row. */
class ModeBar : public juce::Component
{
public:
    explicit ModeBar (Ui&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Button : juce::TextButton
    {
        std::function<void (bool popup)> onPress;
        void clicked (const juce::ModifierKeys& m) override { if (onPress) onPress (m.isPopupMenu()); }
    };
    Ui& ui;
    std::array<Button, 3> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

class HeaderBar : public juce::Component, private juce::ChangeListener
{
public:
    explicit HeaderBar (Ui&);
    ~HeaderBar() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    std::function<void()> onBrowse;

private:
    Ui& ui;
    juce::TextButton prev { "<" }, next { ">" }, name, fav { juce::String::fromUTF8 ("\xe2\x98\x85") }, save { "Save" }, menu { "..." };
    juce::TextButton a { "A" }, b { "B" }, undoBtn { "Undo" }, redoBtn { "Redo" };
    juce::TextButton fun { "Fun" }, pro { "Pro" };
    juce::Label cpu;
    std::unique_ptr<juce::ParameterAttachment> expAttachment;
    std::unique_ptr<juce::FileChooser> chooser;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void showSaveDialog();
    void showMenu();
};

// ------------------------------------------------------------------ pages

class StageCanvas; // 2D fallback stage

class StagePage : public Page
{
public:
    explicit StagePage (Ui&);
    ~StagePage() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh() override;
    void visibilityChanged() override;
    void selectAngel (int);

private:
    std::unique_ptr<juce::WebBrowserComponent> web;
    std::unique_ptr<StageCanvas> canvas;
    bool webReady = false, webFailed = false;
    double webStarted = 0;
    juce::TextButton viewAll { "Whole choir" }, xray { "X-ray" }, hudBtn { "Overlay" }, mode3d { "3D" };
    juce::ComboBox quality;
    // the selected angel's voice, beside the stage
    std::array<juce::TextButton, kAngels> names;
    juce::Label angelStatus, chord;
    VoicePad vowelPad, purityPad;
    std::array<std::unique_ptr<Knob>, kAngels * 2> faders; // volume and pan
    int shownAngel = -1;
    double lastSent = 0;
    bool wasStill = false;

    void createWeb();
    void sendConfig();
    void sendState();
    void useCanvas (bool);
    std::optional<juce::WebBrowserComponent::Resource> resource (const juce::String& url);
    std::unique_ptr<juce::ZipFile> zip;
    std::unique_ptr<juce::MemoryInputStream> zipStream;
};

/** One angel in full: the selected singer's page on the Angels tab. */
class AngelCard : public juce::Component
{
public:
    AngelCard (Ui&, int index);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    Ui& ui;
    const int index;
    VoicePad vowelPad, purityPad;
    Knob vowel, breath, purity, grace, vol, pan, detune, octave, female, child;
    RangeStrip range;
    Choice chan;
    std::array<Meter, 4> healths { Meter ("Vowel"), Meter ("Breath"), Meter ("Purity"), Meter ("Grace") };
    TractView tract;
    juce::TextButton menu { "Tuning..." };
    juce::String status;
    juce::Rectangle<int> voiceArea, healthArea, bodyArea, mixArea, rangeArea;
    void setTune (float v, float b, float p, float g);
};

/** A row of the singer list: name, live status, level, On / Mute / Solo. Click to open that singer. */
class AngelTab : public juce::Component
{
public:
    AngelTab (Ui&, int index);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();

private:
    Ui& ui;
    const int index;
    Toggle onBtn, mute, solo;
    juce::String status;
    float level = 0;
    juce::Rectangle<float> levelArea() const;
};

class AngelsPage : public Page
{
public:
    explicit AngelsPage (Ui&);
    void resized() override;
    void refresh() override;

private:
    std::array<std::unique_ptr<AngelTab>, kAngels> tabs;
    std::array<std::unique_ptr<AngelCard>, kAngels> cards;
    int shown = -1;
    void show (int);
};

class LyricsPage : public Page, private juce::TextEditor::Listener, private juce::Timer
{
public:
    explicit LyricsPage (Ui&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::TextEditor lyrics, speech;
    juce::ComboBox lang;
    juce::Label help, error;
    Knob rate;
    Choice advance;
    Toggle keyswitch;
    Knob ksBase;
    std::array<juce::TextButton, 12> jumps; // what each keyswitch does, and a button for it
    juce::Rectangle<int> chipsArea;
    std::vector<std::pair<juce::Rectangle<int>, int>> chips;
    int lastCursor = -2, lastNext = -2, lastBase = -1, lastMode = -1;
    bool lastSwitches = false;
    uint32_t lastGen = 0;
    bool pushing = false;
    void textEditorTextChanged (juce::TextEditor&) override { startTimer (450); }
    void timerCallback() override;
    void pullTexts();
};

class PlayPage : public Page, private juce::ListBoxModel
{
public:
    explicit PlayPage (Ui&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;

private:
    Choice alloc, steal;
    juce::Label allocHelp;
    Toggle legato, fold;
    Knob glide, window, bend, vib, modVib, press, vel, transpose, fine, a4, brilliance;
    Choice quality;
    Toggle multicore;
    Choice mpe, slide;
    Knob mpeBend, slideAmt;
    juce::Label mpeInfo;
    RangeStrip ranges;
    juce::Rectangle<int> allocArea, harmonyArea, exprArea, tuneArea, mpeArea, engineArea, learnArea;
    Choice harmony, harmonyKey, harmonyScale;
    TuningButton tuning;
    juce::ListBox learnList;
    juce::TextButton clearAll { "Forget all" };
    std::vector<MidiLearn::Mapping> maps;
    juce::Label engineInfo;
    int shownAlloc = -1;
    juce::String shownTuning;
    int getNumRows() override { return (int) maps.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked (int, const juce::MouseEvent&) override;
};

class EffectsPage : public Page
{
public:
    explicit EffectsPage (Ui&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;

private:
    Choice building;
    ReverbPicture reverb;
    StagePlan plan;
    TonePicture tone;
    OutputMeter meter;
    Knob mix, shimmer, ensemble, warmth, silk, master, width, festive, backingVol;
    Toggle comp, limiter, bloom, growth, miracles, backing;
    Choice experience;
    juce::Label funHelp;
    juce::Rectangle<int> cathArea, planArea, toneArea, gameArea, bookArea;
    juce::TextButton resetGrimoire { "Forget discoveries" };
    int lastFound = -1;
};

class AboutPage : public Page
{
public:
    explicit AboutPage (Ui&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::HyperlinkButton site { "mtyas.com", juce::URL ("https://mtyas.com") };
    juce::HyperlinkButton kofi { "Support on Ko-fi", juce::URL ("https://ko-fi.com/mtyas") };
    juce::HyperlinkButton github { "Source code on GitHub", juce::URL ("https://github.com/mtyas/tune-the-angels-plugin") };
    juce::HyperlinkButton chimera { "CHIMERA vocal synth", juce::URL ("https://github.com/jamesondh/chimera-vocal-synth") };
    juce::TextEditor credits;
};
} // namespace tta
