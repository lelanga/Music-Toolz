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
    const auto check = [&] (bool ok, const std::string& what) { std::printf ("%-58s %s\n", what.c_str(), ok ? "ok" : "FAIL"); fails += ! ok; };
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
    // 6. v1.1 features: pitch envelope, MPE per-note bend, tempo-synced delay, sub waves, glide, vibrato
    {
        const auto render = [] (Engine& e, int n, std::vector<float>& L) { std::vector<float> R ((size_t) n); L.assign ((size_t) n, 0.0f); e.render (L.data(), R.data(), n); };
        const auto freq = [] (const std::vector<float>& x, int from, int to) { int z = 0; for (int i = from + 1; i < to; ++i) if (x[(size_t) i - 1] <= 0 && x[(size_t) i] > 0) ++z; return z * 48000.0 / (to - from); };
        auto sine = makeBuiltin (0, 4);
        const auto mk = [&] (Engine& e) { e.prepare (48000, 4096); e.setTables (sine.get(), sine.get()); e.p.aPos = 0; e.p.cutoff = 20000; e.p.fType = 0; e.p.aS = 1; e.p.autoLevel = 0; e.p.volDb = 0; e.p.res = 0; };
        { Engine e; mk (e); e.p.pEnv = 12; e.p.pEnvT = 0.1f; e.noteOn (57, 1.0f); std::vector<float> x; render (e, 4800, x); const double f1 = freq (x, 0, 2400); render (e, 24000, x); const double f2 = freq (x, 20000, 24000);
          std::printf ("  pitch env: %.0f Hz -> %.0f Hz\n", f1, f2); check (f1 > f2 * 1.3 && std::fabs (f2 - 220.0) < 6.0, "pitch envelope sweeps down to the note pitch"); }
        { Engine e; mk (e); e.p.mpe = 1; e.p.mpeBend = 12; e.noteOn (57, 1.0f, 2); e.noteOn (64, 1.0f, 3); e.setPitchBend (2, 1.0f); std::vector<float> x; render (e, 8000, x);
          // chan 2 note (A3) bent +12 st = 440 Hz; chan 3 note E4 (329.6) untouched. Check via separate engines for clean measurement
          Engine a; mk (a); a.p.mpe = 1; a.p.mpeBend = 12; a.noteOn (57, 1.0f, 2); a.setPitchBend (2, 1.0f); std::vector<float> xa; render (a, 30000, xa);
          Engine b; mk (b); b.p.mpe = 1; b.p.mpeBend = 12; b.noteOn (57, 1.0f, 2); b.noteOn (64, 1.0f, 3); b.setPitchBend (3, 1.0f); std::vector<float> xb; render (b, 8000, xb);
          const double fa = freq (xa, 2000, 30000); std::printf ("  MPE bend: ch2 note bent to %.0f Hz\n", fa); check (std::fabs (fa - 440.0) < 8.0, "MPE: per-note pitch bend on member channel");
          Engine c; mk (c); c.p.mpe = 1; c.p.mpeBend = 12; c.noteOn (57, 1.0f, 2); c.noteOn (64, 1.0f, 3); c.setPitchBend (3, 1.0f); c.noteOff (64, 3); std::vector<float> xc; render (c, 24000, xc);
          check (c.activeVoices() >= 1, "MPE: note-off only releases the matching channel's note"); (void) x; (void) xb; }
        { Engine e; mk (e); e.p.glide = 200; e.p.glideMode = 0; e.noteOn (57, 1.0f); std::vector<float> x; render (e, 4800, x); e.noteOn (69, 1.0f); render (e, 2400, x); const double f1 = freq (x, 0, 1200); render (e, 24000, x); const double f2 = freq (x, 20000, 24000);
          std::printf ("  glide: %.0f Hz -> %.0f Hz\n", f1, f2); check (f1 < 800.0 && f1 > 200.0 && std::fabs (f2 - 440.0) < 14.0, "glide slides from the previous note to the new one"); }
        { Engine e; mk (e); e.p.vibD = 100; e.p.vibR = 6; e.p.vibF = 0; e.noteOn (57, 1.0f); std::vector<float> x; render (e, 48000, x); double lo = 1e9, hi = 0; for (int w = 0; w < 40; ++w) { const double f = freq (x, w * 1000, w * 1000 + 1000); lo = std::min (lo, f); hi = std::max (hi, f); }
          check (hi - lo > 6.0, "vibrato modulates pitch (range " + std::string (std::to_string ((int) (hi - lo))) + " Hz)"); }
        { Engine e; mk (e); e.p.dlySync = 9 /* 1/8 */; e.bpm = 120; e.p.delayMix = 1.0f; e.p.delayFb = 0; e.p.aA = 0.001f; e.p.aD = 0.01f; e.p.aS = 0; e.p.aR = 0.01f; e.noteOn (60, 1.0f); std::vector<float> x; render (e, 24000, x);
          int first = -1, echo = -1; const auto burst = [&] (int i) { double s = 0; for (int k = 0; k < 64; ++k) s += std::fabs (x[(size_t) (i + k)]); return s > 0.5; };
          for (int i = 0; i + 64 < 24000; i += 32) if (burst (i)) { if (first < 0) first = i; else if (i > first + 2000 && echo < 0) echo = i; }
          std::printf ("  tempo-synced delay: echo at %.1f ms\n", (echo - first) / 48.0); check (echo > 0 && std::fabs ((echo - first) / 48.0 - 250.0) < 12.0, "delay sync 1/8 at 120 BPM = 250 ms"); }
        { for (int w = 0; w < 4; ++w) { Engine e; mk (e); e.p.sub = 1; e.p.aLevel = 0; e.p.subWave = w; e.p.subOct = w & 1; for (int n = 0; n < 6; ++n) e.noteOn (36 + 12 * n, 1.0f);
            std::vector<float> x; bool ok = true; for (int b = 0; b < 20; ++b) { render (e, 512, x); for (float v : x) ok &= std::isfinite (v) && std::fabs (v) <= 1.0f; } check (ok, std::string ("sub wave ") + kSubWaves[w] + " finite and bounded"); } }
        { Engine e; mk (e); e.p.lfoSync[0] = 6 /* 1/4 */; e.bpm = 120; e.havePpq = true; e.ppq = 0.0; std::vector<float> x; render (e, 480, x); const double p0 = e.ppq; render (e, 24000, x);
          check (std::fabs ((e.ppq - p0) - 0.5 * 120 / 60.0 * 1.0) < 0.05, "engine advances host PPQ for synced LFOs"); }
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
