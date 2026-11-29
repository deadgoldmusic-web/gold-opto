// =============================================================================
//  Gold Opto — Dead Gold Plugins
//  Header-only DSP core. No JUCE dependency, plain C++17.
//
//  Signal flow (per sample):
//
//   in ──┬──────────────────────────────────────────────────────┐ (dry)
//        │                                                      │
//        ├─► HF-emphasis shelf ─► stereo-linked peak detector   │
//        │        (sidechain only)          │                   │
//        │                        soft-knee static curve        │
//        │                       (Compress/Limit crossfade)     │
//        │                                  │                   │
//        │                         T4B-style opto cell          │
//        │                     (10 ms attack, 2-stage release)  │
//        │                                  │                   │
//        └─► × gain(-GR + makeup) ─► tube ──┴──► MIX ◄──────────┘
//                                                 │
//                                          OUTPUT trim ─► POWER xfade ─► out
// =============================================================================
#pragma once

#include <algorithm>
#include <cmath>

namespace deadgold
{

// -----------------------------------------------------------------------------
// Utilities
// -----------------------------------------------------------------------------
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
        if (current != target)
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

    void setHighPass (double freq, double q, double sr) noexcept
    {
        const double w0 = 2.0 * 3.14159265358979323846 * freq / sr;
        const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) (((1.0 + cw) * 0.5) / a0);
        b1 = (float) (-(1.0 + cw) / a0);
        b2 = b0;
        a1 = (float) ((-2.0 * cw) / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }
    void reset() noexcept { z1 = z2 = 0; }

    float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// -----------------------------------------------------------------------------
// Opto cell: T4B-style electro-luminescent panel + photoresistor behaviour.
// Works entirely in "gain reduction dB" (positive numbers = more reduction).
// -----------------------------------------------------------------------------
class OptoCell
{
public:
    // Tunable time constants (seconds).
    static constexpr double kAttack        = 0.010;  // toward target GR
    static constexpr double kFastRelease   = 0.060;  // stage 1
    static constexpr double kMemoryCharge  = 0.350;  // phosphor memory charge
    static constexpr double kSlowMin       = 0.5;    // stage 2, light use
    static constexpr double kSlowMax       = 5.0;    // stage 2, heavy/long use
    static constexpr double kChargeBuild   = 3.0;    // program-dependency build-up
    static constexpr double kChargeFade    = 10.0;   // program-dependency fade
    static constexpr float  kChargeGateDb  = 1.0f;   // charge builds while GR > this
    static constexpr float  kFastFloor     = 0.5f;   // stage 1 releases to 50% of memory

    void prepare (double sampleRate) noexcept
    {
        sr          = sampleRate;
        aAttack     = onePoleCoeff (kAttack * 1000.0, sr);
        aFast       = onePoleCoeff (kFastRelease * 1000.0, sr);
        aCharge     = onePoleCoeff (kMemoryCharge * 1000.0, sr);
        aBuild      = onePoleCoeff (kChargeBuild * 1000.0, sr);
        aFade       = onePoleCoeff (kChargeFade * 1000.0, sr);
        invSr       = 1.0 / sr;
        reset();
    }

    void reset() noexcept { gr = memory = charge = 0.0f; }

