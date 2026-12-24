// Lyrics and speech: built on the message thread from the text the user types, handed to the
// audio thread as immutable packs, and freed back on the message thread.
#pragma once

#include <juce_core/juce_core.h>
#include <tta_core.h>
#include "../Common.h"
#include "SongFollower.h"

namespace tta
{
struct LyricsPack
{
    TtaLyrics* lyrics = nullptr;
    uint32_t count = 0;
    std::vector<uint8_t> melisma;
    std::vector<uint32_t> lineStarts; // first syllable index of each line
    std::vector<SongCue> cues;        // "[9]": what follows starts at bar 9
    ~LyricsPack()
    {
        if (lyrics != nullptr)
            tta_lyrics_free (lyrics);
    }
    int lineOf (int syllable) const noexcept
    {
        int l = 0;
        for (size_t i = 0; i < lineStarts.size(); ++i)
            if ((int) lineStarts[i] <= syllable)
                l = (int) i;
        return l;
    }
};

struct SpeechPack
{
    std::array<TtaSpeech*, kAngels> speech {};
    uint32_t lines = 0;
    std::vector<SongCue> cues;
    ~SpeechPack()
    {
        for (auto* s : speech)
            if (s != nullptr)
                tta_speech_free (s);
    }
};

/** What the UI shows for each syllable. */
struct SyllableView
{
    int line, start, end;
    bool melisma, wordEnd;
    juce::String text, ipa;
};

namespace TextDefaults
{
    juce::String lyrics();
    juce::String speech();
} // namespace TextDefaults

/** Loads the CMU pronouncing dictionary once per process, on a background thread.
    Each engine holds a reference: the loader thread is stopped when the last engine goes away,
    never from a static destructor (joining a thread during DLL unload deadlocks on Windows). */
class Dictionary
{
public:
    static void retain();  // message thread; starts loading if needed
    static void release(); // message thread; stops an unfinished load when nobody needs it
    static bool ready();
};

std::unique_ptr<LyricsPack> buildLyrics (const juce::String& text, int lang, std::vector<SyllableView>* view);
std::unique_ptr<SpeechPack> buildSpeech (const juce::String& text, int lang, double rate, const std::array<float, kAngels>& female,
                                         const std::array<float, kAngels>& child);

/** Language codes shared with the core. */
const juce::StringArray& languageNames();
} // namespace tta
