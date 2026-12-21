#pragma once
// EEzy Log Drum DSP core (original code): log drum voices (phase-modulated body, sub, wood partial, knock noise,
// optional user sample), pitch drop, tail bend, smart glide, talking formant filter, drive, EQ, spread, ping-pong
// echo, width, auto gain and a safe output stage. No allocation or locks in process(); disabled stages are skipped.
#include "EEzyDsp.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ld
{
struct Sample
{
    std::vector<float> d;         // mono
    double rate = 44100.0;
    float rootHz = 0.0f;          // detected fundamental (0 = unknown, plays at original speed for the root note)
    juce::String name;
};

struct Params
{
    float shape = 0.15f, sub = 0.45f, fmAmt = 0.35f, fmRatio = 2.0f, fmDec = 90.0f, wood = 0.2f, woodDec = 40.0f;
    float pDrop = 10.0f, pTime = 30.0f, bend = 0.0f, bendTime = 400.0f;
    int glideMode = 1; float glide = 80.0f; bool smartGlide = true; int voiceMode = 0; float bendRange = 2.0f;
    float aA = 0.5f, aD = 380.0f, aS = 0.0f, aR = 120.0f, velSens = 0.6f;
    float knock = 0.3f, knockHz = 1800.0f, knockDec = 8.0f, smpLvl = 0.0f, smpTune = 0.0f;
    float cutoff = 9000.0f, res = 0.15f, fEnv = 0.2f, fDec = 120.0f, talk = 0.0f, talkTime = 180.0f;
    int drvType = 0; float drive = 0.25f, hpf = 25.0f, subDb = 0.0f, airDb = 0.0f;
    int pattern = 0, patRate = 0; float swing = 0.2f;
    int keyMode = 0, keyRoot = 5, keyScale = 2, range = 0; float human = 0.1f;
    float dlyMix = 0.0f; int dlyTime = 2; float dlyFb = 0.35f, spread = 0.2f;
    float width = 1.0f; bool monoBass = true, autoGain = false; float outDb = 0.0f;
    float bpm = 112.0f; // from the host
};

// ---- note helpers ------------------------------------------------------------------------------------------------
inline int snapNote (int n, int root, int scale)
{
    static const int masks[4] = { 0xFFF, 0xAB5, 0x5AD, 0x4A9 }; // chromatic, major, natural minor, minor pentatonic
    const int mask = masks[juce::jlimit (0, 3, scale)];
    for (int d = 0; d <= 6; ++d)                                 // nearest scale note, ties go down
    {
        if (mask & (1 << (((n - d - root) % 12 + 12) % 12))) return n - d;
        if (mask & (1 << (((n + d - root) % 12 + 12) % 12))) return n + d;
    }
    return n;
}
// Bass Range guard: folds notes by octaves into a two-octave window so any played melody sits in log drum range.
inline int foldRange (int n, int range)
{
    static const int lo[4] = { 0, 28, 33, 40 };                 // Off, Deep (E1), Classic (A1), High (E2)
    if (range <= 0) return n;
    const int l = lo[juce::jlimit (0, 3, range)];
    while (n < l) n += 12;
    while (n > l + 23) n -= 12;
    return n;
}

// ---- patterns: 16 steps, "." rest, number = semitone offset, "s" slide, "!" accent -----------------------------------
struct Step { int semi = 0; bool on = false, slide = false, accent = false; };
using Pattern = std::array<Step, 16>;
inline const std::vector<Pattern>& patterns()
{
    static const std::vector<Pattern> v = []
    {
        static const char* src[] = {
            "0! . . 0 . . 7s . 0! . . 0 . 3s . .",          // Walk
            "0! . 0 . 12s . 0 . 0! . 0 . 7s . 5s .",        // Bounce
            "0! . . 0 0 . 0 . 0! . . 0 0 . 10s .",          // Gwara Roll
            "0! . . . . . 0s . -2s . . . 0! . . .",         // Deep Glide
            "0! 0 . 0 . 3s 5s . 0! . 0 . 7s . 5 3s",        // Talker
            "0! . . . . . . . 0! . . 7s . . . .",           // Sparse
            "0! . 3 . 5s . 7 . 0! . . 3 . 5s 3s .",         // School Run
            "0! . 12 . 0 . 12s . 0! . 12 . 7 . 12s .",      // Octave Jump
        };
        std::vector<Pattern> out;
        for (auto* s : src)
        {
            Pattern p {};
            const auto toks = juce::StringArray::fromTokens (s, " ", "");
            for (int i = 0; i < 16 && i < toks.size(); ++i)
            {
                const auto t = toks[i];
                if (t == ".") continue;
                p[(size_t) i].on = true;
                p[(size_t) i].slide = t.containsChar ('s');
                p[(size_t) i].accent = t.containsChar ('!');
                p[(size_t) i].semi = t.retainCharacters ("-0123456789").getIntValue();
            }
            out.push_back (p);
        }
        return out;
    }();
    return v;
}

// ---- small DSP blocks ---------------------------------------------------------------------------------------------
// sin(2*pi*x) for any x, 9th-order odd polynomial on a folded quarter wave (|error| < 4e-6).
inline float fastSin (double x) noexcept
{
    double t = x - std::floor (x + 0.5);           // -0.5..0.5
    if (t > 0.25) t = 0.5 - t; else if (t < -0.25) t = -0.5 - t;
    const double y = t * 6.283185307179586, y2 = y * y;
    return (float) (y * (1.0 + y2 * (-1.0 / 6 + y2 * (1.0 / 120 + y2 * (-1.0 / 5040 + y2 * (1.0 / 362880))))));
}

struct Svf // TPT state-variable filter
{
    float ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1;
    void set (double hz, double q, double fs) noexcept
    {
        const double g = std::tan (juce::MathConstants<double>::pi * juce::jlimit (10.0, fs * 0.45, hz) / fs);
        k = (float) (1.0 / juce::jmax (0.3, q));
        a1 = (float) (1.0 / (1.0 + g * (g + k))); a2 = (float) g * a1; a3 = (float) g * a2;
    }
    void reset() noexcept { ic1 = ic2 = 0; }
    void tick (float v0, float& lp, float& bp) noexcept
    {
        const float v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; bp = v1; lp = v2;
    }
};

inline float safeOut (float x) noexcept
{
    if (! std::isfinite (x)) return 0.0f;
    const float a = std::abs (x);
    if (a <= 0.9f) return x;
    return std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f), x); // soft knee, never above 0 dBFS
}

