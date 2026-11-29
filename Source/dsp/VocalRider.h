// Gold Opto — Dead Gold Plugins. Vocal Rider (no JUCE).
//
// Automatic fader rider: measures the loudness of the incoming signal and
// moves a virtual fader so it sits at TARGET, never moving more than ±RANGE dB.
// The fader holds still (so pauses, breaths and room noise never get pumped up)
// when the signal is below -50 dBFS, more than RANGE+10 dB under the target,
// or when a note is decaying (fast level 9 dB under the slower level).
// Zero latency (feed-forward).
#pragma once

#include "DSPUtils.h"

namespace deadgold
{

class VocalRider
{
public:
    static constexpr float kGateDb       = -50.0f;
    static constexpr int   kControlEvery = 16;

    struct Settings
    {
        bool  on       = true;
        float targetDb = -18.0f; // -40 .. -6 dBFS RMS
        float rangeDb  = 6.0f;   // 0 .. 12
        float speed    = 50.0f;  // 0 (slow, ~2 s) .. 100 (fast, ~50 ms)
    };

    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        detHp.setHighPass (100.0, 0.7071, sr);           // ignore rumble / plosive energy
        msCoeff   = onePoleCoeff (60.0, sr);             // ~60 ms loudness window
        slowCoeff = onePoleCoeff (400.0, sr / kControlEvery);
        gainCoeff = onePoleCoeff (5.0, sr);              // de-zipper the applied gain
        enable.setTime (30.0, sr);
        reset();
    }

    void reset() noexcept
    {
        detHp.reset();
        ms = 0.0f; rideDb = 0.0f; levelDb = -100.0f; slowDb = -100.0f; gainLin = 1.0f; counter = 0; gated = true;
        enable.reset (settings.on ? 1.0f : 0.0f);
    }

    void set (const Settings& s) noexcept
    {
        settings = s;
        enable.setTarget (s.on ? 1.0f : 0.0f);
    }

    /// Feed one mono detector sample, returns the linear gain to apply now.
    float next (float monoIn) noexcept
    {
        const float h = detHp.process (monoIn);
        ms += msCoeff * (h * h - ms);
        if (ms < 1.0e-14f) ms = 0.0f;

        if (++counter >= kControlEvery)
        {
            counter = 0;
            levelDb = 10.0f * std::log10 (ms + 1.0e-12f) + 3.0103f; // sine-referenced RMS
            const float range = std::clamp (settings.rangeDb, 0.0f, 12.0f);
            slowDb += slowCoeff * (std::max (levelDb, -100.0f) - slowDb);
            if (levelDb > slowDb) slowDb = levelDb;      // slow level follows rises instantly
            gated = levelDb <= std::max (kGateDb, settings.targetDb - range - 10.0f)
                 || levelDb < slowDb - 9.0f;             // note is decaying
            if (! gated)
            {
                const float desired = std::clamp (settings.targetDb - levelDb, -range, range);
                const double tauMs  = 2000.0 + (50.0 - 2000.0) * std::clamp (settings.speed, 0.0f, 100.0f) * 0.01;
                const float  c      = onePoleCoeff (tauMs, sr / kControlEvery);
                rideDb += c * (desired - rideDb);
            }
            // keep inside a range that was just reduced
            rideDb = std::clamp (rideDb, -range, range);
        }

        const float en     = enable.next();
        const float target = (en <= 0.0f) ? 1.0f : dbToGain (rideDb * en);
        gainLin += gainCoeff * (target - gainLin);
        if (en <= 0.0f && std::abs (gainLin - 1.0f) < 1.0e-6f) gainLin = 1.0f;
        return gainLin;
    }

    float getRideDb() const noexcept    { return gainToDb (gainLin); }
    float getInputDb() const noexcept   { return levelDb; }
    bool  isGated() const noexcept      { return gated; }

private:
    Settings settings;
    double sr = 44100.0;
    Biquad detHp;
    Smoother enable;
    float ms = 0, msCoeff = 1, slowCoeff = 1, gainCoeff = 1, gainLin = 1, rideDb = 0, levelDb = -100, slowDb = -100;
    bool  gated = true;
    int counter = 0;
};

} // namespace deadgold
