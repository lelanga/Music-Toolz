// EEzy Synth engine (original code). Pure C++17, no allocation or locks on the audio thread, no JUCE dependency.
// CPU design: mip-mapped band-limited wavetables (no oversampling needed), 32-bit fixed-point phase accumulators,
// control-rate modulation (every kCtl samples), idle-voice skipping, per-patch work skipping (disabled oscillators,
// effects and sub/noise cost nothing), voice limit + cheapest-voice stealing.
#pragma once
#include "Wavetable.h"
#include <atomic>
#include <cstring>

namespace es
{
constexpr int kMaxVoices = 16, kMaxUni = 7, kSlots = 6, kMacros = 4, kMacroTargets = 3;

enum Dst { dNone, dCutoff, dRes, dPosA, dPosB, dPitch, dLevel, dPan, dDetune, dDrive, dChorus, dDelay, dReverb, kNumDst };
enum Src { sNone, sLfo1, sLfo2, sEnvF, sEnvA, sVel, sWheel, sKey, sRand, sMac1, sMac2, sMac3, sMac4, sPress, sSlide, kNumSrc };
inline const char* const kDstNames[kNumDst] = { "None", "Cutoff", "Resonance", "Osc A Position", "Osc B Position", "Pitch", "Level", "Pan", "Unison Detune",
                                                 "Filter Drive", "Chorus Mix", "Delay Mix", "Reverb Mix" };
inline const char* const kSrcNames[kNumSrc] = { "None", "LFO 1", "LFO 2", "Filter Env", "Amp Env", "Velocity", "Mod Wheel", "Key Track", "Random",
                                                 "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Pressure (MPE)", "Slide (MPE)" };
inline const char* const kFilterNames[6] = { "LP 12", "LP 24", "HP 12", "Band", "Notch", "Ladder" };
inline const char* const kLfoShapes[5] = { "Sine", "Triangle", "Saw", "Square", "Sample&Hold" };
inline const char* const kSubWaves[4] = { "Sine", "Triangle", "Square", "Saw" };
inline const char* const kSubOcts[2] = { "-1 oct", "-2 oct" };
inline const char* const kGlideModes[2] = { "Always", "Legato" };
// Tempo sync divisions: index 0 = free; length in quarter-note beats.
constexpr int kNumSync = 16;
inline const char* const kSyncNames[kNumSync] = { "Free", "4 bars", "2 bars", "1/1", "1/2", "1/2.", "1/4", "1/4.", "1/4T", "1/8", "1/8.", "1/8T", "1/16", "1/16.", "1/16T", "1/32" };
inline constexpr double kSyncBeats[kNumSync] = { 0, 16, 8, 4, 2, 3, 1, 1.5, 2.0 / 3.0, 0.5, 0.75, 1.0 / 3.0, 0.25, 0.375, 1.0 / 6.0, 0.125 };

inline float fastTanh (float x) noexcept { x = std::max (-3.0f, std::min (3.0f, x)); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }

struct Params
{
    int aSrc = 0, bOn = 0; // aSrc: 0 wavetable / 1 sample
    float aPos = 0, aLevel = 0.8f, aTune = 0, aFine = 0;
    float bPos = 0, bLevel = 0, bTune = 0, bFine = 0;
    int uni = 1; float uniDetune = 18, uniSpread = 0.6f;
    float sub = 0, noise = 0; int subWave = 0, subOct = 0;
    int fType = 1; float cutoff = 9000, res = 0.15f, drive = 0, fEnv = 0, keytrack = 0;
    float aA = 0.004f, aD = 0.3f, aS = 0.8f, aR = 0.25f, eA = 0.01f, eD = 0.4f, eS = 0.0f, eR = 0.3f;
    float lfoRate[2] { 2.0f, 0.5f }; int lfoShape[2] { 0, 1 }, lfoSync[2] { 0, 0 };
    int mSrc[kSlots] {}, mDst[kSlots] {}; float mAmt[kSlots] {};
    int poly = 8, mono = 0, glideMode = 0, mpe = 0, dlySync = 0; float glide = 0, bend = 2, pEnv = 0, pEnvT = 0.15f, vibD = 0, vibR = 5.0f, vibF = 0.3f, mpeBend = 48, mpeP = 0.4f, mpeS = 0.5f;
    float drvMaster = 0, chorus = 0, delayMix = 0, delayTime = 320, delayFb = 0.35f, revMix = 0, revSize = 0.5f;
    float width = 100, bassMono = 0, volDb = -6; int autoLevel = 1, quality = 1;
};
struct MacroMap { int dst[kMacroTargets] {}; float amt[kMacroTargets] {}; };

struct Env
{
    enum St { Idle, Atk, Dec, Sus, Rel } st = Idle;
    float v = 0, atkStep = 0.01f, dc = 0.999f, rc = 0.999f, sus = 1.0f;
    void set (float a, float d, float s, float r, double sr)
    {
        atkStep = (float) (1.0 / (std::max (a, 0.0007f) * sr));
        dc = (float) std::exp (-6.9 / (std::max (d, 0.002f) * sr)); rc = (float) std::exp (-6.9 / (std::max (r, 0.002f) * sr)); sus = s;
    }
    void gate (bool on) { if (on) st = Atk; else if (st != Idle) st = Rel; }
    float tick() noexcept
    {
        switch (st)
        {
            case Atk: v += atkStep; if (v >= 1.0f) { v = 1.0f; st = Dec; } break;
            case Dec: v = sus + (v - sus) * dc; if (std::fabs (v - sus) < 1.0e-4f) { v = sus; st = Sus; } break;
            case Sus: v = sus; break;
            case Rel: v *= rc; if (v < 1.0e-4f) { v = 0.0f; st = Idle; } break;
            case Idle: break;
        }
        return v;
    }
    float run (int n) noexcept // advance n samples at once (control-rate use)
    {
        switch (st)
        {
            case Atk: v += atkStep * (float) n; if (v >= 1.0f) { v = 1.0f; st = Dec; } break;
            case Dec: v = sus + (v - sus) * std::pow (dc, (float) n); if (std::fabs (v - sus) < 1.0e-4f) { v = sus; st = Sus; } break;
            case Sus: v = sus; break;
            case Rel: v *= std::pow (rc, (float) n); if (v < 1.0e-4f) { v = 0.0f; st = Idle; } break;
            case Idle: break;
        }
        return v;
    }
};

// Stereo multimode filter (zero-delay-feedback SVF; 4-pole ladder with saturating feedback).
struct Filter
{
    float g = 0.1f, k = 1.0f, a1 = 0, a2 = 0, a3 = 0, lg = 0.1f, lk = 0;
    float ic1[2] {}, ic2[2] {}, jc1[2] {}, jc2[2] {}, ls[2][4] {}, lastY[2] {};
    void reset() { std::memset (ic1, 0, sizeof ic1); std::memset (ic2, 0, sizeof ic2); std::memset (jc1, 0, sizeof jc1); std::memset (jc2, 0, sizeof jc2); std::memset (ls, 0, sizeof ls); std::memset (lastY, 0, sizeof lastY); }
    void set (int type, float hz, float res, double sr)
    {
        hz = std::max (15.0f, std::min (hz, (float) sr * 0.45f));
        g = std::tan ((float) kPi * hz / (float) sr);
        k = 2.0f - 1.96f * res;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        lg = g / (1.0f + g); lk = 4.0f * res * 0.97f; (void) type;
    }
    inline float svf (int ch, float x, float kk, float& c1, float& c2, int mode) noexcept // mode: 0 low, 1 high, 2 band, 3 notch
    {
        (void) ch;
        const float a1l = 1.0f / (1.0f + g * (g + kk)), a2l = g * a1l, a3l = g * a2l;
        const float v3 = x - c2, v1 = a1l * c1 + a2l * v3, v2 = c2 + a2l * c1 + a3l * v3;
        c1 = 2.0f * v1 - c1; c2 = 2.0f * v2 - c2;
        switch (mode) { case 0: return v2; case 1: return x - kk * v1 - v2; case 2: return v1 * kk; default: return x - kk * v1; }
    }
    inline void process (int type, float& xl, float& xr) noexcept
    {
        float* in[2] = { &xl, &xr };
        for (int c = 0; c < 2; ++c)
        {
            float x = *in[c];
            switch (type)
            {
                case 0: x = svf (c, x, k, ic1[c], ic2[c], 0); break;
                case 1: x = svf (c, svf (c, x, k, ic1[c], ic2[c], 0), 1.41f, jc1[c], jc2[c], 0); break;
                case 2: x = svf (c, x, k, ic1[c], ic2[c], 1); break;
                case 3: x = svf (c, x, k, ic1[c], ic2[c], 2); break;
                case 4: x = svf (c, x, k, ic1[c], ic2[c], 3); break;
                default:
                {
                    float u = x - lk * lastY[c];
                    u = fastTanh (u);
                    for (int s = 0; s < 4; ++s) { const float v = (u - ls[c][s]) * lg; const float y = v + ls[c][s]; ls[c][s] = y + v; u = y; }
                    lastY[c] = u; x = u * (1.0f + 0.5f * lk * 0.25f); break;
                }
            }
            *in[c] = x;
        }
    }
};

struct Voice
{
    bool active = false, gate = false, held = false, stolen = false, sampleDone = false;
    int note = 60, chan = 1; float vel = 1.0f, rnd = 0.0f, bend = 0.0f, press = 0.0f, slide = 0.0f, pe = 0.0f, vibPh = 0.0f, vibAge = 0.0f; uint32_t age = 0;
    float curNote = 60.0f; // glided note number
    uint32_t phA[kMaxUni] {}, phB[kMaxUni] {}, phSub = 0; uint32_t noise = 22222u;
    Env ampEnv, fEnv; Filter filt;
    const Region* reg = nullptr; double spos = 0;
    float lastLvl = 0;
};

class Engine
{
public:
    static constexpr int kCtl = 16;
    Params p;
    float macro[kMacros] {}; MacroMap mmap[kMacros];
    // meters (read by the editor / processor)
    std::atomic<float> preL { 0 }, preR { 0 }, outL { 0 }, outR { 0 }, autoGainDb { 0 };
    std::atomic<float> livePosA { 0 }, livePosB { 0 }, liveHz { 0 }; // newest voice (moving waveform display)
    double bpm = 120.0, ppq = 0.0; bool havePpq = false;