inline double noteHz (double n) noexcept { return 440.0 * std::exp2 ((n - 69.0) / 12.0); }

// ---- the engine ---------------------------------------------------------------------------------------------------
class Core
{
public:
    static constexpr int kVoices = 6, kCtl = 8;

    void prepare (double sr)
    {
        fs = sr; inv = 1.0 / sr;
        const size_t len = (size_t) (sr * 2.2) + 8;
        dlL.assign (len, 0.0f); dlR.assign (len, 0.0f);
        reset();
        dirty = true;
    }
    void reset() noexcept
    {
        for (auto& v : voices) v = Voice {};
        std::fill (dlL.begin(), dlL.end(), 0.0f); std::fill (dlR.begin(), dlR.end(), 0.0f);
        dlW = 0; dlPos = -1; fbLpL = fbLpR = fbHpL = fbHpR = fbInHp = 0;
        hp.reset(); low.reset(); air.reset(); ap1.reset(); ap2.reset(); sideHp.reset(); sideHp2.reset(); spreadHp.reset();
        pIn = pOut = 0; agGain = agTarget = 1.0f; held = 0; lastNote = -1; age = 0;
        for (auto& m : mapped) m = -1;
    }
    void setSample (const Sample* s) noexcept { if (s != smp) { smp = s; for (auto& v : voices) v.sOn = false; } }
    void setParams (const Params& np) noexcept
    {
        if (dirty || ne (np.hpf, p.hpf) || ne (np.subDb, p.subDb) || ne (np.airDb, p.airDb)) dirty = true;
        p = np;
        if (dirty) { updateFilters(); dirty = false; }
    }
    void setPitchBend (float norm) noexcept { bendNorm = juce::jlimit (-1.0f, 1.0f, norm); }   // -1..1
    void setModWheel (float v) noexcept { wheel = juce::jlimit (0.0f, 1.0f, v); }
    bool isActive() const noexcept { for (auto& v : voices) if (v.active) return true; return false; }
    float pitchOfVoice0() const noexcept { return (float) voices[0].pitch; }
    int heldCount() const noexcept { return held; }