    /// Advance one sample toward `targetGrDb`; returns the cell's current GR in dB.
    float process (float targetGrDb) noexcept
    {
        // --- program-dependent "charge" (how long/hard the program has been driving us).
        //     Gated on the GR the program demands, so it stops building as soon as the
        //     source stops, rather than during the cell's own release tail. ---
        if (std::min (gr, targetGrDb) > kChargeGateDb) charge += aBuild * (1.0f - charge);
        else                    charge += aFade  * (0.0f - charge);

        // --- slow-stage time constant: 0.5 s (fresh) ... 5 s (fully charged) ---
        const double slowTau = kSlowMin + (kSlowMax - kSlowMin) * (double) charge;
        const float  aSlow   = (float) (invSr / slowTau); // ≈ 1-exp(-1/(tau*sr)), tau >> 1/sr

        // --- phosphor memory: charges toward current GR, decays slowly ---
        if (gr > memory) memory += aCharge * (gr - memory);
        else             memory += aSlow   * (targetGrDb - memory);
        memory = std::max (memory, 0.0f);

        // --- the cell itself ---
        if (targetGrDb > gr)
        {
            gr += aAttack * (targetGrDb - gr);
        }
        else
        {
            // Stage 1: fast drop, but not below half of the phosphor memory.
            // Stage 2 happens implicitly: the floor itself decays with the memory.
            const float floor = std::max (targetGrDb, kFastFloor * memory);
            if (gr > floor) gr += aFast * (floor - gr); // otherwise hold: never pull GR up while releasing
        }

        if (gr < 1.0e-6f) gr = 0.0f;
        return gr;
    }

    float getGainReductionDb() const noexcept { return gr; }
    float getMemoryDb() const noexcept        { return memory; }
    float getCharge() const noexcept          { return charge; }

private:
    double sr = 44100.0, invSr = 1.0 / 44100.0;
    float aAttack = 1, aFast = 1, aCharge = 1, aBuild = 1, aFade = 1;
    float gr = 0, memory = 0, charge = 0;
};

// -----------------------------------------------------------------------------
// Main processor
// -----------------------------------------------------------------------------
class GoldOptoDSP
{
public:
    // ---- static curve constants ----
    static constexpr float kThresholdDb   = 20.0f;  // fixed, like the hardware (re. drive: PR 0 never reaches it)
    static constexpr float kDrivePerUnit  = 0.8f;   // PEAK REDUCTION 0..100 → 0..80 dB sidechain drive
    static constexpr float kCompRatio     = 3.0f;
    static constexpr float kCompKneeDb    = 12.0f;
    static constexpr float kLimitRatio    = 20.0f;
    static constexpr float kLimitKneeDb   = 6.0f;
    static constexpr float kLimitExtraDb  = 3.0f;   // a bit more sidechain drive in Limit
    static constexpr float kHfShelfHz     = 2500.0f;
    static constexpr float kHfMaxDb       = 10.0f;
    static constexpr double kParamSmoothMs = 30.0;
    static constexpr double kModeXfadeMs   = 40.0;
    static constexpr double kBypassRampMs  = 20.0;

    struct Params
    {
        float peakReduction = 40.0f; // 0..100
        float gainDb        = 6.0f;  // 0..40
        bool  limit         = false;
        float mixPercent    = 100.0f;// 0..100
        float hfEmphasis    = 0.0f;  // 0..100
        float tube          = 50.0f; // 0..100
        float outputDb      = 0.0f;  // -24..+24
        bool  power         = true;
    };

    // ---------------------------------------------------------------------
    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        for (auto* s : { &sPeak, &sGain, &sMix, &sHfK, &sTube, &sOut })
            s->setTime (kParamSmoothMs, sr);
        sMode.setTime (kModeXfadeMs, sr);

        bypassStep = (float) (1.0 / std::max (1.0, kBypassRampMs * 0.001 * sr));
        envAttack  = onePoleCoeff (0.5, sr);
        envRelease = onePoleCoeff (20.0, sr);
        rmsCoeff   = onePoleCoeff (300.0, sr);
        dcR        = (float) (1.0 - (2.0 * 3.14159265358979323846 * 8.0 / sr));

        for (auto& f : hf) f.setHighPass (kHfShelfHz, 0.7071, sr);
        cell.prepare (sr);
        setParams (params);
        reset();
    }

