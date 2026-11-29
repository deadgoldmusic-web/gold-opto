// Gold Opto — Dead Gold Plugins. AI Multiband: adaptive 4-band compressor (no JUCE).
//
// "AI" here = an adaptive analysis engine (not a trained neural network):
// every band continuously listens to its own loudness, crest factor (how
// peaky it is) and its share of the overall tonal balance, then sets its own
//   - threshold      (relative to that band's learned typical peak level)
//   - ratio          (1:1 .. 5:1; peakier material gets more control)
//   - attack/release (per-band defaults, slowed down for transient material)
//   - auto makeup    (gives back part of the average reduction)
//   - tonal balance  (gently steers bands toward a vocal-friendly balance, ±6 dB)
// AMOUNT scales all of this from 0 (transparent) to 100. The user's band
// LEVEL knobs sit on top.
//
// Zero-latency hybrid design:
//   DETECTION  — clean Linkwitz-Riley 24 dB/oct band split (Low | Low-Mid |
//                High-Mid | High), stereo-linked, so each band only reacts to
//                its own frequencies.
//   APPLICATION — a minimum-phase dynamic EQ (low shelf, two bells, high shelf)
//                at the same crossovers. At 0 dB every section is mathematically
//                the identity, so when nothing is happening the output IS the
//                input (bit for bit): no phase shift, no latency.
#pragma once

#include "DSPUtils.h"

namespace deadgold
{

class AIMultiband
{
public:
    static constexpr int kBands = 4;
    static constexpr int kControlEvery = 32;
    static constexpr float kGateDb = -60.0f;

    struct Settings
    {
        bool  on = true;
        float amount = 50.0f;                    // 0..100
        float bandLevelDb[kBands] { 0, 0, 0, 0 };// -12..+12 user trims
        float xoverHz[kBands - 1] { 120.0f, 1000.0f, 5000.0f };
    };

    struct BandMeter
    {
        float grDb = 0;     // current gain reduction (positive)
        float aiGainDb = 0; // AI makeup + tonal balance
        float levelDb = -100;
        float thresholdDb = 0;
        float ratio = 1;
    };

    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        const double ctrl = sr / kControlEvery;
        msCoeff     = onePoleCoeff (300.0, sr);
        peakRelease = (float) std::exp (-1.0 / (0.3 * sr));
        cLearn      = onePoleCoeff (3000.0, ctrl);
        cLearnFast  = onePoleCoeff (350.0, ctrl);
        cCrest      = onePoleCoeff (1000.0, ctrl);
        cAvgGr      = onePoleCoeff (1500.0, ctrl);
        cCorr       = onePoleCoeff (2000.0, ctrl);
        cXover      = onePoleCoeff (40.0, ctrl);
        enable.setTime (30.0, sr);
        for (int i = 0; i < kBands - 1; ++i) fc[i] = settings.xoverHz[i];
        updateFilters();
        reset();
    }

    void reset() noexcept
    {
        for (auto& ch : det) for (auto& f : ch) f.reset();
        for (auto& ch : eq) for (auto& f : ch) f.reset();
        for (auto& b : band) b = Band{};
        msAll = 0; longAllDb = -24.0f; learnSeconds = 0; counter = 0;
        enable.reset (settings.on ? 1.0f : 0.0f);
        updateEq(); // band gains are back at 0 dB: EQ must be the identity again
    }

    void set (const Settings& s) noexcept
    {
        settings = s;
        enable.setTarget (s.on ? 1.0f : 0.0f);
    }