    // slide: force a glide from the previous note (pattern slides). accent: restrike at full velocity.
    void noteOn (int note, float vel, bool slide = false) noexcept
    {
        note = juce::jlimit (0, 127, note);
        int n = note;
        if (p.keyMode == 1) n = snapNote (n, p.keyRoot, p.keyScale);
        n = juce::jlimit (0, 127, foldRange (n, p.range));
        const bool wasHeld = held > 0;
        if (mapped[(size_t) note] < 0 && held < (int) stack.size()) stack[(size_t) held++] = note;
        mapped[(size_t) note] = n;
        vel = juce::jlimit (0.0f, 1.0f, vel * (1.0f + (rnd() - 0.5f) * 0.3f * p.human));

        if (p.voiceMode == 2) // poly
        {
            Voice* v = &voices[0];
            for (auto& c : voices) { if (! c.active) { v = &c; break; } if (c.age < v->age) v = &c; }
            const bool g = p.glideMode == 2 && lastNote >= 0;
            start (*v, note, n, vel, true, g || slide, g || slide ? (double) mappedLast : (double) n);
        }
        else
        {
            auto& v = voices[0];
            const bool glideNow = v.active && (slide || p.glideMode == 2 || (p.glideMode == 1 && wasHeld));
            const bool retrig = ! (p.voiceMode == 1 && wasHeld && v.active);
            start (v, note, n, vel, retrig, glideNow, v.pitchBase);
        }
        lastNote = note; mappedLast = n;
    }
    void noteOff (int note) noexcept
    {
        if (! juce::isPositiveAndBelow (note, 128) || mapped[(size_t) note] < 0) return;
        mapped[(size_t) note] = -1;
        // remove from the held stack
        int w = 0;
        for (int i = 0; i < held; ++i) if (stack[(size_t) i] != note) stack[(size_t) w++] = stack[(size_t) i];
        held = w;
        if (p.voiceMode == 2)
        {
            for (auto& v : voices) if (v.active && v.src == note && v.gate) release (v);
            return;
        }
        auto& v = voices[0];
        if (! v.active || v.src != note) return;
        if (held > 0) // mono: glide back to the last still-held note without a restrike
        {
            const int back = stack[(size_t) held - 1];
            v.src = back; v.target = mapped[(size_t) back];
            if (p.glideMode == 0) { v.pitchBase = v.target; v.glideK = 0; } else setGlide (v, std::abs (v.target - v.pitchBase));
            return;
        }
        release (v);
    }
    void allNotesOff() noexcept
    {
        for (auto& m : mapped) m = -1;
        held = 0;
        for (auto& v : voices) if (v.active) release (v);
    }