    void prepare (double sampleRate, int)
    {
        sr = sampleRate;
        for (auto& v : voices) { v = Voice(); }
        const int dmax = (int) (sr * 1.6) + 16;
        dlyL.assign ((size_t) dmax, 0.0f); dlyR.assign ((size_t) dmax, 0.0f); dlyN = dmax; dlyW = 0;
        chL.assign (4096, 0.0f); chR.assign (4096, 0.0f); chW = 0;
        const int combT[6] = { 1116, 1188, 1277, 1356, 1422, 1491 }, apT[3] = { 556, 441, 341 };
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 6; ++i) { rc[c][i].buf.assign ((size_t) ((combT[i] + c * 23) * sr / 44100.0) + 1, 0.0f); rc[c][i].idx = 0; rc[c][i].lp = 0; }
            for (int i = 0; i < 3; ++i) { ra[c][i].buf.assign ((size_t) ((apT[i] + c * 11) * sr / 44100.0) + 1, 0.0f); ra[c][i].idx = 0; }
        }
        for (int i = 0; i < 17; ++i) { osH[i] = 0; }
        {   // 15-tap windowed halfband (oversampled drive)
            for (int n = -7; n <= 7; ++n)
            {
                const double x = n * 0.5, s = n == 0 ? 1.0 : std::sin (kPi * x) / (kPi * x), w = 0.5 + 0.5 * std::cos (kPi * n / 8.0);
                hb[n + 7] = (float) (0.5 * s * w * 2.0);
            }
        }
        for (auto& c : chSlide) c = 0.5f;
        sideLp = 0; gainSm = dbToLin (p.volDb); levelPow = 0.0f; levelGain = 1.0f;
        clearFx();
    }
    void setTables (const Wavetable* a, const Wavetable* b) noexcept { wtA = a; wtB = b; }
    void setBank (const SampleBank* s) noexcept { bank = s; }
    int activeVoices() const noexcept { int n = 0; for (auto& v : voices) n += v.active; return n; }

    void noteOn (int note, float vel, int chan = 1)
    {
        if (p.mono && ! p.mpe) { monoNoteOn (note, vel); return; }
        const int limit = std::max (1, std::min (p.poly, kMaxVoices));
        Voice* v = nullptr;
        for (int i = 0; i < limit && ! v; ++i) if (! voices[i].active) v = &voices[i];
        bool anyHeld = false; for (auto& o : voices) anyHeld |= (o.active && o.gate);
        if (! v) v = stealVoice (limit);
        const bool glide = p.glide >= 1.0f && lastNote >= 0 && (p.glideMode == 0 || anyHeld);
        start (*v, note, vel, glide ? (float) lastNote : (float) note);
        v->chan = chan; v->bend = p.mpe ? chBend[chan & 15] : 0.0f; v->press = p.mpe ? chPress[chan & 15] : 0.0f; v->slide = p.mpe ? chSlide[chan & 15] : 0.5f;
        lastNote = note;
    }
    void noteOff (int note, int chan = 1)
    {
        for (auto& v : voices)
            if (v.active && v.gate && v.note == note && (! p.mpe || v.chan == chan)) { if (sustain) v.held = true; else release (v); }
        if (p.mono && ! p.mpe) monoNoteOff (note);
    }
    void allNotesOff() { for (auto& v : voices) if (v.active) release (v); nHeld = 0; }
    void panic() { for (auto& v : voices) v.active = false; nHeld = 0; clearFx(); }
    // Full state reset (new patch, or self-heal after a non-finite sample): voices, FX, master gain and filters.
    void reset()
    {
        panic(); lastNote = -1; sideLp = 0; levelPow = 0; levelGain = 1.0f; gainSm = dbToLin (p.volDb);
        for (auto& h : osHist) std::fill (std::begin (h), std::end (h), 0.0f);
        for (auto& h : osHist2) std::fill (std::begin (h), std::end (h), 0.0f);
    }
    void setSustain (bool on) { sustain = on; if (! on) for (auto& v : voices) if (v.active && v.held) { v.held = false; release (v); } }
    // MPE: member channels (2-16) carry per-note bend / pressure / slide; channel 1 (master) and non-MPE use the global values.
    void setPitchBend (int chan, float b) noexcept
    {
        chBend[chan & 15] = b;
        if (! p.mpe || chan == 1) { bendVal = b; return; }
        for (auto& v : voices) if (v.active && v.chan == chan) v.bend = b;
    }
    void setPressure (int chan, float x) noexcept
    {
        chPress[chan & 15] = x;
        for (auto& v : voices) if (v.active && (! p.mpe || v.chan == chan)) v.press = x;
    }
    void setSlide (int chan, float x) noexcept
    {
        chSlide[chan & 15] = x;
        for (auto& v : voices) if (v.active && (! p.mpe || v.chan == chan)) v.slide = x;
    }
    void setModWheel (float m) noexcept { wheel = m; }

    // Renders n samples (stereo, overwrites). Parameters in `p` / `macro` are read at control rate.
    void render (float* L, float* R, int n)
    {
        std::memset (L, 0, sizeof (float) * (size_t) n); std::memset (R, 0, sizeof (float) * (size_t) n);
        updateEnvs(); liveAge = 0;
        const int ctl = p.quality == 0 ? 2 * kCtl : kCtl;
        for (int pos = 0; pos < n; pos += ctl)
        {
            const int m = std::min (ctl, n - pos);
            tickGlobals (m);
            ppq += (double) m * bpm / 60.0 / sr;
            for (auto& v : voices) if (v.active) renderVoice (v, m, L + pos, R + pos);
        }
        float pl = 0, pr = 0, sum = 0;
        for (int i = 0; i < n; ++i) { pl = std::max (pl, std::fabs (L[i])); pr = std::max (pr, std::fabs (R[i])); sum += L[i] + R[i]; }
        if (! std::isfinite (sum)) { silence (L, R, n); return; }
        bump (preL, pl); bump (preR, pr);
        if (! master (L, R, n)) silence (L, R, n);
    }