    void reset() noexcept
    {
        sPeak.reset (params.peakReduction);
        sGain.reset (params.gainDb);
        sMix.reset (params.mixPercent * 0.01f);
        sHfK.reset (hfTargetK (params.hfEmphasis));
        sTube.reset (params.tube * 0.01f);
        sOut.reset (params.outputDb);
        sMode.reset (params.limit ? 1.0f : 0.0f);
        bypassMix = params.power ? 1.0f : 0.0f;

        for (auto& f : hf) f.reset();
        env = 0.0f;
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
        outMs = 0.0f;
        cell.reset();
    }

    void setParams (const Params& p) noexcept
    {
        params = p;
        sPeak.setTarget (std::clamp (p.peakReduction, 0.0f, 100.0f));
        sGain.setTarget (std::clamp (p.gainDb, 0.0f, 40.0f));
        sMix.setTarget (std::clamp (p.mixPercent, 0.0f, 100.0f) * 0.01f);
        sHfK.setTarget (hfTargetK (std::clamp (p.hfEmphasis, 0.0f, 100.0f)));
        sTube.setTarget (std::clamp (p.tube, 0.0f, 100.0f) * 0.01f);
        sOut.setTarget (std::clamp (p.outputDb, -24.0f, 24.0f));
        sMode.setTarget (p.limit ? 1.0f : 0.0f);
    }

    // ---------------------------------------------------------------------
    /// Soft-knee gain computer. `overDb` = level relative to threshold.
    /// Returns positive gain reduction in dB.
    static float softKneeGR (float overDb, float ratio, float kneeDb) noexcept
    {
        const float slope = 1.0f - 1.0f / ratio;
        const float half  = 0.5f * kneeDb;
        if (overDb <= -half) return 0.0f;
        if (overDb >=  half) return slope * overDb;
        const float x = overDb + half;
        return slope * x * x / (2.0f * kneeDb);
    }

    /// Static (steady-state) GR for a detector level in dBFS.
    /// `limitBlend` 0 = Compress, 1 = Limit (intermediate values = crossfade).
    static float staticGainReductionDb (float detectorDb, float peakReduction, float limitBlend) noexcept
    {
        const float drive = kDrivePerUnit * peakReduction;
        const float over  = detectorDb + drive - kThresholdDb;
        const float grC   = softKneeGR (over, kCompRatio, kCompKneeDb);
        const float grL   = softKneeGR (over + kLimitExtraDb, kLimitRatio, kLimitKneeDb);
        return grC + limitBlend * (grL - grC);
    }