    // Renders into outL/outR (overwritten). peakPre: voice level before the FX chain; peakL/R: output peaks.
    void process (float* outL, float* outR, int n, float& peakPre, float& peakL, float& peakR) noexcept
    {
        const bool useDrive = p.drive > 0.005f, useHp = p.hpf > 21.0f, useLow = std::abs (p.subDb) > 0.1f, useAir = std::abs (p.airDb) > 0.1f;
        const bool useSpread = p.spread > 0.005f, useDly = p.dlyMix > 0.005f;
        const bool useWidth = std::abs (p.width - 1.0f) > 0.005f || p.monoBass;
        const float g = 1.0f + p.drive * 11.0f, gNorm = 1.0f / eezy::rtanh (g);
        const float foldG = 1.0f + p.drive * 3.0f;
        const float outGain = std::pow (10.0f, p.outDb / 20.0f);
        const float agK = 1.0f - std::exp (-(float) inv / 1.5f);
        const float fbLpK = 1.0f - std::exp (-6.2831853f * 4500.0f * (float) inv), fbHpK = 1.0f - std::exp (-6.2831853f * 220.0f * (float) inv);
        static const float dlyBeats[4] = { 0.25f, 0.5f, 0.75f, 1.0f };
        const double dlyTarget = juce::jlimit (16.0, (double) dlL.size() - 4.0, 60.0 / juce::jlimit (40.0, 300.0, (double) p.bpm) * dlyBeats[juce::jlimit (0, 3, p.dlyTime)] * fs);
        if (dlPos < 0) dlPos = dlyTarget;
        float pkL = 0, pkR = 0, pkP = 0;

        for (int i = 0; i < n; ++i)
        {
            float x = 0.0f;
            for (auto& v : voices) if (v.active) x += voice (v);
            const float pre = x * x;
            pkP = juce::jmax (pkP, std::abs (x));

            if (useDrive)
            {
                if (p.drvType == 0) x = eezy::rtanh (x * g) * gNorm;
                else if (p.drvType == 1) { const float u = juce::jlimit (-1.0f, 1.0f, x * g * 0.6f); x = (u - u * u * u * (1.0f / 3.0f)) * 1.5f; }
                else x = fastSin (0.25 * juce::jlimit (-4.0f, 4.0f, x * foldG));
            }
            if (useHp) x = hp.process (x);
            if (useLow) x = low.process (x);
            if (useAir) x = air.process (x);

            float l = x, r = x;
            if (useSpread) // complementary all-pass decorrelation: the mono sum stays exactly 2x
            {
                const float s = 0.5f * (ap2.process (ap1.process (x)) - x) * p.spread;
                const float hs = spreadHp.process (s); // keep the lows centred
                l = x + hs; r = x - hs;
            }
            if (useDly)
            {
                dlPos += (dlyTarget - dlPos) * 0.0005;
                const size_t len = dlL.size();
                double rp = (double) dlW - dlPos; while (rp < 0) rp += (double) len;
                const size_t i0 = (size_t) rp % len, i1 = (i0 + 1) % len; const float fr = (float) (rp - std::floor (rp));
                const float dl = dlL[i0] + fr * (dlL[i1] - dlL[i0]), dr = dlR[i0] + fr * (dlR[i1] - dlR[i0]);
                // feedback is band-limited (220 Hz..4.5 kHz) so echoes never muddy the sub
                fbLpL += fbLpK * (dl - fbLpL); fbHpL += fbHpK * (fbLpL - fbHpL);
                fbLpR += fbLpK * (dr - fbLpR); fbHpR += fbHpK * (fbLpR - fbHpR);
                const float in = 0.5f * (l + r);
                const float inHp = in - (fbInHp += fbHpK * (in - fbInHp));
                dlL[dlW] = inHp + p.dlyFb * (fbLpR - fbHpR);
                dlR[dlW] = p.dlyFb * (fbLpL - fbHpL);
                dlW = (dlW + 1) % len;
                l += p.dlyMix * dl; r += p.dlyMix * dr;
            }
            if (useWidth)
            {
                const float m = 0.5f * (l + r);
                float sd = 0.5f * (l - r);
                if (p.monoBass) sd = sideHp2.process (sideHp.process (sd)); // 24 dB/oct: everything below ~120 Hz is mono
                sd *= p.width;
                l = m + sd; r = m - sd;
            }
            if (p.autoGain)
            {
                pIn += agK * (pre - pIn); pOut += agK * (0.5f * (l * l + r * r) - pOut);
                if (pIn > 1.0e-7f && pOut > 1.0e-8f) agTarget = juce::jlimit (0.25f, 4.0f, std::sqrt (pIn / pOut));
                agGain += 0.0005f * (agTarget - agGain);
                l *= agGain; r *= agGain;
            }
            l = safeOut (l * outGain); r = safeOut (r * outGain);
            pkL = juce::jmax (pkL, std::abs (l)); pkR = juce::jmax (pkR, std::abs (r));
            outL[i] = l; outR[i] = r;
        }
        peakPre = pkP; peakL = pkL; peakR = pkR;
        if (! std::isfinite (fbLpL + fbLpR + pIn + pOut + (float) (sideHp.z1 + spreadHp.z1))) { sideHp.reset(); sideHp2.reset(); spreadHp.reset(); fbLpL = fbLpR = fbHpL = fbHpR = fbInHp = 0; pIn = pOut = 0; agGain = 1; std::fill (dlL.begin(), dlL.end(), 0.0f); std::fill (dlR.begin(), dlR.end(), 0.0f); }
    }
    bool echoTail() const noexcept { return p.dlyMix > 0.005f; }

