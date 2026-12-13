// Stand-alone engine tests + CPU benchmark (no JUCE). Build: g++ -O2 -std=c++17 -I../Source bench.cpp
#include "Engine.h"
#include <chrono>
#include <cstdio>
using namespace es;
static double run (Engine& e, int notes, double seconds, int block = 256)
{
    std::vector<float> L ((size_t) block), R ((size_t) block);
    for (int i = 0; i < notes; ++i) e.noteOn (48 + i * 3, 0.8f);
    const int total = (int) (48000 * seconds) / block;
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < total; ++b) e.render (L.data(), R.data(), block);
    const double dt = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return dt / ((double) total * block / 48000.0) * 100.0; // % of one core
}
int main()
{
    int fails = 0;
    const auto check = [&] (bool ok, const char* what) { std::printf ("%-58s %s\n", what, ok ? "ok" : "FAIL"); fails += ! ok; };
    auto tA = makeBuiltin (0), tB = makeBuiltin (1);
    // 1. alias test: saw table at 4 kHz, spectrum above fundamental harmonics must stay clean
    {
        Engine e; e.prepare (48000, 512); e.p.aLevel = 1; e.p.cutoff = 20000; e.p.fType = 0; e.p.autoLevel = 0; e.p.volDb = 0; e.p.aS = 1;
        auto saw = makeBuiltin (1, 8); e.setTables (saw.get(), saw.get()); e.p.aPos = 1.0f; // 200-harmonic saw
        e.noteOn (96 - 12 + 8, 1.0f); // ~ 4 kHz? note 92 = 2.96 kHz
        std::vector<float> L (4096), R (4096); for (int i = 0; i < 4; ++i) e.render (L.data(), R.data(), 4096);
        e.render (L.data(), R.data(), 4096);
        std::vector<std::complex<double>> X (4096);
        for (int i = 0; i < 4096; ++i) X[(size_t) i] = L[(size_t) i] * (0.5 - 0.5 * std::cos (2 * kPi * i / 4095.0));
        fft (X, false);
        const double f0 = 440.0 * std::pow (2.0, (92 - 69) / 12.0); double harm = 0, other = 0;
        for (int k = 1; k < 2048; ++k)
        {
            const double hz = k * 48000.0 / 4096.0, h = hz / f0, dist = std::fabs (h - std::round (h));
            const double m = std::norm (X[(size_t) k]);
            if (dist < 0.08) harm += m; else other += m;
        }
        const double db = 10 * std::log10 (other / harm + 1e-30);
        std::printf ("  non-harmonic (alias) energy vs harmonic: %.1f dB\n", db);
        check (db < -45.0, "band-limited: aliasing below -45 dB at 3 kHz saw");
    }
    // 2. no NaN / denormal, bounded output with extreme settings
    {
        Engine e; e.prepare (48000, 512); e.setTables (tA.get(), tB.get());
        e.p.uni = 7; e.p.bOn = 1; e.p.bLevel = 1; e.p.res = 1; e.p.fType = 5; e.p.drive = 1; e.p.revMix = 0.5f; e.p.delayMix = 0.5f; e.p.chorus = 0.5f; e.p.drvMaster = 1; e.p.quality = 2; e.p.poly = 16;
        std::vector<float> L (512), R (512); bool bad = false; float pk = 0;
        for (int n = 0; n < 16; ++n) e.noteOn (30 + n * 4, 1.0f);
        for (int b = 0; b < 400; ++b) { e.render (L.data(), R.data(), 512); for (int i = 0; i < 512; ++i) { if (! std::isfinite (L[(size_t) i]) || ! std::isfinite (R[(size_t) i])) bad = true; pk = std::max ({ pk, std::fabs (L[(size_t) i]), std::fabs (R[(size_t) i]) }); } }
        check (! bad, "extreme settings: no NaN/Inf"); check (pk <= 1.0001f, "extreme settings: output clipped safely <= 1.0");
    }
    // 3. idle voice skipping: after release, voices deactivate
    {
        Engine e; e.prepare (48000, 512); e.setTables (tA.get(), tA.get()); e.p.aR = 0.05f;
        std::vector<float> L (512), R (512);
        for (int n = 0; n < 4; ++n) e.noteOn (60 + n, 1.0f);
        for (int b = 0; b < 10; ++b) e.render (L.data(), R.data(), 512);
        check (e.activeVoices() == 4, "4 voices active while held");
        for (int n = 0; n < 4; ++n) e.noteOff (60 + n);
        for (int b = 0; b < 60; ++b) e.render (L.data(), R.data(), 512);
        check (e.activeVoices() == 0, "voices freed after release (idle skipping)");
    }
    // 4. voice limit + steal
    {
        Engine e; e.prepare (48000, 512); e.setTables (tA.get(), tA.get()); e.p.poly = 4;
        for (int n = 0; n < 12; ++n) e.noteOn (40 + n, 1.0f);
        check (e.activeVoices() <= 4, "polyphony limit respected (steals)");
    }
    // 5. CPU benchmark
    std::printf ("\nCPU per instance (48 kHz, 256-sample blocks, %% of one core, this machine):\n");
    struct Cfg { const char* name; int notes; void (*f) (Engine&); };
    const Cfg cfgs[] = {
        { "idle (no notes)", 0, [] (Engine&) {} },
        { "Eco: 1 osc, 1 note", 1, [] (Engine& e) { e.p.quality = 0; } },
        { "Normal: 1 osc LP24, 4-note chord", 4, [] (Engine& e) { e.p.fType = 1; } },
        { "Normal: 2 osc + sub, 8-note chord", 8, [] (Engine& e) { e.p.bOn = 1; e.p.bLevel = 0.6f; e.p.sub = 0.4f; e.p.fEnv = 0.5f; } },
        { "Heavy: 2 osc x7 unison, ladder, fx, 8 voices", 8, [] (Engine& e) { e.p.bOn = 1; e.p.bLevel = 0.6f; e.p.uni = 7; e.p.fType = 5; e.p.chorus = 0.4f; e.p.delayMix = 0.3f; e.p.revMix = 0.3f; e.p.lfoRate[0] = 3; e.p.mSrc[0] = sLfo1; e.p.mDst[0] = dPosA; e.p.mAmt[0] = 0.3f; } },
        { "Max: HQ, 16 voices x 7 unison x 2 osc + fx", 16, [] (Engine& e) { e.p.quality = 2; e.p.poly = 16; e.p.bOn = 1; e.p.bLevel = 0.6f; e.p.uni = 7; e.p.fType = 5; e.p.drvMaster = 0.5f; e.p.chorus = 0.4f; e.p.delayMix = 0.3f; e.p.revMix = 0.3f; } },
    };
    for (auto& c : cfgs)
    {
        Engine e; e.prepare (48000, 256); e.setTables (tA.get(), tB.get()); e.p.aS = 1.0f; e.p.aD = 5; e.p.poly = 16; c.f (e);
        std::printf ("  %-52s %6.2f %%\n", c.name, run (e, c.notes, 2.0, 256));
    }
    std::printf ("\n%s\n", fails ? "SOME TESTS FAILED" : "ALL ENGINE TESTS PASSED");
    return fails;
}
