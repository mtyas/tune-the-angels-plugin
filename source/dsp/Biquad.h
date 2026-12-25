// Biquad with the exact Web Audio API formulas (so the plugin matches the web app's tone):
// for lowpass/highpass the Q is in dB, for shelves the slope is fixed (S = 1).
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace tta
{
class Biquad
{
public:
    enum class Type { Lowpass, Highpass, Bandpass, Peaking, Lowshelf, Highshelf };

    void set (Type t, double sampleRate, double freq, double q, double gainDb = 0.0) noexcept
    {
        const double nyq = sampleRate * 0.5;
        const double f = std::fmin (std::fmax (freq, 1.0), nyq * 0.999) / sampleRate;
        const double w0 = 2.0 * 3.14159265358979323846 * f;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double A = std::pow (10.0, gainDb / 40.0);
        double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
        switch (t)
        {
            case Type::Lowpass:
            {
                const double alpha = sw / (2.0 * std::pow (10.0, q / 20.0));
                b0 = (1 - cw) * 0.5; b1 = 1 - cw; b2 = b0;
                a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
                break;
            }
            case Type::Highpass:
            {
                const double alpha = sw / (2.0 * std::pow (10.0, q / 20.0));
                b0 = (1 + cw) * 0.5; b1 = -(1 + cw); b2 = b0;
                a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
                break;
            }
            case Type::Bandpass:
            {
                const double alpha = sw / (2.0 * std::fmax (q, 1e-4));
                b0 = alpha; b1 = 0; b2 = -alpha;
                a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
                break;
            }
            case Type::Peaking:
            {
                const double alpha = sw / (2.0 * std::fmax (q, 1e-4));
                b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A;
                a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A;
                break;
            }
            case Type::Lowshelf:
            {
                const double alpha = sw / 2.0 * std::sqrt (2.0);
                const double k = 2.0 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) - (A - 1) * cw + k);
                b1 = 2 * A * ((A - 1) - (A + 1) * cw);
                b2 = A * ((A + 1) - (A - 1) * cw - k);
                a0 = (A + 1) + (A - 1) * cw + k;
                a1 = -2 * ((A - 1) + (A + 1) * cw);
                a2 = (A + 1) + (A - 1) * cw - k;
                break;
            }
            case Type::Highshelf:
            {
                const double alpha = sw / 2.0 * std::sqrt (2.0);
                const double k = 2.0 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) + (A - 1) * cw + k);
                b1 = -2 * A * ((A - 1) + (A + 1) * cw);
                b2 = A * ((A + 1) + (A - 1) * cw - k);
                a0 = (A + 1) - (A - 1) * cw + k;
                a1 = 2 * ((A - 1) - (A + 1) * cw);
                a2 = (A + 1) - (A - 1) * cw - k;
                break;
            }
        }
        B0 = b0 / a0; B1 = b1 / a0; B2 = b2 / a0; A1 = a1 / a0; A2 = a2 / a0;
    }

    float process (float x) noexcept
    {
        const double y = B0 * x + z1;
        z1 = B1 * x - A1 * y + z2;
        z2 = B2 * x - A2 * y;
        return (float) y;
    }

    void process (float* d, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
            d[i] = process (d[i]);
    }

    void reset() noexcept { z1 = z2 = 0; }

    /** The filter's gain at a frequency, in dB (for the tone picture). */
    double gainDbAt (double freq, double sampleRate) const noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * freq / sampleRate;
        const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = B0 + B1 * c1 + B2 * c2, ni = B1 * s1 + B2 * s2, dr = 1 + A1 * c1 + A2 * c2, di = A1 * s1 + A2 * s2;
        return 10.0 * std::log10 (std::fmax (1e-12, (nr * nr + ni * ni) / (dr * dr + di * di)));
    }

    /** Kill denormals and runaway states after silence. */
    void sanitize() noexcept
    {
        if (! std::isfinite (z1) || ! std::isfinite (z2) || std::abs (z1) < 1e-20)
            z1 = z2 = 0;
    }

private:
    double B0 = 1, B1 = 0, B2 = 0, A1 = 0, A2 = 0, z1 = 0, z2 = 0;
};

/** Web Audio DelayNode-style modulated delay line with linear interpolation. */
class ModDelay
{
public:
    void prepare (double sr, double maxSeconds)
    {
        size = 1;
        while (size < (int) (sr * maxSeconds) + 4)
            size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        pos = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); }
    /** Write x, read `delaySamples` behind it. */
    float process (float x, double delaySamples) noexcept
    {
        buf[(size_t) pos] = x;
        double rp = pos - delaySamples;
        while (rp < 0)
            rp += size;
        const int i0 = (int) rp;
        const float fr = (float) (rp - i0);
        const float a = buf[(size_t) (i0 & (size - 1))], b = buf[(size_t) ((i0 + 1) & (size - 1))];
        pos = (pos + 1) & (size - 1);
        return a + (b - a) * fr;
    }
    /** Read without writing (for feedback networks), then write separately. */
    float read (double delaySamples) const noexcept
    {
        double rp = pos - delaySamples;
        while (rp < 0)
            rp += size;
        const int i0 = (int) rp;
        const float fr = (float) (rp - i0);
        const float a = buf[(size_t) (i0 & (size - 1))], b = buf[(size_t) ((i0 + 1) & (size - 1))];
        return a + (b - a) * fr;
    }
    void write (float x) noexcept
    {
        buf[(size_t) pos] = x;
        pos = (pos + 1) & (size - 1);
    }

private:
    std::vector<float> buf;
    int size = 1, pos = 0;
};
} // namespace tta