    // Offline render of one note (plus a glide note when Glide is on) for the editor preview.
    static void renderPreview (const Params& in, const Sample* s, float* peaks, float* pitch, int points, float seconds, double rate = 24000.0)
    {
        Params q = in; q.human = 0; q.dlyMix = 0; q.autoGain = false; q.keyMode = 0; q.range = 0; q.voiceMode = 0;
        Core c; c.prepare (rate); c.setSample (s); c.setParams (q);
        const int total = (int) (seconds * rate), per = juce::jmax (1, total / points);
        const bool second = q.glideMode > 0 && q.glide > 5.0f;
        c.noteOn (45, 0.9f);
        std::vector<float> l ((size_t) per), r ((size_t) per);
        for (int k = 0; k < points; ++k)
        {
            if (second && k == points * 45 / 100) c.noteOn (50, 0.8f, true);
            float a, b, e; c.process (l.data(), r.data(), per, e, a, b);
            peaks[k] = juce::jmax (a, b); pitch[k] = c.pitchOfVoice0();
        }
        // envelope view: sliding max over ~1.5 periods so single cycles do not look jagged
        const int w = juce::jlimit (1, 12, (int) std::ceil (1.5 * rate / 110.0 / per));
        std::vector<float> src (peaks, peaks + points);
        for (int k = 0; k < points; ++k) { float m = 0; for (int j = juce::jmax (0, k - w); j <= juce::jmin (points - 1, k + w); ++j) m = juce::jmax (m, src[(size_t) j]); peaks[k] = m; }
    }

private:
    struct Voice
    {
        bool active = false, gate = false, sOn = false; int src = -1, stage = 0; long age = 0;
        double pitchBase = 45, target = 45, glideK = 0, pitch = 45;
        double ph = 0, phM = 0, phS = 0, phW = 0, inc = 0, incM = 0, incW = 0, sPos = 0, sInc = 0;
        float amp = 0, attInc = 1, aDecK = 0, aRelK = 0, sus = 0;
        float pe = 0, peK = 0, be = 0, beK = 0, fe = 0, feK = 0, te = 0, teK = 0, ke = 0, keK = 0, we = 0, weK = 0, fme = 0, fmeK = 0;
        float vel = 1, gain = 1, fmIdx = 0, knockG = 0, detune = 0, flp = 0, fbp = 0, talkMix = 0;
        int ctl = 0; uint32_t rng = 0x9E3779B9u;
        Svf filt, f1, f2, kbp; bool useFilt = false;
    };

