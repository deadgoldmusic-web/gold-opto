// Gold Opto DSP test — no JUCE needed.
//   g++ -std=c++17 -O2 -I../Source tests/test_dsp.cpp -o test_dsp && ./test_dsp
#include "dsp/GoldOptoDSP.h"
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

int main()
{
    std::printf ("Gold Opto DSP test — Dead Gold Plugins\n");
    printStaticCurve();
    printRelease();
    mixTransparency();
    std::printf ("\n%s (%d failure%s)\n", failures ? "SOME TESTS FAILED" : "ALL TESTS PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