    // ---------------------------------------------------------------------
    /// In-place processing. `right` may be nullptr for mono.
    void process (float* left, float* right, int numSamples) noexcept
    {
        const bool stereo = right != nullptr;
        const bool wantOn = params.power;

        for (int i = 0; i < numSamples; ++i)
        {
            const float dryL = left[i];
            const float dryR = stereo ? right[i] : dryL;

            // --- smoothed parameters ---
            const float peak   = sPeak.next();
            const float makeup = sGain.next();
            const float mix    = sMix.next();
            const float hfK    = sHfK.next();
            const float tube   = sTube.next();
            const float outDb  = sOut.next();
            const float mode   = sMode.next();

            // --- sidechain: HF emphasis shelf = x + k * HP(x) ---
            const float scL = dryL + hfK * hf[0].process (dryL);
            const float scR = stereo ? dryR + hfK * hf[1].process (dryR) : scL;

            // --- stereo-linked peak-ish detector (0.5 ms / 20 ms) ---
            const float d = std::max (std::abs (scL), std::abs (scR));
            env += (d > env ? envAttack : envRelease) * (d - env);
            if (env < 1.0e-12f) env = 0.0f; // denormal guard

            // --- static curve → opto cell ---
            const float target = staticGainReductionDb (gainToDb (env), peak, mode);
            const float gr     = cell.process (target);

            // --- compressed + makeup ---
            const float g = dbToGain (makeup - gr);
            float wetL = dryL * g;
            float wetR = dryR * g;

            // --- tube stage (distortion component is DC-blocked; linear path untouched) ---
            if (tube > 0.0f)
            {
                wetL = tubeStage (wetL, tube, 0);
                if (stereo) wetR = tubeStage (wetR, tube, 1);
            }

            // --- parallel MIX: exact dry at 0 % ---
            float outL, outR;
            if (mix <= 0.0f)      { outL = dryL; outR = dryR; }
            else if (mix >= 1.0f) { outL = wetL; outR = wetR; }
            else                  { outL = dryL + mix * (wetL - dryL); outR = dryR + mix * (wetR - dryR); }

            // --- OUTPUT trim (exactly unity at 0 dB) ---
            if (outDb != 0.0f)
            {
                const float og = dbToGain (outDb);
                outL *= og; outR *= og;
            }

            // --- POWER: 20 ms linear crossfade with exact dry when off ---
            if (wantOn) bypassMix = std::min (1.0f, bypassMix + bypassStep);
            else        bypassMix = std::max (0.0f, bypassMix - bypassStep);

            if (bypassMix <= 0.0f)      { outL = dryL; outR = dryR; }
            else if (bypassMix < 1.0f)  { outL = dryL + bypassMix * (outL - dryL); outR = dryR + bypassMix * (outR - dryR); }

            // --- meters ---
            const float pk = stereo ? std::max (outL * outL, outR * outR) : outL * outL;
            outMs += rmsCoeff * (pk - outMs);
            if (outMs < 1.0e-14f) outMs = 0.0f;

            left[i] = outL;
            if (stereo) right[i] = outR;
        }

        meterGrDb = bypassMix > 0.0f ? cell.getGainReductionDb() * bypassMix : 0.0f;
    }

    // ---- meter / debug accessors ----
    float getGainReductionDb() const noexcept { return meterGrDb; }
    float getOutputRmsDb() const noexcept     { return 10.0f * std::log10 (outMs + 1.0e-12f) + 3.0103f; } // sine-referenced
    const OptoCell& getCell() const noexcept  { return cell; }
    double getSampleRate() const noexcept     { return sr; }

private:
    static float hfTargetK (float hf01to100) noexcept
    {
        // shelf gain above ~2.5 kHz = 1 + k → 0..+10 dB
        return dbToGain (kHfMaxDb * hf01to100 * 0.01f) - 1.0f;
    }

    /// Gentle asymmetric triode-ish curve. Unity small-signal gain, the bias
    /// produces mostly 2nd harmonic. Only the *distortion* (non-linear part)
    /// passes through the DC blocker, so the linear signal path has no phase
    /// shift and stays phase-coherent with the dry signal for MIX.
    float tubeStage (float x, float amount, int ch) noexcept
    {
        constexpr float bias = 0.3f;
        static const float tb  = std::tanh (bias);
        static const float sech2 = 1.0f - tb * tb;
        const float k   = 0.5f + 1.5f * amount;                 // drive 0.5 .. 2
        const float sat = (std::tanh (k * x + bias) - tb) / (k * sech2);
        const float dist = amount * (sat - x);                  // non-linear component only

        // DC blocker (~8 Hz) on the distortion component
        const float y = dist - dcX[ch] + dcR * dcY[ch];
        dcX[ch] = dist;
        dcY[ch] = std::abs (y) < 1.0e-15f ? 0.0f : y;
        return x + y;
    }

    double sr = 44100.0;
    Params params;

    Smoother sPeak, sGain, sMix, sHfK, sTube, sOut, sMode;
    Biquad   hf[2];
    OptoCell cell;

    float env = 0.0f, envAttack = 1.0f, envRelease = 1.0f;
    float dcX[2] {}, dcY[2] {}, dcR = 0.999f;
    float bypassMix = 1.0f, bypassStep = 0.001f;
    float outMs = 0.0f, rmsCoeff = 0.001f;
    float meterGrDb = 0.0f;
};

} // namespace deadgold