    static bool ne (float a, float b) noexcept { return std::abs (a - b) > 1.0e-6f; }
    float rnd() noexcept { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) * (1.0f / 16777216.0f); }
    float kOf (float ms) const noexcept { return std::exp (-1.0f / juce::jmax (1.0f, ms * 0.001f * (float) fs)); }

    void setGlide (Voice& v, double interval) noexcept
    {
        double t = p.glide;
        if (p.smartGlide) t *= juce::jlimit (0.45, 1.15, 1.2 - 0.045 * interval); // bigger leaps glide faster, steps glide smoother
        v.glideK = std::exp (-4.6 * kCtl / juce::jmax (1.0, t * 0.001 * fs));
    }

    void start (Voice& v, int src, int n, float vel, bool retrig, bool glideNow, double from) noexcept
    {
        v.src = src; v.target = n; v.age = ++age; v.gate = true;
        if (glideNow && v.active) { v.pitchBase = from; setGlide (v, std::abs (n - from)); }
        else { v.pitchBase = n; v.glideK = 0; }
        if (! retrig && v.active) return;
        const bool wasActive = v.active;
        v.active = true; v.stage = 1;
        v.vel = vel;
        v.gain = 1.0f - p.velSens * (1.0f - vel);
        // restrikes keep the oscillator phase (no click); a fresh voice starts at zero phase for a clean thump
        if (! wasActive) { v.ph = v.phM = v.phS = v.phW = 0; v.amp = 0; v.filt.reset(); v.f1.reset(); v.f2.reset(); v.kbp.reset(); }
        v.attInc = (float) (1.0 / juce::jmax (1.0, p.aA * 0.001 * fs));
        const float hum = 1.0f + (rnd() - 0.5f) * 0.16f * p.human;
        v.aDecK = kOf (p.aD * hum / 4.6f); v.aRelK = kOf (p.aR / 4.6f); v.sus = p.aS;
        v.pe = (glideNow && p.smartGlide) ? 0.35f : 1.0f; v.peK = kOf (p.pTime / 4.6f);   // slid notes get a softer drop
        v.be = 1.0f; v.beK = kOf (p.bendTime / 4.6f);
        v.fe = 1.0f; v.feK = kOf (p.fDec / 4.6f);
        v.te = 1.0f; v.teK = kOf (p.talkTime / 4.6f);
        v.ke = 1.0f; v.keK = kOf (p.knockDec / 2.3f);
        v.we = 1.0f; v.weK = kOf (p.woodDec / 4.6f);
        v.fme = 1.0f; v.fmeK = kOf (p.fmDec / 4.6f);
        v.fmIdx = p.fmAmt * p.fmAmt * 4.5f * (1.0f - 0.4f * p.velSens * (1.0f - vel));
        v.knockG = p.knock * 1.6f * (0.4f + 0.6f * (p.velSens > 0 ? vel : 1.0f)) * ((glideNow && p.smartGlide) ? 0.5f : 1.0f);
        v.detune = (rnd() - 0.5f) * 0.2f * p.human;    // +-10 cents at 100 %
        v.kbp.set (p.knockHz, 1.4, fs);
        v.useFilt = p.cutoff < 19000.0f || p.fEnv > 0.001f || p.res > 0.02f;
        v.talkMix = 0;
        v.rng = v.rng * 747796405u + (uint32_t) age * 2891336453u + 1u;
        v.ctl = 0;
        if (smp != nullptr && ! smp->d.empty() && p.smpLvl > 0.001f) { v.sOn = true; v.sPos = 0; } else v.sOn = false;
    }
    void release (Voice& v) noexcept { v.gate = false; v.stage = 3; }

    void control (Voice& v) noexcept
    {
        v.pitchBase = v.target + (v.pitchBase - v.target) * v.glideK;
        const float bendSemis = bendNorm * p.bendRange;
        v.pitch = v.pitchBase + p.pDrop * v.pe + p.bend * (1.0f - v.be) + bendSemis + v.detune;
        const double hz = noteHz (v.pitch);
        v.inc = hz * inv; v.incM = hz * p.fmRatio * inv; v.incW = juce::jmin (0.45, hz * 2.76 * inv);
        if (v.sOn) v.sInc = smp->rate * inv * std::exp2 (p.smpTune / 12.0) * (smp->rootHz > 10.0f ? hz / smp->rootHz : std::exp2 ((v.pitch - 45.0) / 12.0));
        if (v.useFilt)
        {
            const double fc = p.cutoff * std::exp2 (p.fEnv * 5.0 * v.fe);
            v.filt.set (fc, 0.6 + p.res * 7.0, fs);
        }
        const float t = juce::jlimit (0.0f, 1.0f, p.talk + wheel);
        v.talkMix = t;
        if (t > 0.001f)
        {
            const double e = v.te;   // 'aah' -> 'ooh' as the envelope falls: the talking-drum mouth closing
            v.f1.set (320.0 + 520.0 * e, 4.0, fs);
            v.f2.set (760.0 + 560.0 * e, 5.0, fs);
        }
        // control-rate envelopes (pitch, bend, filter, talk)
        const float kk = (float) kCtl;
        v.pe *= std::pow (v.peK, kk); v.be *= std::pow (v.beK, kk); v.fe *= std::pow (v.feK, kk); v.te *= std::pow (v.teK, kk);
    }

    float voice (Voice& v) noexcept
    {
        if (v.ctl-- <= 0) { control (v); v.ctl = kCtl - 1; }
        // amplitude
        if (v.stage == 1) { v.amp += v.attInc; if (v.amp >= 1.0f) { v.amp = 1.0f; v.stage = 2; } }
        else if (v.stage == 2) v.amp = v.sus + (v.amp - v.sus) * v.aDecK;
        else if (v.stage == 3) v.amp *= v.aRelK;
        if ((v.stage == 3 || (v.stage == 2 && v.sus < 1.0e-4f)) && v.amp < 2.0e-5f) { v.active = false; v.sOn = false; return 0.0f; }
        v.fme *= v.fmeK; v.ke *= v.keK; v.we *= v.weK;

        // phase-modulated body with sine -> triangle -> rounded square morph
        v.phM += v.incM; v.phM -= std::floor (v.phM);
        const double mod = (double) fastSin (v.phM) * v.fmIdx * v.fme * 0.159154943;
        v.ph += v.inc; v.ph -= std::floor (v.ph);
        const double bp = v.ph + mod;
        const float s = fastSin (bp);
        float body = s;
        if (p.shape > 0.005f)
        {
            const double f = bp + 0.25 - std::floor (bp + 0.25);
            const float tri = 1.0f - 4.0f * (float) std::abs (f - 0.5);
            if (p.shape <= 0.5f) body = s + (tri - s) * (p.shape * 2.0f);
            else { const float sq = eezy::rtanh (s * 3.0f) * 1.0049f; body = tri + (sq - tri) * ((p.shape - 0.5f) * 2.0f); }
        }
        float x = body * (1.0f - 0.35f * p.sub);
        if (p.sub > 0.005f) { v.phS += v.inc; v.phS -= std::floor (v.phS); x += fastSin (v.phS) * p.sub * 0.8f; }
        if (p.wood > 0.005f && v.we > 1.0e-4f) { v.phW += v.incW; v.phW -= std::floor (v.phW); x += fastSin (v.phW) * p.wood * 0.6f * v.we; }
        if (v.knockG > 0.0f && v.ke > 1.0e-4f)
        {
            v.rng ^= v.rng << 13; v.rng ^= v.rng >> 17; v.rng ^= v.rng << 5;
            const float nz = (float) (int32_t) v.rng * 4.656613e-10f;
            float lp, bpo; v.kbp.tick (nz, lp, bpo);
            x += bpo * v.knockG * v.ke;
        }
        if (v.sOn)
        {
            const auto& d = smp->d;
            const size_t i0 = (size_t) v.sPos;
            if (i0 + 1 < d.size())
            {
                const float fr = (float) (v.sPos - (double) i0);
                x += (d[i0] + fr * (d[i0 + 1] - d[i0])) * p.smpLvl;
                v.sPos += v.sInc;
            }
            else v.sOn = false;
        }
        if (v.useFilt) { float lp, b; v.filt.tick (x, lp, b); x = lp; }
        if (v.talkMix > 0.001f)
        {
            float l1, b1, l2, b2; v.f1.tick (x, l1, b1); v.f2.tick (x, l2, b2);
            x += v.talkMix * ((b1 * 1.5f + b2 * 0.9f) - x * 0.55f);
        }
        float y = x * v.amp * v.gain * 0.7f;
        if (! std::isfinite (y)) { v.filt.reset(); v.f1.reset(); v.f2.reset(); v.kbp.reset(); v.active = false; return 0.0f; }
        return y;
    }

    void updateFilters()
    {
        hp.highPass (p.hpf, fs);
        // low shelf at 80 Hz and high shelf at 6 kHz (RBJ)
        const auto shelf = [this] (eezy::Biquad& b, double f, double db, bool high)
        {
            const double A = std::pow (10.0, db / 40.0), w = eezy::Biquad::w0 (f, fs), cs = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sa = 2.0 * std::sqrt (A) * al;
            if (high) b.set (A * ((A + 1) + (A - 1) * cs + sa), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - sa), (A + 1) - (A - 1) * cs + sa, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - sa);
            else b.set (A * ((A + 1) - (A - 1) * cs + sa), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - sa), (A + 1) + (A - 1) * cs + sa, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - sa);
        };
        shelf (low, 80.0, p.subDb, false); shelf (air, 6000.0, p.airDb, true);
        ap1.allPass (420.0, fs, 0.6); ap2.allPass (1700.0, fs, 0.6);
        sideHp.highPass (120.0, fs); sideHp2.highPass (120.0, fs); spreadHp.highPass (160.0, fs);
    }

    double fs = 48000.0, inv = 1.0 / 48000.0;
    Params p;
    bool dirty = true;
    std::array<Voice, kVoices> voices {};
    std::array<int, 128> mapped {};
    std::array<int, 16> stack {};
    int held = 0, lastNote = -1, mappedLast = 45;
    long age = 0;
    const Sample* smp = nullptr;
    float bendNorm = 0, wheel = 0;
    uint32_t seed = 12345u;
    eezy::Biquad hp, low, air, ap1, ap2, sideHp, sideHp2, spreadHp;
    std::vector<float> dlL, dlR; size_t dlW = 0; double dlPos = -1;
    float fbLpL = 0, fbLpR = 0, fbHpL = 0, fbHpR = 0, fbInHp = 0;
    float pIn = 0, pOut = 0, agGain = 1, agTarget = 1;
};
} // namespace ld