private:
    // A NaN/inf would otherwise circulate forever in the FX buffers and master smoothing (output stuck at DC). Never let it out.
    void silence (float* L, float* R, int n) { reset(); std::memset (L, 0, sizeof (float) * (size_t) n); std::memset (R, 0, sizeof (float) * (size_t) n); }
    static float dbToLin (float db) noexcept { return std::exp (db * 0.11512925f); }
    static void bump (std::atomic<float>& a, float v) noexcept { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); }

    // ---- voice life cycle ----
    void start (Voice& v, int note, float vel, float startNote)
    {
        const bool wasActive = v.active;
        v.active = true; v.gate = true; v.held = false; v.note = note; v.vel = vel; v.age = ++ageCounter; v.sampleDone = false;
        v.rnd = (float) (nextRand() * 2.0 - 1.0);
        v.curNote = startNote; v.pe = p.pEnv; v.vibAge = 0.0f; v.vibPh = 0.0f;
        if (! wasActive)
        {
            for (int u = 0; u < kMaxUni; ++u) { v.phA[u] = (uint32_t) (nextRand() * 4294967295.0); v.phB[u] = (uint32_t) (nextRand() * 4294967295.0); }
            v.phSub = 0; v.filt.reset(); v.ampEnv.v = 0; v.fEnv.v = 0;
        }
        v.ampEnv.set (p.aA, p.aD, p.aS, p.aR, sr); v.fEnv.set (p.eA, p.eD, p.eS, p.eR, sr);
        v.ampEnv.gate (true); v.fEnv.gate (true);
        v.reg = bank ? bank->find (note, (int) (vel * 127.0f)) : nullptr; v.spos = 0;
        if (v.reg == nullptr || v.reg->length() < 2) v.reg = nullptr;
    }
    void release (Voice& v) { v.gate = false; v.ampEnv.gate (false); v.fEnv.gate (false); }
    Voice* stealVoice (int limit)
    {
        Voice* best = nullptr; float bestScore = 1.0e9f;
        for (int i = 0; i < limit; ++i)
        {
            auto& v = voices[i];
            const float score = (v.gate ? 1000.0f : 0.0f) + v.ampEnv.v * 100.0f + (float) (ageCounter - v.age) * -0.001f;
            if (score < bestScore) { bestScore = score; best = &v; }
        }
        for (int i = limit; i < kMaxVoices; ++i) if (voices[i].active) release (voices[i]); // polyphony lowered: let extras die
        return best;
    }
    void monoNoteOn (int note, float vel)
    {
        if (nHeld < 32) held[nHeld++] = note;
        auto& v = voices[0];
        const bool legato = v.active && v.gate;
        v.note = note; v.vel = vel;
        if (legato) { v.age = ++ageCounter; lastNote = note; return; } // glide to new pitch, envelopes continue
        const bool glide = p.glide >= 1.0f && lastNote >= 0;
        start (v, note, vel, glide ? (v.active ? v.curNote : (float) lastNote) : (float) note);
        lastNote = note;
    }
    void monoNoteOff (int note)
    {
        int j = 0; for (int i = 0; i < nHeld; ++i) if (held[i] != note) held[j++] = held[i];
        nHeld = j;
        auto& v = voices[0];
        if (nHeld > 0 && v.active) { v.note = held[nHeld - 1]; v.gate = true; v.ampEnv.st = v.ampEnv.st == Env::Rel ? Env::Atk : v.ampEnv.st; }
        else if (v.active && v.gate && ! sustain) release (v);
    }
    void updateEnvs()
    {
        for (auto& v : voices)
        {
            v.ampEnv.set (p.aA, p.aD, p.aS, p.aR, sr); v.fEnv.set (p.eA, p.eD, p.eS, p.eR, sr);
        }
    }
    double nextRand() noexcept { rng = rng * 6364136223846793005ull + 1442695040888963407ull; return (double) (rng >> 11) / 9007199254740992.0; }

    // ---- control-rate globals ----
    void tickGlobals (int n)
    {
        for (int i = 0; i < 2; ++i)
        {
            if (p.lfoSync[i] > 0)
            {
                const double beats = kSyncBeats[std::min (kNumSync - 1, std::max (1, p.lfoSync[i]))];
                if (havePpq) { const double ph = std::fmod (ppq / beats, 1.0); if (ph < lfoPh[i]) shVal[i] = (float) (nextRand() * 2.0 - 1.0); lfoPh[i] = ph; }
                else { lfoPh[i] += bpm / 60.0 / beats * n / sr; if (lfoPh[i] >= 1.0) { lfoPh[i] -= std::floor (lfoPh[i]); shVal[i] = (float) (nextRand() * 2.0 - 1.0); } }
            }
            else
            {
                lfoPh[i] += (double) p.lfoRate[i] * n / sr;
                if (lfoPh[i] >= 1.0) { lfoPh[i] -= std::floor (lfoPh[i]); shVal[i] = (float) (nextRand() * 2.0 - 1.0); }
            }
            const float ph = (float) lfoPh[i];
            switch (p.lfoShape[i])
            {
                case 0: lfoV[i] = std::sin (2.0f * (float) kPi * ph); break;
                case 1: lfoV[i] = 4.0f * std::fabs (ph - 0.5f) - 1.0f; break;
                case 2: lfoV[i] = 2.0f * ph - 1.0f; break;
                case 3: lfoV[i] = ph < 0.5f ? 1.0f : -1.0f; break;
                default: lfoV[i] = shVal[i]; break;
            }
        }
        // global destinations (fx mixes), from global sources only
        for (int d = 0; d < kNumDst; ++d) gMod[d] = 0.0f;
        for (int s = 0; s < kSlots; ++s)
        {
            const int d = p.mDst[s];
            if (d >= dChorus && d <= dReverb) gMod[d] += globalSrc (p.mSrc[s]) * p.mAmt[s];
        }
        for (int m = 0; m < kMacros; ++m)
            for (int t = 0; t < kMacroTargets; ++t)
            { const int d = mmap[m].dst[t]; if (d >= dChorus && d <= dReverb) gMod[d] += macro[m] * mmap[m].amt[t]; }
    }
    float globalSrc (int s) const noexcept
    {
        switch (s) { case sLfo1: return lfoV[0]; case sLfo2: return lfoV[1]; case sWheel: return wheel; case sMac1: return macro[0]; case sMac2: return macro[1]; case sMac3: return macro[2]; case sMac4: return macro[3]; default: return 0.0f; }
    }

    // ---- one voice, one control chunk ----
    void renderVoice (Voice& v, int n, float* oL, float* oR)
    {
        // modulation
        float mod[kNumDst] {};
        const float envF = v.fEnv.run (n), envA = v.ampEnv.v;
        const auto src = [&] (int s) -> float
        {
            switch (s)
            {
                case sLfo1: return lfoV[0]; case sLfo2: return lfoV[1]; case sEnvF: return envF; case sEnvA: return envA; case sVel: return v.vel;
                case sWheel: return wheel; case sKey: return ((float) v.note - 60.0f) / 60.0f; case sRand: return v.rnd;
                case sMac1: return macro[0]; case sMac2: return macro[1]; case sMac3: return macro[2]; case sMac4: return macro[3]; case sPress: return v.press; case sSlide: return v.slide; default: return 0.0f;
            }
        };
        for (int s = 0; s < kSlots; ++s)
            if (p.mDst[s] != dNone && p.mDst[s] < dChorus && p.mSrc[s] != sNone && std::fabs (p.mAmt[s]) > 1.0e-6f) mod[p.mDst[s]] += src (p.mSrc[s]) * p.mAmt[s];
        for (int m = 0; m < kMacros; ++m)
            for (int t = 0; t < kMacroTargets; ++t)
            { const int d = mmap[m].dst[t]; if (d != dNone && d < dChorus) mod[d] += macro[m] * mmap[m].amt[t]; }

        if (p.mpe) { mod[dCutoff] += v.press * p.mpeP; mod[dPosA] += (v.slide - 0.5f) * p.mpeS; }
        // glide
        const float target = (float) v.note;
        if (p.glide >= 1.0f) { const float c = 1.0f - std::exp (-(float) n / (p.glide * 0.001f * 0.33f * (float) sr)); v.curNote += (target - v.curNote) * c; }
        else v.curNote = target;
        // pitch FX: pitch envelope (exponential), vibrato with fade-in
        v.pe *= std::exp (-(float) n / (std::max (p.pEnvT, 0.005f) * (float) sr));
        float vib = 0.0f;
        if (p.vibD > 0.01f)
        {
            v.vibAge += (float) n / (float) sr; v.vibPh += p.vibR * (float) n / (float) sr; v.vibPh -= std::floor (v.vibPh);
            vib = p.vibD * 0.01f * std::sin (2.0f * (float) kPi * v.vibPh) * (p.vibF > 0.001f ? std::min (1.0f, v.vibAge / p.vibF) : 1.0f);
        }
        const float bendSemis = p.mpe ? bendVal * p.bend + v.bend * p.mpeBend : bendVal * p.bend;
        const float semis = v.curNote - 69.0f + bendSemis + mod[dPitch] * 12.0f + v.pe + vib;
        const double baseHz = 440.0 * std::exp2 ((double) semis / 12.0);
        const float level = std::max (0.0f, 1.0f + mod[dLevel]), pan = std::max (-1.0f, std::min (1.0f, mod[dPan]));
        const float posA = std::max (0.0f, std::min (1.0f, p.aPos + mod[dPosA])), posB = std::max (0.0f, std::min (1.0f, p.bPos + mod[dPosB]));
        if ((float) v.age >= liveAge) { liveAge = (float) v.age; livePosA.store (posA, std::memory_order_relaxed); livePosB.store (posB, std::memory_order_relaxed); liveHz.store ((float) baseHz, std::memory_order_relaxed); }
        const float detune = std::max (0.0f, p.uniDetune * (1.0f + mod[dDetune] * 2.0f));
        const float vgain = (0.2f + 0.8f * v.vel) * level;

        // filter
        const float oct = mod[dCutoff] * 5.0f + p.fEnv * envF * 5.0f + p.keytrack * ((float) v.note - 60.0f) / 12.0f;
        const float res = std::max (0.0f, std::min (1.0f, p.res + mod[dRes]));
        v.filt.set (p.fType, p.cutoff * std::exp2 (oct), res, sr);
        const float drv = std::max (0.0f, std::min (1.0f, p.drive + mod[dDrive]));
        const float drvK = 1.0f + drv * 6.0f, drvN = 1.0f / (1.0f + drv * 1.2f);

        const int U = p.quality == 0 ? std::min (p.uni, 3) : std::max (1, std::min (p.uni, kMaxUni));
        const bool useA = p.aLevel > 0.001f, useB = p.bOn && p.bLevel > 0.001f && wtB != nullptr;
        const bool sampleMode = p.aSrc == 1 && v.reg != nullptr;

        // oscillator set-up (wavetable)
        uint32_t incA[kMaxUni] {}, incB[kMaxUni] {}; float gl[kMaxUni] {}, gr[kMaxUni] {};
        const float uniNorm = 1.0f / std::sqrt ((float) U);
        const double rA = std::exp2 (((double) p.aTune + p.aFine * 0.01) / 12.0), rB = std::exp2 (((double) p.bTune + p.bFine * 0.01) / 12.0);
        float maxInc = 0.0f;
        for (int u = 0; u < U; ++u)
        {
            const float x = U > 1 ? 2.0f * (float) u / (float) (U - 1) - 1.0f : 0.0f;
            const double det = std::exp2 ((double) (x * detune) / 1200.0);
            const double fa = baseHz * rA * det / sr, fb = baseHz * rB * det / sr;
            incA[u] = (uint32_t) (fa * 4294967296.0); incB[u] = (uint32_t) (fb * 4294967296.0);
            maxInc = std::max ((float) std::max (fa, fb), maxInc);
            const float pn = std::max (-1.0f, std::min (1.0f, x * p.uniSpread + pan)), ang = (pn + 1.0f) * 0.25f * (float) kPi;
            gl[u] = std::cos (ang) * uniNorm; gr[u] = std::sin (ang) * uniNorm;
        }
        int lvl = 0; { const float need = 2048.0f * maxInc; while (lvl < kLevels - 1 && (float) (1 << lvl) < need) ++lvl; }
        const float fA = posA * (float) (wtA ? wtA->frames - 1 : 0), fB = posB * (float) (wtB ? wtB->frames - 1 : 0);
        const float* a0 = nullptr; const float* a1 = nullptr; const float* b0 = nullptr; const float* b1 = nullptr; float mixA = 0, mixB = 0; int bitsA = 11, bitsB = 11;
        if (wtA && useA && ! sampleMode)
        {
            const int f0 = (int) fA, f1 = std::min (f0 + 1, wtA->frames - 1); mixA = fA - (float) f0;
            a0 = wtA->table (f0, lvl); a1 = wtA->table (f1, lvl); bitsA = bitsFor (wtA->size[(size_t) lvl]);
        }
        if (useB)
        {
            const int f0 = (int) fB, f1 = std::min (f0 + 1, wtB->frames - 1); mixB = fB - (float) f0;
            b0 = wtB->table (f0, lvl); b1 = wtB->table (f1, lvl); bitsB = bitsFor (wtB->size[(size_t) lvl]);
        }
        const float lA = p.aLevel * 0.7f, lB = p.bLevel * 0.7f;
        const double subRatio = p.subOct == 1 ? 0.25 : 0.5; const uint32_t subInc = (uint32_t) (baseHz * subRatio / sr * 4294967296.0); const float subDt = (float) (baseHz * subRatio / sr);
        const float subL = p.sub * 0.5f, noiseL = p.noise * 0.35f;
        // sample playback set-up
        double sstep = 0; const Region* rg = v.reg;
        if (sampleMode) sstep = rg->rate / sr * std::exp2 (((double) (semis + 69.0f - (float) rg->rootKey) + p.aTune + p.aFine * 0.01 + rg->tuneCents * 0.01) / 12.0 - ((double) (v.curNote - (float) v.note)) * 0.0);
        const int fType = p.fType;
        const bool filtOn = ! (p.cutoff >= 19900.0f && oct <= 0.0f && fType <= 1 && res < 0.02f);

        for (int i = 0; i < n; ++i)
        {
            float sl = 0, sr_ = 0;
            if (sampleMode)
            {
                if (! v.sampleDone)
                {
                    const long len = rg->length();
                    long i0 = (long) v.spos; const float fr = (float) (v.spos - (double) i0);
                    long i1 = i0 + 1;
                    if (rg->loopMode && rg->loopEnd > rg->loopStart + 1 && i1 >= rg->loopEnd) i1 = rg->loopStart + (i1 - rg->loopEnd);
                    if (i0 >= len - 1) { v.sampleDone = true; }
                    else
                    {
                        sl = rg->l[(size_t) i0] + fr * (rg->l[(size_t) i1] - rg->l[(size_t) i0]);
                        sr_ = rg->r.empty() ? sl : rg->r[(size_t) i0] + fr * (rg->r[(size_t) i1] - rg->r[(size_t) i0]);
                        sl *= lA * 1.4f * rg->gain; sr_ *= lA * 1.4f * rg->gain;
                        v.spos += sstep;
                        if (rg->loopMode && rg->loopEnd > rg->loopStart + 1 && v.spos >= (double) rg->loopEnd) v.spos -= (double) (rg->loopEnd - rg->loopStart);
                    }
                }
                else if (v.gate) { release (v); }
            }
            else if (a0)
            {
                for (int u = 0; u < U; ++u)
                {
                    v.phA[u] += incA[u];
                    const float s = readMix (a0, a1, bitsA, v.phA[u], mixA) * lA;
                    sl += s * gl[u]; sr_ += s * gr[u];
                }
            }
            if (b0)
            {
                for (int u = 0; u < U; ++u)
                {
                    v.phB[u] += incB[u];
                    const float s = readMix (b0, b1, bitsB, v.phB[u], mixB) * lB;
                    sl += s * gl[u]; sr_ += s * gr[u];
                }
            }
            if (subL > 0.0f)
            {
                v.phSub += subInc;
                const float x = (float) (v.phSub >> 8) * (1.0f / 16777216.0f), s = subL * subWave (p.subWave, x, subDt);
                sl += s; sr_ += s;
            }
            if (noiseL > 0.0f)
            {
                v.noise ^= v.noise << 13; v.noise ^= v.noise >> 17; v.noise ^= v.noise << 5;
                const float s = ((float) (v.noise >> 8) * (1.0f / 8388608.0f) - 1.0f) * noiseL; sl += s; sr_ += s;
            }
            if (drv > 0.01f) { sl = fastTanh (sl * drvK) * drvN; sr_ = fastTanh (sr_ * drvK) * drvN; }
            if (filtOn) v.filt.process (fType, sl, sr_);
            const float g = v.ampEnv.tick() * vgain;
            oL[i] += sl * g; oR[i] += sr_ * g;
        }
        if (v.ampEnv.st == Env::Idle) v.active = false;
        if (sampleMode && v.sampleDone && ! v.gate) v.active = false;
        if (sampleMode && v.sampleDone) { release (v); }
    }
    static inline float polyBlep (float t, float dt) noexcept
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
    static inline float subWave (int type, float t, float dt) noexcept
    {
        switch (type)
        {
            case 1: return 4.0f * std::fabs (t - 0.5f) - 1.0f;
            case 2: { float s = t < 0.5f ? 1.0f : -1.0f; s += polyBlep (t, dt); float t2 = t + 0.5f; if (t2 >= 1.0f) t2 -= 1.0f; s -= polyBlep (t2, dt); return s * 0.7f; }
            case 3: return (2.0f * t - 1.0f - polyBlep (t, dt)) * 0.7f;
            default: return parabolicSine (t);
        }
    }
    static int bitsFor (int size) noexcept { return size >= 2048 ? 11 : size >= 1024 ? 10 : 9; }
    static inline float readMix (const float* t0, const float* t1, int bits, uint32_t ph, float mix) noexcept
    {
        const int sh = 32 - bits; const uint32_t mask = (1u << bits) - 1u;
        const uint32_t i = ph >> sh, j = (i + 1) & mask; const float fr = (float) (ph & ((1u << sh) - 1u)) * (1.0f / (float) (1u << sh));
        float a = t0[i] + fr * (t0[j] - t0[i]);
        if (mix > 0.0f) { const float b = t1[i] + fr * (t1[j] - t1[i]); a += mix * (b - a); }
        return a;
    }
    static inline float parabolicSine (float x) noexcept // x in [0,1)
    {
        float y = x * 2.0f - 1.0f; // -1..1 triangle-ish phase
        const float s = 4.0f * (y - y * std::fabs (y)); // parabola approximation of -sin
        return -(s + 0.225f * (s * std::fabs (s) - s));
    }

    // ---- master section ----
    struct Comb { std::vector<float> buf; int idx = 0; float lp = 0; };
    struct Ap { std::vector<float> buf; int idx = 0; };
    void clearFx()
    {
        std::fill (dlyL.begin(), dlyL.end(), 0.0f); std::fill (dlyR.begin(), dlyR.end(), 0.0f);
        std::fill (chL.begin(), chL.end(), 0.0f); std::fill (chR.begin(), chR.end(), 0.0f);
        for (auto& c : rc) for (auto& k : c) { std::fill (k.buf.begin(), k.buf.end(), 0.0f); k.lp = 0; }
        for (auto& c : ra) for (auto& k : c) std::fill (k.buf.begin(), k.buf.end(), 0.0f);
        dlyLp[0] = dlyLp[1] = 0;
    }
    bool master (float* L, float* R, int n) // false if a non-finite value appeared (softClip would hide it as DC)
    {
        const float chorusMix = clamp01 (p.chorus + gMod[dChorus]), delayMix = clamp01 (p.delayMix + gMod[dDelay]), revMix = clamp01 (p.revMix + gMod[dReverb]);
        if (p.drvMaster > 0.01f) drive (L, R, n);
        if (chorusMix > 0.002f) chorus (L, R, n, chorusMix);
        if (delayMix > 0.002f) delay (L, R, n, delayMix);
        if (revMix > 0.002f) reverb (L, R, n, revMix); else if (revWasOn) { for (auto& c : rc) for (auto& k : c) { std::fill (k.buf.begin(), k.buf.end(), 0.0f); } for (auto& c : ra) for (auto& k : c) std::fill (k.buf.begin(), k.buf.end(), 0.0f); revWasOn = false; }
        // auto level (slow, bounded) while notes sound
        double pw = 0; for (int i = 0; i < n; ++i) pw += (double) L[i] * L[i] + (double) R[i] * R[i];
        pw /= 2.0 * n;
        if (activeVoices() > 0 && pw > 1.0e-9)
        {
            const float a = 1.0f - std::exp (-(float) n / (1.2f * (float) sr));
            levelPow += a * ((float) pw - levelPow);
            if (p.autoLevel)
            {
                const float want = std::max (0.35f, std::min (2.0f, 0.11f / std::sqrt (std::max (levelPow, 1.0e-9f))));
                levelGain += (want - levelGain) * (1.0f - std::exp (-(float) n / (2.5f * (float) sr)));
            }
        }
        const float lg = p.autoLevel ? levelGain : 1.0f; autoGainDb.store (20.0f * std::log10 (lg), std::memory_order_relaxed);
        const float tg = dbToLin (p.volDb) * lg, w = p.width * 0.01f;
        const float sideA = p.bassMono > 20.0f ? 1.0f - std::exp (-2.0f * (float) kPi * p.bassMono / (float) sr) : 0.0f;
        float pl = 0, pr = 0, chk = 0;
        for (int i = 0; i < n; ++i)
        {
            gainSm += (tg - gainSm) * 0.002f;
            float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]) * w;
            if (sideA > 0.0f) { sideLp += sideA * (s - sideLp); s -= sideLp; }
            float l = (m + s) * gainSm, r = (m - s) * gainSm;
            chk += l + r;
            l = softClip (l); r = softClip (r);
            L[i] = l; R[i] = r; pl = std::max (pl, std::fabs (l)); pr = std::max (pr, std::fabs (r));
        }
        if (! std::isfinite (chk)) return false;
        bump (outL, pl); bump (outR, pr);
        return true;
    }
    static float clamp01 (float x) noexcept { return std::max (0.0f, std::min (1.0f, x)); }
    static float softClip (float x) noexcept
    {
        const float a = std::fabs (x);
        if (a < 0.9f) return x;
        const float y = 0.9f + 0.1f * fastTanh ((a - 0.9f) * 10.0f * 0.33f * 3.0f) / 1.0f;
        return x < 0 ? -std::min (y, 1.0f) : std::min (y, 1.0f);
    }
    void drive (float* L, float* R, int n)
    {
        const float k = 1.0f + p.drvMaster * 5.0f, nrm = 1.0f / (1.0f + p.drvMaster * 0.9f);
        if (p.quality < 2) { for (int i = 0; i < n; ++i) { L[i] = fastTanh (L[i] * k) * nrm; R[i] = fastTanh (R[i] * k) * nrm; } return; }
        float* ch[2] = { L, R };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                // 2x oversampled saturation: zero-stuff -> halfband -> tanh -> halfband -> decimate
                float outS = 0;
                for (int ph = 0; ph < 2; ++ph)
                {
                    float* h = osHist[c];
                    for (int j = 14; j > 0; --j) h[j] = h[j - 1];
                    h[0] = ph == 0 ? ch[c][i] : 0.0f;
                    float y = 0; for (int j = 0; j < 15; ++j) y += hb[j] * h[j];
                    y = fastTanh (y * k) * nrm;
                    float* d = osHist2[c];
                    for (int j = 14; j > 0; --j) d[j] = d[j - 1];
                    d[0] = y;
                    if (ph == 0) { float z = 0; for (int j = 0; j < 15; ++j) z += hb[j] * d[j]; outS = z; }
                }
                ch[c][i] = outS * 1.0f;
            }
    }
    void chorus (float* L, float* R, int n, float mix)
    {
        for (int i = 0; i < n; ++i)
        {
            chPh += 0.35 / sr; if (chPh >= 1.0) chPh -= 1.0;
            const float lp = (float) std::sin (2.0 * kPi * chPh), rp = (float) std::sin (2.0 * kPi * (chPh + 0.33));
            chL[(size_t) chW] = L[i]; chR[(size_t) chW] = R[i];
            const float dl = (float) (sr * 0.0125) + lp * (float) (sr * 0.0035), dr = (float) (sr * 0.0125) + rp * (float) (sr * 0.0035);
            const float wl = tapRead (chL, chW, dl), wr = tapRead (chR, chW, dr);
            const float wl2 = tapRead (chR, chW, dr * 1.31f), wr2 = tapRead (chL, chW, dl * 1.31f);
            L[i] = L[i] * (1.0f - 0.35f * mix) + 0.5f * (wl + wl2) * mix * 0.8f;
            R[i] = R[i] * (1.0f - 0.35f * mix) + 0.5f * (wr + wr2) * mix * 0.8f;
            chW = (chW + 1) & 4095;
        }
    }
    static float tapRead (const std::vector<float>& b, int w, float d) noexcept
    {
        const float rp = (float) w - d; const int i0 = (int) std::floor (rp); const float fr = rp - (float) i0;
        return b[(size_t) (i0 & 4095)] * (1.0f - fr) + b[(size_t) ((i0 + 1) & 4095)] * fr;
    }
    void delay (float* L, float* R, int n, float mix)
    {
        const double ms = p.dlySync > 0 ? kSyncBeats[std::min (kNumSync - 1, std::max (1, p.dlySync))] * 60000.0 / std::max (20.0, bpm) : (double) p.delayTime;
        const int d = std::max (1, std::min (dlyN - 2, (int) (ms * 0.001 * sr)));
        const float fb = std::min (0.92f, p.delayFb);
        for (int i = 0; i < n; ++i)
        {
            const int rp = (dlyW - d + dlyN) % dlyN;
            float wl = dlyL[(size_t) rp], wr = dlyR[(size_t) rp];
            dlyLp[0] += 0.45f * (wl - dlyLp[0]); dlyLp[1] += 0.45f * (wr - dlyLp[1]);
            dlyL[(size_t) dlyW] = L[i] + dlyLp[1] * fb; // ping-pong
            dlyR[(size_t) dlyW] = R[i] + dlyLp[0] * fb;
            L[i] += wl * mix; R[i] += wr * mix;
            if (++dlyW >= dlyN) dlyW = 0;
        }
    }
    void reverb (float* L, float* R, int n, float mix)
    {
        revWasOn = true;
        const float fb = 0.72f + 0.26f * p.revSize, damp = 0.35f;
        for (int i = 0; i < n; ++i)
        {
            const float in = (L[i] + R[i]) * 0.015f;
            float o[2] = { 0, 0 };
            for (int c = 0; c < 2; ++c)
            {
                for (int k = 0; k < 6; ++k)
                {
                    auto& cb = rc[c][k]; const float y = cb.buf[(size_t) cb.idx];
                    cb.lp += damp * (y - cb.lp) ; cb.lp = y * (1.0f - damp) + cb.lp * damp;
                    cb.buf[(size_t) cb.idx] = in + cb.lp * fb;
                    if (++cb.idx >= (int) cb.buf.size()) cb.idx = 0;
                    o[c] += y;
                }
                for (int k = 0; k < 3; ++k)
                {
                    auto& ap = ra[c][k]; const float b = ap.buf[(size_t) ap.idx], x = o[c];
                    ap.buf[(size_t) ap.idx] = x + b * 0.5f; o[c] = b - x;
                    if (++ap.idx >= (int) ap.buf.size()) ap.idx = 0;
                }
            }
            L[i] += o[0] * mix * 1.4f; R[i] += o[1] * mix * 1.4f;
        }
    }

    double sr = 44100.0; Voice voices[kMaxVoices];
    const Wavetable* wtA = nullptr; const Wavetable* wtB = nullptr; const SampleBank* bank = nullptr;
    uint32_t ageCounter = 0; uint64_t rng = 0x9E3779B97F4A7C15ull;
    float bendVal = 0, wheel = 0, chBend[16] {}, chPress[16] {}, chSlide[16] {}, liveAge = 0; int lastNote = -1; bool sustain = false; int held[32] {}, nHeld = 0;
    double lfoPh[2] {}; float lfoV[2] {}, shVal[2] {}, gMod[kNumDst] {};
    std::vector<float> dlyL, dlyR, chL, chR; int dlyN = 0, dlyW = 0, chW = 0; double chPh = 0; float dlyLp[2] {};
    Comb rc[2][6]; Ap ra[2][3]; bool revWasOn = false;
    float hb[15] {}, osHist[2][15] {}, osHist2[2][15] {}, osH[17] {};
    float sideLp = 0, gainSm = 0.5f, levelPow = 0, levelGain = 1.0f;
};
} // namespace es
