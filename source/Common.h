// Shared constants, lock-free helpers and small math used across the plugin.
#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace tta
{
constexpr int kAngels = 4;

enum class Mode { Vowel = 0, Sing, Speak };
enum class AllocMode { ChoirOrder = 0, ChoirSpread, RoundRobin, Sequential, Tessitura, Unison, MidiChannel, KeySplit, Random };
enum class StealMode { Oldest = 0, Newest, Lowest, Highest, Closest, None };
enum class LyricAdvance { PerChord = 0, PerNote, PerAngel };
/** Off: plain MIDI. Auto: MPE once the controller or host sends an MPE Configuration Message. On: always MPE. */
enum class MpeMode { Off = 0, Auto, On };
/** What an MPE note's slide (CC74, the Seaboard's Y axis) does to its angel. */
enum class SlideTarget { Vowel = 0, Brightness, Off };
/** Fun: the web app's game - harmonies swell the cathedral, trigger miracles and festive backing.
    Professional: the choir is a plain instrument; nothing reacts to the harmony by itself. */
enum class Experience { Fun = 0, Professional };

inline double midiToHz (double midi, double a4 = 440.0) noexcept { return a4 * std::pow (2.0, (midi - 69.0) / 12.0); }
inline double hzToMidi (double hz, double a4 = 440.0) noexcept { return hz > 0.0 ? 69.0 + 12.0 * std::log2 (hz / a4) : 0.0; }
template <typename T> constexpr T clampv (T v, T lo, T hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }
inline float dbToGain (float db) noexcept { return std::pow (10.0f, db / 20.0f); }

/** Single-producer single-consumer queue of trivially copyable items. Wait-free on both ends. */
template <typename T, size_t N>
class SpscQueue
{
    static_assert ((N & (N - 1)) == 0, "N must be a power of two");
    static_assert (std::is_trivially_copyable_v<T>);

public:
    bool push (const T& v) noexcept
    {
        const auto w = write.load (std::memory_order_relaxed);
        if (w - read.load (std::memory_order_acquire) >= N)
            return false;
        items[w & (N - 1)] = v;
        write.store (w + 1, std::memory_order_release);
        return true;
    }

    bool pop (T& v) noexcept
    {
        const auto r = read.load (std::memory_order_relaxed);
        if (r == write.load (std::memory_order_acquire))
            return false;
        v = items[r & (N - 1)];
        read.store (r + 1, std::memory_order_release);
        return true;
    }

    bool empty() const noexcept { return read.load (std::memory_order_acquire) == write.load (std::memory_order_acquire); }

private:
    std::array<T, N> items {};
    alignas (64) std::atomic<size_t> write { 0 };
    alignas (64) std::atomic<size_t> read { 0 };
};

/** One writer publishes a POD snapshot, any number of readers copy it consistently. */
template <typename T>
class Seqlock
{
    static_assert (std::is_trivially_copyable_v<T>);

public:
    void store (const T& v) noexcept
    {
        const auto s = seq.load (std::memory_order_relaxed);
        seq.store (s + 1, std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_release);
        std::memcpy (&data, &v, sizeof (T));
        std::atomic_thread_fence (std::memory_order_release);
        seq.store (s + 2, std::memory_order_release);
    }

    bool load (T& out) const noexcept
    {
        for (int tries = 0; tries < 64; ++tries)
        {
            const auto s0 = seq.load (std::memory_order_acquire);
            if (s0 & 1u)
                continue;
            std::memcpy (&out, &data, sizeof (T));
            std::atomic_thread_fence (std::memory_order_acquire);
            if (seq.load (std::memory_order_relaxed) == s0)
                return s0 != 0;
        }
        return false;
    }

private:
    std::atomic<uint32_t> seq { 0 };
    T data {};
};

/** One-pole smoother for control values on the audio thread. */
struct Smoothed
{
    float value = 0.0f, target = 0.0f, coef = 0.0f;
    void prepare (double sampleRate, double tauSeconds) noexcept { coef = (float) std::exp (-1.0 / (sampleRate * tauSeconds)); }
    void reset (float v) noexcept { value = target = v; }
    float next() noexcept { return value = target + (value - target) * coef; }
    /** Advance n samples at once (block-rate update). */
    float skip (int n) noexcept
    {
        value = target + (value - target) * std::pow (coef, (float) n);
        return value;
    }
};
} // namespace tta
