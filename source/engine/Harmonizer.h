// Finds the other parts for a melody played with one finger. Pure logic, real-time safe.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace tta
{
enum class HarmonyStyle { Off = 0, Octave, Thirds, Sixths, Organum, Close, Hymn };

struct HarmonySettings
{
    HarmonyStyle style = HarmonyStyle::Off;
    int key = 0;   // 0 = C
    int scale = 0; // major, minor, harmonic minor, Dorian, Mixolydian
};

class Harmonizer
{
public:
    static constexpr int kParts = 3;

    /** Writes up to three notes below the melody and returns how many. */
    static int parts (int melody, const HarmonySettings& s, std::array<int, kParts>& out) noexcept
    {
        int n = 0;
        auto add = [&] (int note) {
            if (note >= 0 && note < melody && std::find (out.begin(), out.begin() + n, note) == out.begin() + n)
                out[(size_t) n++] = note;
        };
        const auto& scale = scales()[(size_t) std::clamp (s.scale, 0, 4)];
        const int rel = melody - s.key + 120; // never negative
        int degree = 0;
        while (degree < 6 && scale[(size_t) degree + 1] <= rel % 12)
            ++degree; // a note outside the scale takes the harmony of the one below it
        const int index = rel / 12 * 7 + degree;
        auto note = [&] (int i) { return i / 7 * 12 + scale[(size_t) (i % 7)] + s.key - 120; };

        switch (s.style)
        {
            case HarmonyStyle::Octave: add (melody - 12); break;
            case HarmonyStyle::Thirds: add (note (index - 2)); break;
            case HarmonyStyle::Sixths: add (note (index - 5)); break;
            case HarmonyStyle::Organum: add (note (index - 3)); add (melody - 12); break;
            case HarmonyStyle::Close: add (note (index - 2)); add (note (index - 4)); break;
            case HarmonyStyle::Hymn:
            {
                static constexpr std::array<int, 7> roots { 0, 4, 0, 3, 0, 3, 4 }; // I V I IV I IV V
                const int root = roots[(size_t) degree];
                auto inChord = [root] (int i) { const int d = ((i - root) % 7 + 7) % 7; return d == 0 || d == 2 || d == 4; };
                int i = index - 1;
                while (! inChord (i)) --i;
                if (melody - note (i) < 2) // a chromatic note right above a chord note
                    do --i; while (! inChord (i));
                add (note (i));
                do --i; while (! inChord (i));
                const int tenor = note (i);
                add (tenor);
                // the root in the bass, no higher than G3
                int bass = i - 1;
                while (((bass - root) % 7 + 7) % 7 != 0 || (note (bass) > 55 && bass > 7)) --bass;
                add (note (bass));
                break;
            }
            case HarmonyStyle::Off: break;
        }
        return n;
    }

private:
    static const std::array<std::array<int, 7>, 5>& scales() noexcept
    {
        static constexpr std::array<std::array<int, 7>, 5> s { { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 },
                                                                { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 4, 5, 7, 9, 10 } } };
        return s;
    }
};
} // namespace tta
