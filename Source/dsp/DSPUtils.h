// Gold Opto — Dead Gold Plugins. Shared DSP building blocks (no JUCE).
#pragma once

#include <algorithm>
#include <cmath>

namespace deadgold
{

inline float dbToGain (float db) noexcept { return std::exp (db * 0.11512925464970228f); } // ln(10)/20
inline float gainToDb (float g)  noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

/// Coefficient for a one-pole filter reaching ~63% of a step in `ms` milliseconds.
inline float onePoleCoeff (double ms, double sampleRate) noexcept
{
    if (ms <= 0.0) return 1.0f;
    return (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * sampleRate)));
}

/// One-pole parameter smoother. Snaps exactly onto the target once it is
/// close enough, so values like MIX = 0 or OUTPUT = 0 dB become exact.
struct Smoother
{
    float coeff = 1.0f, current = 0.0f, target = 0.0f;

    void setTime (double ms, double sr) noexcept { coeff = onePoleCoeff (ms, sr); }
    void reset (float v) noexcept               { current = target = v; }
    void setTarget (float v) noexcept           { target = v; }

    float next() noexcept
    {
        if (current != target) // NOLINT exact compare intended
        {
            current += coeff * (target - current);
            if (std::abs (target - current) < 1.0e-6f)
                current = target;
        }
        return current;
    }
};

/// RBJ biquad, transposed direct form II.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    void setHighPass (double freq, double q, double sr) noexcept { design (freq, q, sr, true); }
    void setLowPass  (double freq, double q, double sr) noexcept { design (freq, q, sr, false); }
    void reset() noexcept { z1 = z2 = 0; }
    bool isIdle() const noexcept { return z1 == 0.0f && z2 == 0.0f; } // NOLINT exact
    void snapIfSettled() noexcept { if (std::abs (z1) < 1.0e-9f && std::abs (z2) < 1.0e-9f) z1 = z2 = 0.0f; }

    void setPeak (double freq, double q, double gainDb, double sr) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w0 = omega (freq, sr);
        const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        set (1 + alpha * A, -2 * cw, 1 - alpha * A, 1 + alpha / A, -2 * cw, 1 - alpha / A);
    }
    void setLowShelf (double freq, double gainDb, double sr) noexcept  { shelf (freq, gainDb, sr, false); }
    void setHighShelf (double freq, double gainDb, double sr) noexcept { shelf (freq, gainDb, sr, true); }

    /// Magnitude response in dB at `freq` (used by the GUI).
    double magnitudeDb (double freq, double sr) const noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * freq / sr;
        const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
        const double dr = 1.0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
        return 10.0 * std::log10 ((nr * nr + ni * ni) / std::max (1e-30, dr * dr + di * di));
    }

    float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    static double omega (double freq, double sr) noexcept
    {
        return 2.0 * 3.14159265358979323846 * std::clamp (freq, 10.0, sr * 0.45) / sr;
    }
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        b0 = (float) (nb0 / na0); b1 = (float) (nb1 / na0); b2 = (float) (nb2 / na0);
        a1 = (float) (na1 / na0); a2 = (float) (na2 / na0);
    }
    void shelf (double freq, double gainDb, double sr, bool high) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w0 = omega (freq, sr);
        const double cw = std::cos (w0), alpha = std::sin (w0) / 2.0 * std::sqrt (2.0); // slope S = 1
        const double sA = 2.0 * std::sqrt (A) * alpha;
        if (! high)
            set (A * ((A + 1) - (A - 1) * cw + sA), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - sA),
                 (A + 1) + (A - 1) * cw + sA, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sA);
        else
            set (A * ((A + 1) + (A - 1) * cw + sA), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - sA),
                 (A + 1) - (A - 1) * cw + sA, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - sA);
    }
    void design (double freq, double q, double sr, bool highPass) noexcept
    {
        freq = std::clamp (freq, 10.0, sr * 0.45);
        const double w0 = 2.0 * 3.14159265358979323846 * freq / sr;
        const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        if (highPass)
        {
            b0 = (float) (((1.0 + cw) * 0.5) / a0);
            b1 = (float) (-(1.0 + cw) / a0);
        }
        else
        {
            b0 = (float) (((1.0 - cw) * 0.5) / a0);
            b1 = (float) ((1.0 - cw) / a0);
        }
        b2 = b0;
        a1 = (float) ((-2.0 * cw) / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }
};

/// Soft-knee gain computer. `overDb` = level relative to threshold.
/// Returns positive gain reduction in dB.
inline float softKneeGR (float overDb, float ratio, float kneeDb) noexcept
{
    const float slope = 1.0f - 1.0f / std::max (1.0f, ratio);
    const float half  = 0.5f * kneeDb;
    if (overDb <= -half) return 0.0f;
    if (overDb >=  half) return slope * overDb;
    const float x = overDb + half;
    return slope * x * x / (2.0f * kneeDb);
}

} // namespace deadgold
