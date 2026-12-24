// Keeps the words with the song: "[9]" or "[9.3]" in the lyrics means that what follows starts at
// bar 9 (beat 3). While the host plays, the lyric cursor goes there by itself, wherever playback starts.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace tta
{
struct SongCue
{
    int bar = 1, beat = 1, sixteenth = 1; // counted from 1, as hosts show them
    int item = 0;                         // syllable or spoken line
    uint32_t byte = 0;                    // where it was in the text
};

/** Takes the cues out of the text, leaving spaces so that every other position stays the same. */
inline std::vector<SongCue> extractCues (std::string& text)
{
    std::vector<SongCue> cues;
    for (size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] != '[')
            continue;
        int numbers[3] { 0, 1, 1 }, n = 0, digits = 0;
        size_t k = i + 1;
        bool good = true;
        for (; k < text.size() && text[k] != ']'; ++k)
        {
            if (text[k] >= '0' && text[k] <= '9' && digits < 4)
            {
                numbers[n] = (digits++ == 0 ? 0 : numbers[n] * 10) + (text[k] - '0');
                continue;
            }
            good = text[k] == '.' && digits > 0 && n < 2;
            if (! good)
                break;
            ++n;
            digits = 0;
        }
        if (! good || digits == 0 || k >= text.size() || numbers[0] < 1 || numbers[1] < 1 || numbers[2] < 1)
            continue;
        cues.push_back ({ numbers[0], numbers[1], numbers[2], 0, (uint32_t) i });
        std::fill (text.begin() + (std::ptrdiff_t) i, text.begin() + (std::ptrdiff_t) k + 1, ' ');
        i = k;
    }
    return cues;
}

inline void sortCues (std::vector<SongCue>& cues)
{
    std::stable_sort (cues.begin(), cues.end(), [] (const SongCue& a, const SongCue& b) {
        return a.bar != b.bar ? a.bar < b.bar : a.beat != b.beat ? a.beat < b.beat : a.sixteenth < b.sixteenth;
    });
}

struct SongPosition
{
    bool playing = false;
    double bars = 0;            // from the start of the song: 8.5 is the middle of bar 9
    double barsPerSample = 0;
    double beatsPerBar = 4, sixteenthsPerBar = 16;
};

/** Audio thread. */
class SongFollower
{
public:
    /** The start of a block. Returns the item to go to after the host started or jumped, or -1. */
    int begin (const std::vector<SongCue>* newCues, const SongPosition& p, int numSamples) noexcept
    {
        const bool sameText = newCues == cues;
        cues = newCues;
        now = p;
        if (! p.playing || p.barsPerSample <= 0 || cues == nullptr || cues->empty())
        {
            following = false;
            return -1;
        }
        const bool jumped = ! following || ! sameText || std::abs (p.bars - expected) > 0.02;
        following = true;
        expected = p.bars + numSamples * p.barsPerSample;
        if (! jumped)
            return -1;
        next = 0;
        while (next < cues->size() && place ((*cues)[next]) <= p.bars + early() + 1e-9)
            ++next;
        return next > 0 ? (*cues)[next - 1].item : 0;
    }

    /** Before the event at this sample. A note played just ahead of the bar already gets the bar's words. */
    int at (int sample, bool isNote) noexcept
    {
        int item = -1;
        if (following)
            for (; next < cues->size() && place ((*cues)[next]) <= now.bars + sample * now.barsPerSample + (isNote ? early() : 0.0) + 1e-9; ++next)
                item = (*cues)[next].item;
        return item;
    }

    void setSampleRate (double rate) noexcept { earlySamples = 0.06 * rate; }

private:
    double place (const SongCue& c) const noexcept
    {
        return c.bar - 1 + std::min (0.999, (c.beat - 1) / now.beatsPerBar + (c.sixteenth - 1) / now.sixteenthsPerBar);
    }
    double early() const noexcept { return earlySamples * now.barsPerSample; }

    const std::vector<SongCue>* cues = nullptr;
    SongPosition now;
    size_t next = 0;
    bool following = false;
    double expected = 0, earlySamples = 2880;
};
} // namespace tta