    void process (float& l, float& r, bool stereo) noexcept
    {
        float bl[kBands], br[kBands];
        splitBands (0, l, bl);
        if (stereo) splitBands (1, r, br);
        else        for (int b = 0; b < kBands; ++b) br[b] = bl[b];
        if (! stereo) r = l;

        for (int b = 0; b < kBands; ++b)
        {
            auto& s = band[b];
            const float d = std::max (std::abs (bl[b]), std::abs (br[b]));
            s.env += (d > s.env ? s.atk : s.rel) * (d - s.env);
            s.peak = std::max (d, s.peak * peakRelease);
            s.ms  += msCoeff * (d * d - s.ms);
            if (s.ms < 1.0e-14f) s.ms = 0.0f;
            if (s.env < 1.0e-12f) s.env = 0.0f;
        }
        const float in2 = stereo ? std::max (l * l, r * r) : l * l;
        msAll += msCoeff * (in2 - msAll);
        if (msAll < 1.0e-14f) msAll = 0.0f;

        if (++counter >= kControlEvery) { counter = 0; control(); }

        float yl = l, yr = r;
        for (int b = 0; b < kBands; ++b)
        {
            // A section at exactly 0 dB is the identity. Once its memory has
            // settled to zero it is skipped, so the idle engine is bit-exact on
            // every CPU/compiler (FMA contraction on ARM would otherwise leave
            // ~1e-5 residue).
            const bool unity = band[b].appliedDb == 0.0f; // NOLINT exact
            for (int ch = 0; ch < (stereo ? 2 : 1); ++ch)
            {
                auto& f = eq[ch][b];
                float& y = ch == 0 ? yl : yr;
                if (unity && f.isIdle()) continue;
                y = f.process (y);
                if (unity) f.snapIfSettled();
            }
        }
        if (! stereo) yr = yl;

        const float en = enable.next();
        if (en >= 1.0f)      { l = yl; r = yr; }
        else if (en > 0.0f)  { l += en * (yl - l); r += en * (yr - r); }
    }

    /// The dynamic-EQ sections that apply the band gains (low shelf, 2 bells,
    /// high shelf). Public so the GUI can draw the exact curve being applied.
    static void designEq (Biquad (&eq)[kBands], const float (&xover)[kBands - 1], const float (&gainDb)[kBands], double sr) noexcept
    {
        const double lowMid  = std::sqrt ((double) xover[0] * xover[1]);
        const double highMid = std::sqrt ((double) xover[1] * xover[2]);
        auto bwQ = [] (double fLo, double fHi)
        {
            const double r = std::max (1.2, fHi / fLo); // bandwidth as a frequency ratio
            return std::sqrt (r) / (r - 1.0);
        };
        eq[0].setLowShelf  (xover[0], gainDb[0], sr);
        eq[1].setPeak      (lowMid,  bwQ (xover[0], xover[1]), gainDb[1], sr);
        eq[2].setPeak      (highMid, bwQ (xover[1], xover[2]), gainDb[2], sr);
        eq[3].setHighShelf (xover[2], gainDb[3], sr);
    }

    const BandMeter& getMeter (int b) const noexcept { return band[b].meter; }
    bool  isLearning() const noexcept { return settings.on && learnSeconds < kLearnTime; }
    float getCrossover (int i) const noexcept { return fc[i]; }

private:
    static constexpr float kLearnTime = 1.5f;
    static constexpr float kBaseAttackMs[kBands]  { 25.0f, 12.0f, 6.0f, 3.0f };
    static constexpr float kBaseReleaseMs[kBands] { 220.0f, 160.0f, 110.0f, 80.0f };
    // Reference tonal balance (band level relative to the full signal) for a
    // well-balanced vocal. Only the *differences* between bands matter.
    static constexpr float kRefBalanceDb[kBands]  { -10.0f, -2.0f, -8.0f, -16.0f };

    struct Band
    {
        float env = 0, peak = 0, ms = 0;
        float atk = 0.01f, rel = 0.001f;
        float longDb = -30.0f, longPkDb = -24.0f, crestDb = 12.0f, avgGr = 0.0f, corrDb = 0.0f;
        float appliedDb = 0.0f;
        BandMeter meter;
    };

    // LR4 tree: low = LP²(f1)·x, rest = HP²(f1)·x, then split rest at f2, then f3.
    void splitBands (int ch, float x, float* out) noexcept
    {
        auto* f = det[ch];
        float rest = x;
        for (int i = 0; i < kBands - 1; ++i)
        {
            auto* s = f + 4 * i;
            out[i] = s[1].process (s[0].process (rest));
            rest   = s[3].process (s[2].process (rest));
        }
        out[kBands - 1] = rest;
    }

