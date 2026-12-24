// Letter-to-sound rules for the languages the voice core has none for: church Latin, Italian,
// German and Spanish. They turn lyrics into the core's own /ipa/ syllables, one per note.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace tta::phonetics
{
enum class Tongue { Latin, Italian, German, Spanish };

/** One syllable: where it is in the user's text (bytes) and in the transcription. */
struct Piece
{
    uint32_t start = 0, end = 0, outStart = 0;
    std::string text, ipa;
    bool wordEnd = true;
};

struct Transcription
{
    std::string text; // what the core reads: "/ˈ.../" syllables, melismas and the user's own /ipa/ as they were
    std::vector<Piece> pieces;
};

/** Words split by the user keep one note per part ("glo-ri-a"); others are split into syllables here. */
Transcription transcribe (const std::string& utf8, Tongue);
} // namespace tta::phonetics
