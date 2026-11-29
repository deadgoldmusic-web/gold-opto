// Gold Opto DSP test — no JUCE needed.
//   g++ -std=c++17 -O2 -I../Source tests/test_dsp.cpp -o test_dsp && ./test_dsp
#include "dsp/GoldOptoDSP.h"
using deadgold::VocalRider;
using deadgold::AIMultiband;
#include <cstdio>
#include <cstring>
#include <vector>
#include <cmath>

using deadgold::GoldOptoDSP;

static constexpr double kSR = 48000.0;
static constexpr double kPi = 3.14159265358979323846; // portable (MSVC has no M_PI by default)
static int failures = 0;

static void check (bool ok, const char* what)
{
    std::printf ("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (! ok) ++failures;
}

static void printStaticCurve()
{
    std::printf ("\n=== STATIC CURVE (steady-state GR in dB, detector level in dBFS) ===\n");
    for (float pr : { 20.0f, 40.0f, 70.0f, 100.0f })
    {
        std::printf ("\nPEAK REDUCTION %.0f\n  in dBFS |  COMP GR |  LIMIT GR\n", pr);
        for (float in = -48.0f; in <= 0.01f; in += 6.0f)
            std::printf ("  %7.1f | %8.2f | %9.2f\n", in,
                         GoldOptoDSP::staticGainReductionDb (in, pr, 0.0f),
                         GoldOptoDSP::staticGainReductionDb (in, pr, 1.0f));
    }

    // sanity: slopes well above knee
    const float a = GoldOptoDSP::staticGainReductionDb (-10, 100, 0) - GoldOptoDSP::staticGainReductionDb (-20, 100, 0);
    const float b = GoldOptoDSP::staticGainReductionDb (-10, 100, 1) - GoldOptoDSP::staticGainReductionDb (-20, 100, 1);
    std::printf ("\n");
    check (std::abs (a - 10.0f * (1 - 1 / 3.0f)) < 0.01f, "Compress slope above knee = 3:1");
    check (std::abs (b - 10.0f * (1 - 1 / 20.0f)) < 0.01f, "Limit slope above knee = 20:1");
    check (GoldOptoDSP::staticGainReductionDb (0.0f, 0.0f, 0.0f) == 0.0f, "PEAK REDUCTION 0 = no compression at 0 dBFS");
}

/// Hold a 1 kHz sine for `holdSec`, then silence; return GR trace after release.
static void releaseTest (double holdSec, std::vector<float>& trace, float& grAtEnd, double& t3, double& t1, double& t05)
{
    GoldOptoDSP dsp;
    GoldOptoDSP::Params p;
    p.peakReduction = 50; p.gainDb = 0; p.tube = 0; p.mixPercent = 100;
    p.rider.on = false; p.ai.on = false; // isolate the opto cell
    dsp.setParams (p);
    dsp.prepare (kSR);

    const int block = 64;
    std::vector<float> L (block), R (block);
    long n = 0;
    const long holdN = (long) (holdSec * kSR);
    const long totalN = holdN + (long) (12.0 * kSR);
    trace.clear();
    t3 = t1 = t05 = -1;

    while (n < totalN)
    {
        for (int i = 0; i < block; ++i, ++n)
        {
            const float s = n < holdN ? 0.5f * (float) std::sin (2 * kPi * 1000.0 * n / kSR) : 0.0f; // -6 dBFS
            L[i] = R[i] = s;
        }
        // measure the cell directly (meter value is the same while powered)
        dsp.process (L.data(), R.data(), block);
        const float gr = dsp.getCell().getGainReductionDb();
        if (n <= holdN) grAtEnd = gr;
        if (n > holdN)
        {
            const double t = (n - holdN) / kSR;
            trace.push_back (gr);
            if (t3  < 0 && gr < 3.0f) t3  = t;
            if (t1  < 0 && gr < 1.0f) t1  = t;
            if (t05 < 0 && gr < 0.5f) t05 = t;
        }
    }
}

static void printRelease()
{
    std::printf ("\n=== PROGRAM-DEPENDENT RELEASE (PR 50, 1 kHz @ -6 dBFS, then silence) ===\n");
    std::vector<float> trShort, trLong;
    float grS, grL; double s3, s1, s05, l3, l1, l05;
    releaseTest (0.1, trShort, grS, s3, s1, s05);
    releaseTest (4.0, trLong,  grL, l3, l1, l05);

    std::printf ("  GR at end of hold:  0.1 s hold = %.2f dB   |  4 s hold = %.2f dB\n\n", grS, grL);
    std::printf ("  time after release |  0.1 s hold |  4 s hold\n");
    const double times[] = { 0.0, 0.05, 0.1, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 7.0, 10.0 };
    for (double t : times)
    {
        const size_t idx = std::min (trShort.size() - 1, (size_t) (t * kSR / 64.0));
        std::printf ("  %14.2f s   | %8.2f dB | %7.2f dB\n", t, trShort[idx], trLong[idx]);
    }
    std::printf ("\n  recovery below 3 dB / 1 dB / 0.5 dB:\n");
    std::printf ("    0.1 s hold: %.2f s / %.2f s / %.2f s\n", s3, s1, s05);
    std::printf ("    4.0 s hold: %.2f s / %.2f s / %.2f s\n\n", l3, l1, l05);

    check (s05 > 0 && s05 < 1.5, "short hit recovers (< 0.5 dB) in about 1 s");
    check (l1 > 3.0, "long heavy compression hangs on for several seconds");
    check (l05 > 2.0 * s05, "release is program dependent (long hold >> short hold)");
}

static void mixTransparency()
{
    std::printf ("\n=== MIX 0%% TRANSPARENCY ===\n");
    GoldOptoDSP dsp;
    GoldOptoDSP::Params p;
    p.peakReduction = 100; p.gainDb = 40; p.tube = 100; p.hfEmphasis = 100; p.limit = true;
    p.rider.on = true; p.rider.rangeDb = 12; p.ai.on = true; p.ai.amount = 100; p.ai.bandLevelDb[3] = 12;
    p.mixPercent = 0; p.outputDb = 0;
    dsp.setParams (p);
    dsp.prepare (kSR);

    const int N = 48000;
    std::vector<float> L (N), R (N), dL (N), dR (N);
    unsigned seed = 12345;
    for (int i = 0; i < N; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const float noise = ((seed >> 8) / 16777216.0f) * 2 - 1;
        L[i] = 0.7f * (float) std::sin (2 * kPi * 220 * i / kSR) + 0.2f * noise;
        R[i] = (i % 1000 == 0) ? -0.0f : 0.6f * (float) std::cos (2 * kPi * 3300 * i / kSR) - 0.1f * noise;
    }
    dL = L; dR = R;
    for (int i = 0; i < N; i += 512) dsp.process (L.data() + i, R.data() + i, std::min (512, N - i));

    const bool same = std::memcmp (L.data(), dL.data(), N * sizeof (float)) == 0
                   && std::memcmp (R.data(), dR.data(), N * sizeof (float)) == 0;
    check (same, "MIX 0% output is bit-identical to input (incl. -0.0f), with every other control maxed");
    check (dsp.getGainReductionDb() > 10.0f, "...while the compressor is still working underneath (meter shows GR)");

    // Power off must also be bit-identical once the 20 ms ramp has finished.
    p.mixPercent = 100; p.power = false;
    dsp.setParams (p);
    dsp.prepare (kSR);
    dL = L;
    dsp.process (L.data(), R.data(), N);
    bool bypassOk = std::memcmp (L.data(), dL.data(), N * sizeof (float)) == 0;
    check (bypassOk, "POWER off is bit-identical to input");

    // Power toggle mid-stream should not jump: max sample-to-sample step stays small.
    p = GoldOptoDSP::Params{}; // defaults: PR 40, gain +6, tube 50
    dsp.setParams (p); dsp.prepare (kSR);
    std::vector<float> s (N); for (int i = 0; i < N; ++i) s[i] = 0.25f * (float) std::sin (2 * kPi * 100 * i / kSR);
    float prev = 0, maxStep = 0;
    for (int i = 0; i < N; i += 256)
    {
        p.power = (i / 4096) % 2 == 0; dsp.setParams (p);
        std::vector<float> b (s.begin() + i, s.begin() + std::min (N, i + 256));
        dsp.process (b.data(), nullptr, (int) b.size());
        for (float v : b) { maxStep = std::max (maxStep, std::abs (v - prev)); prev = v; }
    }
    std::printf ("  max sample step while toggling POWER: %.4f (wet signal's own max step ~0.007)\n", maxStep);
    check (maxStep < 0.02f, "POWER switching is click-free");
}


static float sineRmsDb (const std::vector<float>& x, size_t from, size_t to)
{
    double acc = 0; for (size_t i = from; i < to; ++i) acc += (double) x[i] * x[i];
    return (float) (10.0 * std::log10 (acc / (double) (to - from) + 1e-20) + 3.0103);
}

static void vocalRiderTest()
{
    std::printf ("\n=== VOCAL RIDER (target -18 dBFS RMS, range 12 dB, speed 50) ===\n");
    std::printf ("  input level | ride gain | output level\n");
    bool allOk = true;
    for (float inDb : { -36.0f, -30.0f, -24.0f, -18.0f, -12.0f, -8.0f })
    {
        VocalRider r; VocalRider::Settings s; s.targetDb = -18; s.rangeDb = 12; s.speed = 50;
        r.set (s); r.prepare (kSR);
        const float amp = deadgold::dbToGain (inDb);
        const int N = (int) (4.0 * kSR);
        std::vector<float> out (N);
        for (int i = 0; i < N; ++i)
        {
            const float x = amp * (float) std::sin (2 * kPi * 440.0 * i / kSR);
            out[i] = x * r.next (x);
        }
        const float outDb = sineRmsDb (out, N - 48000, N);
        const float expect = std::clamp (-18.0f, inDb - 12.0f, inDb + 12.0f);
        allOk &= std::abs (outDb - expect) < 1.0f;
        std::printf ("  %8.1f dB | %+7.2f dB | %8.2f dB\n", inDb, r.getRideDb(), outDb);
    }
    check (allOk, "rider lands every level within 1 dB of target (or at the range limit)");

    // Gate: silence after singing must not be pumped up
    VocalRider r; VocalRider::Settings s; s.rangeDb = 12; r.set (s); r.prepare (kSR);
    for (int i = 0; i < (int) (5 * kSR); ++i) { float x = 0.05f * (float) std::sin (2 * kPi * 440.0 * i / kSR); r.next (x); }
    const float before = r.getRideDb();
    for (int i = 0; i < (int) (3 * kSR); ++i) r.next (1.0e-4f * (float) std::sin (2 * kPi * 440.0 * i / kSR)); // -80 dBFS room noise
    std::printf ("  ride gain while singing %.2f dB, after 3 s of -80 dBFS noise %.2f dB\n", before, r.getRideDb());
    check (std::abs (r.getRideDb() - before) < 0.5f, "rider holds during pauses (does not boost noise)");
}

static void aiMultibandTest()
{
    std::printf ("\n=== AI MULTIBAND ===\n");
    // 1) Perfect reconstruction: with AMOUNT 0 and trims at 0 the output equals the input.
    {
        AIMultiband mb; AIMultiband::Settings s; s.amount = 0; mb.set (s); mb.prepare (kSR);
        unsigned seed = 1; double maxErr = 0;
        for (int i = 0; i < 48000; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            const float x = ((seed >> 8) / 16777216.0f) * 2 - 1;
            float l = x, r = -x; mb.process (l, r, true);
            maxErr = std::max (maxErr, (double) std::abs (l - x));
        }
        std::printf ("  AMOUNT 0, white noise: max |out-in| = %.3g\n", maxErr);
        check (maxErr == 0.0, "idle engine is bit-transparent (no phase change, no latency)");
    }
    // 2) Band level trims hit the right band.
    {
        AIMultiband mb; AIMultiband::Settings s; s.amount = 0; s.bandLevelDb[3] = 6.0f; mb.set (s); mb.prepare (kSR);
        const int N = 48000; std::vector<float> hi (N), lo (N);
        for (int i = 0; i < N; ++i)
        {
            float a = 0.1f * (float) std::sin (2 * kPi * 12000.0 * i / kSR), b = a;
            mb.process (a, b, false); hi[i] = a;
            float c = 0.1f * (float) std::sin (2 * kPi * 400.0 * i / kSR), d = c;
            lo[i] = c; (void) d;
        }
        AIMultiband mb2; mb2.set (s); mb2.prepare (kSR);
        for (int i = 0; i < N; ++i) { float c = 0.1f * (float) std::sin (2 * kPi * 400.0 * i / kSR), d = c; mb2.process (c, d, false); lo[i] = c; }
        const float hiDb = sineRmsDb (hi, N / 2, N) + 20.0f, loDb = sineRmsDb (lo, N / 2, N) + 20.0f;
        std::printf ("  HIGH +6 dB: 12 kHz tone %+.2f dB, 400 Hz tone %+.2f dB\n", hiDb, loDb);
        check (hiDb > 4.5f && std::abs (loDb) < 0.3f, "HIGH level knob boosts the highs and leaves the mids alone");
    }
    // 3) The AI reacts: a boomy, peaky low end gets controlled; AMOUNT 0 leaves it alone.
    for (float amount : { 0.0f, 50.0f, 100.0f })
    {
        AIMultiband mb; AIMultiband::Settings s; s.amount = amount; mb.set (s); mb.prepare (kSR);
        const int N = (int) (6 * kSR);
        std::vector<float> out (N);
        float maxGr[4] = {};
        for (int i = 0; i < N; ++i)
        {
            const double t = i / kSR;
            if (i > N - (int) (2 * kSR))
                for (int b = 0; b < 4; ++b) maxGr[b] = std::max (maxGr[b], mb.getMeter (b).grDb);
            const float burst = (std::fmod (t, 0.5) < 0.12) ? 0.7f : 0.08f;   // punchy 80 Hz hits
            float x = burst * (float) std::sin (2 * kPi * 80.0 * t) + 0.1f * (float) std::sin (2 * kPi * 900.0 * t);
            float y = x; mb.process (x, y, false); out[i] = x;
        }
        std::printf ("  AMOUNT %3.0f: GR on a bass hit  LOW %5.2f  LO-MID %5.2f  HI-MID %5.2f  HIGH %5.2f dB   (low ratio %.1f:1, AI gain %+.1f dB)\n",
                     amount, maxGr[0], maxGr[1], maxGr[2], maxGr[3], mb.getMeter (0).ratio, mb.getMeter (0).aiGainDb);
        if (amount == 0.0f)   check (maxGr[0] == 0.0f, "AMOUNT 0 = no compression");
        if (amount == 100.0f) check (maxGr[0] > 3.0f && maxGr[0] > 2 * maxGr[2], "AI compresses the band that is misbehaving (LOW), not the others");
    }
}

int main()
{
    std::printf ("Gold Opto DSP test — Dead Gold Plugins\n");
    printStaticCurve();
    printRelease();
    vocalRiderTest();
    aiMultibandTest();
    mixTransparency();
    std::printf ("\n%s (%d failure%s)\n", failures ? "SOME TESTS FAILED" : "ALL TESTS PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
