// Pictures you can take hold of: each one draws what the engine really does with its settings, moves with the
// choir, and is dragged to change them. Shift: fine. Double-click: default. Right-click: MIDI learn and reset.
#pragma once

#include "Widgets.h"

namespace tta
{
class Picture : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Picture (Ui& u) : ui (u) {}
    /** About 30 times a second while its page shows: repaints only when something drawn has changed. */
    void refresh();

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

protected:
    /** Everything the picture depends on; `now` is filled and compared with the last time. */
    virtual void collect (std::vector<float>& now) = 0;
    /** The parameters under this point (one or two), which a drag from here moves. */
    virtual juce::StringArray grab (juce::Point<float>, bool pressed) = 0;
    /** The pointer moved by this much (already slowed down by Shift) since it was pressed. */
    virtual void dragged (juce::Point<float> total) = 0;
    /** The press has begun, and its undo step with it. */
    virtual void pressed() {}

    float plain (const juce::String& id) const;
    float norm (const juce::String& id) const;
    void setPlain (const juce::String& id, float);
    void setNorm (const juce::String& id, float);
    bool isHeld() const { return ! held.isEmpty(); }

    Ui& ui;
    juce::StringArray held;

private:
    std::vector<float> shown, now;
    juce::Point<float> last, total;
};

/** Two voice settings on one map. The lit area is where the voice is healthy. */
class VoicePad : public Picture
{
public:
    struct Axis
    {
        const char* id;
        const char* name;
        float low, high, falloff; // healthy between low and high; the health reaches zero this far outside (tuning.rs)
        const char* lowWord;
        const char* highWord;
    };
    static Axis vowel() { return { pid::vowel, "Vowel", 0.17f, 0.90f, 0.11f, "nasal", "grimace" }; }
    static Axis breath() { return { pid::breath, "Breath", 0.38f, 0.85f, 0.20f, "gasping", "over-blown" }; }
    static Axis purity() { return { pid::purity, "Purity", 0.38f, 0.87f, 0.20f, "raspy", "pinched" }; }
    static Axis grace() { return { pid::grace, "Grace", 0.38f, 0.96f, 0.22f, "wobbly", "rigid" }; }

    VoicePad (Ui&, Axis across, Axis up);
    void setAngel (int);
    void paint (juce::Graphics&) override;
    void resized() override { map = {}; }

private:
    Axis across, up;
    const bool isVowel;
    int angel = 0;
    juce::Image map;
    juce::Point<float> start;
    juce::Rectangle<float> area() const;
    juce::Point<float> toPoint (float x, float y) const;
    juce::String id (const Axis& a) const { return angelParam (angel, a.id); }
    void collect (std::vector<float>&) override;
    juce::StringArray grab (juce::Point<float>, bool) override;
    void pressed() override { dragged ({}); } // the dot jumps to the pointer
    void dragged (juce::Point<float>) override;
};

/** The keys each angel takes, on a piano: drag the ends, or the middle to move the whole range. */
class RangeStrip : public Picture
{
public:
    /** angel -1: all four, one row each. */
    RangeStrip (Ui&, int angel);
    void setAngel (int);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    enum Part { None, Low, High, Both };
    int only;
    int row = -1;
    Part part = None;
    int startLow = 0, startHigh = 0;
    int rows() const { return only < 0 ? kAngels : 1; }
    int angelOf (int r) const { return only < 0 ? r : only; }
    juce::Rectangle<float> keys() const;
    juce::Rectangle<float> bar (int r) const;
    float xOf (float note) const;
    Part partAt (juce::Point<float>, int& r) const;
    void collect (std::vector<float>&) override;
    juce::StringArray grab (juce::Point<float>, bool) override;
    void dragged (juce::Point<float>) override;
};

/** The choir seen from above: left and right is the pan, further forward is louder. */
class StagePlan : public Picture
{
public:
    explicit StagePlan (Ui&);
    void paint (juce::Graphics&) override;

private:
    int angel = -1;
    juce::Point<float> start;
    juce::Rectangle<float> area() const;
    juce::Point<float> place (int a) const;
    void collect (std::vector<float>&) override;
    juce::StringArray grab (juce::Point<float>, bool) override;
    void dragged (juce::Point<float>) override;
};

/** The cathedral's echo over time. Left and right: a smaller or larger building. Up and down: how much of it. */
class ReverbPicture : public Picture
{
public:
    explicit ReverbPicture (Ui&);
    void paint (juce::Graphics&) override;

private:
    float startX = 0, startMix = 0, glow = 0;
    juce::Rectangle<float> area() const;
    float xOf (double seconds) const;
    double secondsAt (float x) const;
    float yOf (double wet) const;
    void collect (std::vector<float>&) override;
    juce::StringArray grab (juce::Point<float>, bool) override;
    void dragged (juce::Point<float>) override;
};

/** The master tone: Warmth lifts the low end, Silk the air. */
class TonePicture : public Picture
{
public:
    explicit TonePicture (Ui&);
    void paint (juce::Graphics&) override;

private:
    float startDb = 0;
    juce::Rectangle<float> area() const;
    float xOf (double hz) const;
    float yOf (double db) const;
    double curveAt (double hz) const;
    void collect (std::vector<float>&) override;
    juce::StringArray grab (juce::Point<float>, bool) override;
    void dragged (juce::Point<float>) override;
};

/** What leaves the plugin, and how much the glue compressor holds back. */
class OutputMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit OutputMeter (Ui& u) : ui (u) { setTooltip ("Output level, and how much the glue compressor is holding back"); }
    void refresh();
    void paint (juce::Graphics&) override;

private:
    Ui& ui;
    float left = -90, right = -90, reduction = 0;
};
} // namespace tta