    void updateFilters() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < kBands - 1; ++i)
            {
                auto* s = det[ch] + 4 * i;
                s[0].setLowPass (fc[i], 0.7071, sr);  s[1].setLowPass (fc[i], 0.7071, sr);
                s[2].setHighPass (fc[i], 0.7071, sr); s[3].setHighPass (fc[i], 0.7071, sr);
            }
        updateEq();
    }

    void updateEq() noexcept
    {
        const float gains[kBands] { band[0].appliedDb, band[1].appliedDb, band[2].appliedDb, band[3].appliedDb };
        for (int ch = 0; ch < 2; ++ch)
            designEq (eq[ch], fc, gains, sr);
    }

    void control() noexcept
    {
        const float a = std::clamp (settings.amount, 0.0f, 100.0f) * 0.01f;
        const float allDb  = 10.0f * std::log10 (msAll + 1.0e-12f) + 3.0103f;
        const bool  active = allDb > kGateDb;
        if (active && learnSeconds < kLearnTime) learnSeconds += (float) (kControlEvery / sr);
        const float learnC = learnSeconds < kLearnTime ? cLearnFast : cLearn;
        if (active) longAllDb += learnC * (allDb - longAllDb);

        float dev[kBands], meanDev = 0;
        for (int b = 0; b < kBands; ++b)
        {
            auto& s = band[b];
            const float lvlDb = 10.0f * std::log10 (s.ms + 1.0e-12f) + 3.0103f;
            s.meter.levelDb = lvlDb;
            if (active && lvlDb > -80.0f)
            {
                const float pkDb = gainToDb (s.peak);
                s.longDb   += learnC * (lvlDb - s.longDb);
                s.longPkDb += learnC * (pkDb - s.longPkDb);
                s.crestDb  += cCrest * ((pkDb - lvlDb) - s.crestDb);
            }
            dev[b] = (s.longDb - longAllDb) - kRefBalanceDb[b];
            meanDev += dev[b] / kBands;
        }

        for (int b = 0; b < kBands; ++b)
        {
            auto& s = band[b];
            const float crestN = std::clamp ((s.crestDb - 4.0f) / 14.0f, 0.0f, 1.0f);
            // threshold sits under the band's typical peaks: deeper as AMOUNT rises
            const float thr    = s.longPkDb + 4.0f - 10.0f * a;
            const float ratio  = 1.0f + a * (1.5f + 2.5f * crestN);
            float gr = a > 0.0f ? softKneeGR (gainToDb (s.env) - thr, ratio, 6.0f) : 0.0f;
            gr = std::min (gr, 18.0f);

            s.avgGr += cAvgGr * (gr - s.avgGr);
            const float corrTarget = active ? std::clamp (-0.5f * a * (dev[b] - meanDev), -6.0f, 6.0f)
                                            : s.corrDb;
            s.corrDb += cCorr * (corrTarget - s.corrDb);
            if (a <= 0.0f && std::abs (s.corrDb) < 1.0e-4f) s.corrDb = 0.0f;
            if (a <= 0.0f && s.avgGr < 1.0e-4f) s.avgGr = 0.0f;

            const float makeup = 0.6f * s.avgGr;
            s.atk = onePoleCoeff (kBaseAttackMs[b] * (1.0f + 0.5f * crestN), sr);
            s.rel = onePoleCoeff (kBaseReleaseMs[b], sr);

            const float userDb  = std::clamp (settings.bandLevelDb[b], -12.0f, 12.0f);
            const float totalDb = -gr + makeup + s.corrDb + userDb;
            s.appliedDb = totalDb;

            s.meter.grDb        = gr;
            s.meter.aiGainDb    = makeup + s.corrDb;
            s.meter.thresholdDb = thr;
            s.meter.ratio       = ratio;
        }

        // crossover glide (log domain), with ordering kept sane
        bool changed = false;
        float lo = 20.0f;
        for (int i = 0; i < kBands - 1; ++i)
        {
            const float want = std::max (std::clamp (settings.xoverHz[i], 30.0f, 16000.0f), lo * 1.25f);
            const float nf   = std::exp (std::log (fc[i]) + cXover * (std::log (want) - std::log (fc[i])));
            if (std::abs (nf - fc[i]) > fc[i] * 0.001f) { fc[i] = nf; changed = true; }
            lo = fc[i];
        }
        if (changed) updateFilters();
        else         updateEq();
    }

    Settings settings;
    double sr = 44100.0;
    Biquad det[2][4 * (kBands - 1)];
    Biquad eq[2][kBands];
    Band band[kBands];
    Smoother enable;
    float fc[kBands - 1] { 120.0f, 1000.0f, 5000.0f };
    float msAll = 0, longAllDb = -24.0f, learnSeconds = 0;
    float msCoeff = 1, peakRelease = 0.99f;
    float cLearn = 1, cLearnFast = 1, cCrest = 1, cAvgGr = 1, cCorr = 1, cXover = 1;
    int counter = 0;
};

} // namespace deadgold
