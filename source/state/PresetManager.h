// Presets: factory (built in) and user (.ttapreset XML files in the user's documents), with
// categories, search, favourites, A/B comparison and undoable loading.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace tta
{
struct PresetInfo
{
    juce::String name, category, author, comment;
    bool factory = true;
    juce::File file;           // user presets
    juce::String resourceName; // factory presets (BinaryData)
    juce::String key() const { return (factory ? "factory:" : "user:") + name; }
};

class PresetManager : public juce::ChangeBroadcaster
{
public:
    PresetManager (juce::AudioProcessorValueTreeState&, juce::UndoManager&);

    static juce::File userFolder();
    static const juce::StringArray& categories();

    void rescan();
    const std::vector<PresetInfo>& presets() const noexcept { return list; }
    int currentIndex() const noexcept { return current; }
    juce::String currentName() const;
    bool isDirty() const noexcept { return dirty; }
    void markDirty();

    bool load (int index);
    void loadNext() { step (1); }
    void loadPrevious() { step (-1); }
    /** Program change: the n-th factory preset. */
    bool loadProgram (int program);
    void initialise();

    bool save (const juce::String& name, const juce::String& category, const juce::String& author, const juce::String& comment);
    bool remove (int index);
    bool rename (int index, const juce::String& newName);
    bool importFile (const juce::File&);
    bool exportCurrent (const juce::File&) const;

    bool isFavourite (const PresetInfo&) const;
    void toggleFavourite (const PresetInfo&);

    // What the browser shows. The previous, next and random buttons stay within it
    static constexpr const char *everything = "", *favouriteOnes = "*favourites", *lastUsed = "*last", *ownOnes = "*own";
    bool isIn (const PresetInfo&, const juce::String& group) const;
    std::vector<int> listed (const juce::String& group) const; // the last used ones in that order
    const juce::String& group() const noexcept { return shownGroup; }
    void setGroup (const juce::String& g) { shownGroup = g; }
    bool loadRandom();

    // A/B
    void storeAB (bool slotB);
    void recallAB (bool slotB);
    bool activeSlotB() const noexcept { return slotIsB; }
    void swapAB();

    /** The sound-defining part of the state: parameters + texts (no MIDI learn, no UI). */
    juce::ValueTree captureSound() const;
    void applySound (const juce::ValueTree& sound, const juce::String& undoName);

    /** Remember what is loaded across sessions. */
    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::UndoManager& undo;
    std::vector<PresetInfo> list;
    int current = -1;
    juce::String currentKey;
    bool dirty = false;
    juce::StringArray favourites, recent;
    juce::String shownGroup;
    juce::ValueTree slotA, slotB;
    bool slotIsB = false;
    bool applying = false;

    void step (int delta);
    juce::ValueTree readPreset (const PresetInfo&) const;
    void loadFavourites();
    void saveFavourites() const;
};
} // namespace tta
