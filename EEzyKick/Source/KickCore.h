#pragma once
// EEzy Kick DSP core: one monophonic kick voice (sub / click / body / sample layers) plus the enhancer chain.
// Pure DSP, no allocation or locks in process(). All stages are skipped when their controls are neutral.
#include "EEzyDsp.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace kick
{
struct Sample
{
    std::vector<float> l, r;     // r empty for mono
    double rate = 32000.0;
    float f0 = 0.0f;             // detected body fundamental (0 = unpitched)
    juce::String name;
};

struct Params
{
    float subLvl = 0.8f, subHarm = 0.15f, sEnd = 50.0f, sStart = 160.0f, drop = 45.0f, decay = 350.0f, curve = 0.5f;
    float clickLvl = 0.35f, clickHz = 3500.0f, clickDec = 5.0f, bodyLvl = 0.2f, bodyNoise = 0.3f;
    float smpLvl = 0.6f, smpTune = 0.0f, smpStart = 0.0f, smpSplit = 0.0f; bool smpFollow = true;
    float drive = 0.3f; int satType = 0; float clip = 0.0f, tAtk = 0.0f, tSus = 0.0f;
    float hpf = 20.0f, mudDb = 0.0f, mudHz = 300.0f, subDb = 0.0f, airDb = 0.0f;
    float width = 1.0f; bool monoBass = true; float outDb = 0.0f; bool autoGain = false;
    float velSens = 0.5f, human = 0.1f; int fit = 0, keyMode = 0, keyRoot = 0, keyScale = 0;
    int trig = 0; float audThr = -24.0f, audIn = 0.0f;
    float subPol = 1.0f, subDelayMs = 0.0f, smpDelayMs = 0.0f; // phase-align result
    float beatMs = 500.0f;                                   // from the host tempo
};

inline double snapToKey (double hz, int root, int scale)
{
    static const int masks[4] = { 0xFFF, 0xAB5, 0x5AD, 0x4A9 }; // chromatic, major, minor, minor pentatonic
    const double m = 69.0 + 12.0 * std::log2 (hz / 440.0);
    const int mask = masks[juce::jlimit (0, 3, scale)];
    int best = (int) std::lround (m); double bd = 1e9;
    for (int n = (int) std::floor (m) - 6; n <= (int) std::ceil (m) + 6; ++n)
        if (mask & (1 << (((n - root) % 12 + 12) % 12)))
            if (std::abs (n - m) < bd) { bd = std::abs (n - m); best = n; }
    return 440.0 * std::pow (2.0, (best - 69) / 12.0);
}

class Core
{
public:
    void prepare (double sr)
    {
        fs = sr; inv = 1.0 / sr;
        reset();
        dirty = true;
    }
    void reset()
    {
        voice = false; for (auto& b : { &click[0], &click[1] }) b->reset();
        for (size_t c = 0; c < 2; ++c) { hp[c].reset(); mud[c].reset(); sub[c].reset(); air[c].reset(); sp1[c].reset(); sp2[c].reset(); dc[c] = 0; dcx[c] = 0; tapeLp[c] = 0; }
        envF = envS = 0; sideLp = 0; trigEnv = 0; armed = true; hold = 0; pIn = pOut = 0; agGain = 1.0f; shGain = 1.0f;
    }
    void setSample (const Sample* s) noexcept { if (s != smp) smpOn = false; smp = s; } // switching mid-voice drops the old sample layer safely
    void setParams (const Params& np) noexcept
    {
        if (ne (np.hpf, p.hpf) || ne (np.mudDb, p.mudDb) || ne (np.mudHz, p.mudHz) || ne (np.subDb, p.subDb) || ne (np.airDb, p.airDb)
            || ne (np.smpSplit, p.smpSplit) || ne (np.clickHz, p.clickHz) || dirty)
            dirty = true;
        p = np;
        if (dirty) { updateFilters(); dirty = false; }
    }
    bool isActive() const noexcept { return voice; }

    // vel 0..1, note = MIDI note (36 = reference pitch)
    void trigger (float vel, int note) noexcept
    {
        const double fc = juce::jlimit (0.0, 1.0, (double) p.velSens);
        const float v = juce::jlimit (0.0f, 1.0f, vel);
        gLevel = 1.0f - 0.55f * p.velSens * (1.0f - v);
        gClick = 1.0f - (float) fc * (1.0f - v);
        double endHz = p.sEnd, ratio = 1.0;
        if (p.keyMode >= 1) endHz *= std::pow (2.0, (note - 36) / 12.0);
        if (p.keyMode == 2) endHz = snapToKey (endHz, p.keyRoot, p.keyScale);
        ratio = endHz / p.sEnd;
        const double hz = 1.0 + (rnd() - 0.5) * 2.0 * 0.012 * p.human; // +-1.2% (about 20 cents) at 100%
        endHz *= hz;
        pitchEnd = endHz;
        pitchDelta = juce::jmax (0.0, p.sStart * ratio * hz - endHz);
        pd = std::exp (-1.0 / juce::jmax (1.0, (double) p.drop * 0.001 * fs));
        double dec = p.decay;
        if (p.fit > 0) { static const float m[5] = { 0, 1, 0.5f, 0.25f, 0.125f }; dec = juce::jmin (dec, (double) p.beatMs * m[p.fit] * 0.95); }
        dec *= 1.0 + (rnd() - 0.5) * 0.16 * p.human;
        xd = std::exp (-4.6 / juce::jmax (8.0, dec * 0.001 * fs));
        x = 1.0; vt = 0; phSub = phBody = 0; ce = 1.0f;
        cd = std::exp (-1.0 / juce::jmax (1.0, (double) p.clickDec * 0.001 * fs));
        subWait = (int) (juce::jmax (0.0f, p.subDelayMs) * 0.001 * fs);
        smpWait = (int) (juce::jmax (0.0f, p.smpDelayMs) * 0.001 * fs);
        nzLp = 0;
        if (smp != nullptr && ! smp->l.empty())
        {
            double r = 1.0;
            if (p.smpFollow && smp->f0 > 10.0f) r = juce::jlimit (0.5, 2.0, endHz / smp->f0);
            r *= std::pow (2.0, p.smpTune / 12.0);
            smpStep = r * smp->rate * inv;
            smpPos = p.smpStart * 0.001 * smp->rate;
            smpOn = true;
        }
        else smpOn = false;
        voice = true;
    }

    // inL/inR may be null (no audio input). Outputs may alias the inputs.
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, float& peakIn, float& peakOut, float& peakInR, float& peakOutR) noexcept
    {
        const float inGain = p.audIn <= -59.5f ? 0.0f : std::pow (10.0f, p.audIn / 20.0f);
        const float thr = std::pow (10.0f, p.audThr / 20.0f);
        const bool audioTrig = inL != nullptr && p.trig != 0;
        const bool useShaper = std::abs (p.tAtk) > 1.0e-6f || std::abs (p.tSus) > 1.0e-6f;
        const bool useDrive = p.drive > 0.005f, useClip = p.clip > 0.005f;
        const bool useHp = p.hpf > 21.0f, useMud = std::abs (p.mudDb) > 0.1f, useSub = std::abs (p.subDb) > 0.1f, useAir = std::abs (p.airDb) > 0.1f;
        const bool useWidth = std::abs (p.width - 1.0f) > 0.005f || p.monoBass;
        const float g = 1.0f + p.drive * 14.0f, gInv = 1.0f / eezy::rtanh (g);
        const float cg = 1.0f + p.clip * 6.0f;
        const float outGain = std::pow (10.0f, p.outDb / 20.0f);
        const float sideK = 1.0f - std::exp (-6.2831853f * 150.0f * (float) inv);
        const float agK = 1.0f - std::exp (-(float) inv / 1.5f);
        const float tapeK = 1.0f - std::exp (-6.2831853f * 9000.0f * (float) inv);
        const float cEnv = std::exp (-(float) inv / 0.0003f), rEnv = std::exp (-(float) inv / 0.02f);
        const float fa = std::exp (-(float) inv / 0.0005f), fr = std::exp (-(float) inv / 0.02f);
        const float sa = std::exp (-(float) inv / 0.012f), sr = std::exp (-(float) inv / 0.15f);
        const float decayC = juce::jlimit (0.0f, 1.0f, p.curve);
        const double twoPi = 6.283185307179586;
        float pkL = 0, pkR = 0, poL = 0, poR = 0;

        for (int i = 0; i < n; ++i)
        {
            float dl = 0, dr = 0;
            float xl = 0, xr = 0;
            if (inL != nullptr) { xl = inL[i] * inGain; xr = (inR != nullptr ? inR[i] : inL[i]) * inGain; }

            if (audioTrig)
            {
                const float a = juce::jmax (std::abs (inL[i]), std::abs (inR != nullptr ? inR[i] : inL[i]));
                trigEnv = a > trigEnv ? a + (trigEnv - a) * cEnv : a + (trigEnv - a) * rEnv;
                if (hold > 0) --hold;
                if (armed && hold == 0 && trigEnv > thr) { trigger (0.85f, 36); armed = false; hold = (int) (0.03 * fs); }
                else if (! armed && trigEnv < thr * 0.4f) armed = true;
            }

            if (voice)
            {
                const double f = pitchEnd + pitchDelta; pitchDelta *= pd;
                const float e1 = (float) x; x *= xd;
                const float e = e1 * (1.0f - decayC + decayC * e1) * juce::jmin (1.0f, (float) vt * 0.003f); // ~0.3 ms ramp: no click at start
                ++vt;
                float s = 0;
                if (subWait > 0) --subWait;
                else
                {
                    phSub += f * inv; if (phSub >= 1.0) phSub -= 1.0;
                    const float sn = (float) std::sin (twoPi * phSub);
                    s = p.subPol * (sn + p.subHarm * 0.3f * (3.0f * sn - 4.0f * sn * sn * sn)) * e * p.subLvl * gLevel;
                }
                float bodyS = 0;
                if (p.bodyLvl > 0.001f)
                {
                    phBody += 2.0 * f * inv; if (phBody >= 1.0) phBody -= 1.0;
                    nzLp += 0.12f * (rnd2() - nzLp);
                    bodyS = ((1.0f - p.bodyNoise) * (float) std::sin (twoPi * phBody) + p.bodyNoise * nzLp * 3.0f) * e * e * p.bodyLvl * gLevel * 0.7f;
                }
                dl = dr = s + bodyS;
                if (p.clickLvl > 0.001f && ce > 1.0e-4f)
                {
                    dl += click[0].process (rnd2()) * ce * p.clickLvl * gClick * 2.5f;
                    dr += click[1].process (rnd2()) * ce * p.clickLvl * gClick * 2.5f;
                    ce *= (float) cd;
                }
                if (smpOn && p.smpLvl > 0.001f)
                {
                    if (smpWait > 0) --smpWait;
                    else
                    {
                        const auto& L = smp->l; const auto& R = smp->r.empty() ? smp->l : smp->r;
                        if (smpPos < (double) L.size() - 3.0)
                        {
                            float a = herm (L, smpPos), b = smp->r.empty() ? a : herm (R, smpPos);
                            if (p.smpSplit > 20.0f) { a = sp2[0].process (sp1[0].process (a)); b = smp->r.empty() ? a : sp2[1].process (sp1[1].process (b)); }
                            const float sg = p.smpLvl * gLevel * (0.5f + 0.5f * gClick);
                            dl += a * sg; dr += b * sg;
                            smpPos += smpStep;
                        }
                        else smpOn = false;
                    }
                }
                if (e1 < 0.0007f && ! smpOn && ce <= 1.0e-4f) voice = false;
            }
            float l = xl + dl, r = xr + dr;
            pkL = juce::jmax (pkL, std::abs (l)); pkR = juce::jmax (pkR, std::abs (r));
            const float pre = 0.5f * (l * l + r * r);

            if (useShaper)
            {
                const float a = juce::jmax (std::abs (l), std::abs (r));
                envF = a > envF ? a + (envF - a) * fa : a + (envF - a) * fr;
                envS = a > envS ? a + (envS - a) * sa : a + (envS - a) * sr;
                const float d = (envF - envS) / (envS + 1.0e-4f);
                float gt = d > 0 ? 1.0f + p.tAtk * juce::jmin (d, 3.0f) * 1.4f : 1.0f + p.tSus * juce::jmin (-d, 1.0f) * 1.2f;
                gt = juce::jlimit (0.25f, 4.0f, gt);
                shGain += 0.25f * (gt - shGain);
                l *= shGain; r *= shGain;
            }
            if (useDrive)
            {
                l = sat (l, g, gInv, 0); r = sat (r, g, gInv, 1);
            }
            if (useClip) { l = softClip (l * cg); r = softClip (r * cg); }
            if (useHp) { l = hp[0].process (l); r = hp[1].process (r); }
            if (useMud) { l = mud[0].process (l); r = mud[1].process (r); }
            if (useSub) { l = sub[0].process (l); r = sub[1].process (r); }
            if (useAir) { l = air[0].process (l); r = air[1].process (r); }
            if (useWidth)
            {
                const float m = 0.5f * (l + r);
                float sd = 0.5f * (l - r);
                if (p.monoBass) { sideLp += sideK * (sd - sideLp); sd -= sideLp; }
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
            l = safe (l * outGain); r = safe (r * outGain);
            poL = juce::jmax (poL, std::abs (l)); poR = juce::jmax (poR, std::abs (r));
            outL[i] = l; outR[i] = r;
        }
        peakIn = pkL; peakInR = pkR; peakOut = poL; peakOutR = poR;
        (void) tapeK;
    }

    // Phase alignment of the synth sub against the (low-passed) sample. Returns polarity and delay (ms, >0 delays the sub, <0 delays the sample).
    static std::pair<float, float> computeAlign (const Params& in, const Sample* s)
    {
        if (s == nullptr || s->l.empty()) return { 1.0f, 0.0f };
        constexpr double sr = 32000.0;
        Params q = in;
        q.drive = q.clip = q.tAtk = q.tSus = 0; q.hpf = 20; q.mudDb = q.subDb = q.airDb = 0; q.width = 1; q.monoBass = false;
        q.autoGain = false; q.human = 0; q.velSens = 0; q.outDb = 0; q.audIn = -100; q.trig = 0; q.fit = 0; q.keyMode = std::min (q.keyMode, 1);
        q.subPol = 1; q.subDelayMs = q.smpDelayMs = 0; q.subHarm = 0; q.bodyLvl = q.clickLvl = 0; q.smpSplit = 0; q.smpStart = 0;
        constexpr int N = 3072, L = 80;
        std::vector<float> a ((size_t) N), b ((size_t) N), z ((size_t) N), tmp ((size_t) N);
        float pa, pb, pc, pd;
        Core ca, cb;
        ca.prepare (sr); cb.prepare (sr);
        auto qa = q; qa.smpLvl = 0; qa.subLvl = 1; ca.setParams (qa); ca.setSample (s); ca.trigger (1.0f, 36);
        auto qb = q; qb.subLvl = 0; qb.smpLvl = 1; cb.setParams (qb); cb.setSample (s); cb.trigger (1.0f, 36);
        ca.process (nullptr, nullptr, a.data(), tmp.data(), N, pa, pb, pc, pd);
        cb.process (nullptr, nullptr, b.data(), tmp.data(), N, pa, pb, pc, pd);
        eezy::Biquad l1, l2; l1.lowPass (170.0, sr); l2.lowPass (170.0, sr);
        double eb = 0;
        for (auto& v : b) v = l2.process (l1.process (v));
        l1.reset(); l2.reset();
        for (size_t i = b.size(); i-- > 0;) b[i] = l2.process (l1.process (b[i])); // backwards pass: zero-phase low-pass
        for (auto v : b) eb += (double) v * v;
        if (eb < 1.0e-6) return { 1.0f, 0.0f };
        double best = 0; int bl = 0;
        for (int lag = -L; lag <= L; ++lag)
        {
            double c = 0;
            for (int i = std::max (0, -lag); i < N - 400 && i + lag < N; ++i) c += (double) a[(size_t) i] * b[(size_t) (i + lag)];
            if (std::abs (c) > std::abs (best)) { best = c; bl = lag; }
        }
        return { best >= 0 ? 1.0f : -1.0f, (float) (bl * 1000.0 / sr) };
    }

    // Overview waveform (peak per bucket) of the synth/sample voice with the given settings, for the editor display.
    static void renderPreview (const Params& in, const Sample* s, float* peaks, int points, float seconds)
    {
        constexpr double sr = 24000.0;
        Params q = in; q.audIn = -100; q.trig = 0; q.human = 0; q.autoGain = false;
        Core c; c.prepare (sr); c.setParams (q); c.setSample (s); c.trigger (1.0f, 36);
        const int N = (int) (sr * seconds);
        std::vector<float> l ((size_t) N), r ((size_t) N);
        float a, b, d, e;
        c.process (nullptr, nullptr, l.data(), r.data(), N, a, b, d, e);
        for (int k = 0; k < points; ++k)
        {
            const int i0 = (int) ((int64_t) N * k / points), i1 = juce::jmax (i0 + 1, (int) ((int64_t) N * (k + 1) / points));
            float mx = 0;
            for (int i = i0; i < i1 && i < N; ++i) mx = juce::jmax (mx, std::abs (l[(size_t) i]));
            peaks[k] = mx;
        }
    }

    // Fundamental of a sample's body (autocorrelation of the low-passed 35..140 ms window).
    static float detectF0 (const std::vector<float>& d, double rate)
    {
        const int i0 = (int) (0.030 * rate), n = (int) (0.110 * rate);
        if ((int) d.size() < i0 + n + (int) (0.03 * rate)) return 0.0f;
        std::vector<float> x ((size_t) n);
        eezy::Biquad l1, l2; l1.lowPass (260.0, rate); l2.lowPass (260.0, rate);
        for (int i = 0; i < i0; ++i) l2.process (l1.process (d[(size_t) i]));
        double e0 = 0;
        for (int i = 0; i < n; ++i) { x[(size_t) i] = l2.process (l1.process (d[(size_t) (i0 + i)])); e0 += (double) x[(size_t) i] * x[(size_t) i]; }
        if (e0 < 1.0e-5) return 0.0f;
        const int lmin = (int) (rate / 130.0), lmax = (int) (rate / 28.0);
        std::vector<double> nc;
        double best = 0;
        for (int lag = lmin; lag <= lmax && lag < n / 2; ++lag)
        {
            double c = 0, ea = 0, eb = 0;
            for (int i = 0; i + lag < n; ++i) { c += (double) x[(size_t) i] * x[(size_t) (i + lag)]; ea += (double) x[(size_t) i] * x[(size_t) i]; eb += (double) x[(size_t) (i + lag)] * x[(size_t) (i + lag)]; }
            nc.push_back (c / std::sqrt (ea * eb + 1.0e-12));
            best = std::max (best, nc.back());
        }
        int bl = 0; // first local maximum close to the best: avoids picking a multiple of the period
        for (size_t k = 1; k + 1 < nc.size(); ++k)
            if (nc[k] >= 0.9 * best && nc[k] >= nc[k - 1] && nc[k] >= nc[k + 1]) { bl = lmin + (int) k; break; }
        if (bl == 0) return 0.0f;
        return best > 0.6 ? (float) (rate / bl) : 0.0f;
    }

private:
    static bool ne (float a, float b) noexcept { return std::abs (a - b) > 1.0e-9f; }
    float rnd() noexcept { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    float rnd2() noexcept { return rnd() * 2.0f - 1.0f; }
    uint32_t next() noexcept { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
    static float softClip (float v) noexcept { const float u = juce::jlimit (-1.0f, 1.0f, v); return 1.5f * u - 0.5f * u * u * u; }
    static float safe (float v) noexcept
    {
        const float a = std::abs (v);
        if (a < 0.9f) return v;
        const float o = 0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f);
        return v < 0 ? -o : o;
    }
    float sat (float v, float g, float gInv, size_t c) noexcept
    {
        switch (p.satType)
        {
            case 1: // tube: asymmetric, DC-blocked
            {
                const float bias = 0.25f * p.drive;
                const float y = (eezy::rtanh (g * v + bias) - eezy::rtanh (bias)) * gInv;
                const float o = y - dcx[c] + 0.9985f * dc[c]; dcx[c] = y; dc[c] = o; return o;
            }
            case 2: // tape: soft, with the top rolled off as drive rises
            {
                const float y = eezy::rtanh (g * 0.8f * v) * gInv * 1.1f;
                tapeLp[c] += (0.35f + 0.65f * (1.0f - p.drive)) * (y - tapeLp[c]);
                return tapeLp[c];
            }
            default: return eezy::rtanh (g * v) * gInv;
        }
    }
    static float herm (const std::vector<float>& d, double pos) noexcept
    {
        const int i = (int) pos; const float t = (float) (pos - i);
        const float y0 = d[(size_t) juce::jmax (0, i - 1)], y1 = d[(size_t) i], y2 = d[(size_t) i + 1], y3 = d[(size_t) i + 2];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
    static void peakingEq (eezy::Biquad& b, double hz, double db, double sr, double q)
    {
        const double A = std::pow (10.0, db / 40.0), w = eezy::Biquad::w0 (hz, sr), cs = std::cos (w), al = std::sin (w) / (2 * q);
        b.set (1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A);
    }
    static void shelf (eezy::Biquad& b, bool high, double hz, double db, double sr)
    {
        const double A = std::pow (10.0, db / 40.0), w = eezy::Biquad::w0 (hz, sr), cs = std::cos (w), sn = std::sin (w);
        const double al = sn / 2.0 * std::sqrt (2.0), t = 2.0 * std::sqrt (A) * al;
        if (high) b.set (A * ((A + 1) + (A - 1) * cs + t), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - t),
                         (A + 1) - (A - 1) * cs + t, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - t);
        else b.set (A * ((A + 1) - (A - 1) * cs + t), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - t),
                    (A + 1) + (A - 1) * cs + t, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - t);
    }
    void updateFilters()
    {
        for (size_t c = 0; c < 2; ++c)
        {
            hp[c].highPass (p.hpf, fs);
            peakingEq (mud[c], p.mudHz, p.mudDb, fs, 1.1);
            shelf (sub[c], false, 70.0, p.subDb, fs);
            shelf (air[c], true, 7000.0, p.airDb, fs);
            sp1[c].highPass (juce::jmax (20.0f, p.smpSplit), fs); sp2[c] = sp1[c]; sp2[c].reset(); sp1[c].reset();
            const double w = eezy::Biquad::w0 (p.clickHz, fs), cs = std::cos (w), al = std::sin (w) / (2 * 0.9);
            click[c].set (al, 0, -al, 1 + al, -2 * cs, 1 - al);
        }
    }

    Params p;
    double fs = 44100.0, inv = 1.0 / 44100.0;
    const Sample* smp = nullptr;
    bool dirty = true, voice = false, smpOn = false, armed = true;
    double pitchEnd = 50, pitchDelta = 0, pd = 0.999, x = 0, xd = 0.9999, cd = 0.99, phSub = 0, phBody = 0, smpPos = 0, smpStep = 1;
    int64_t vt = 0; int subWait = 0, smpWait = 0, hold = 0;
    float ce = 0, nzLp = 0, gLevel = 1, gClick = 1;
    std::array<eezy::Biquad, 2> hp, mud, sub, air, sp1, sp2, click;
    std::array<float, 2> dc {}, dcx {}, tapeLp {};
    float envF = 0, envS = 0, shGain = 1, sideLp = 0, trigEnv = 0, pIn = 0, pOut = 0, agGain = 1, agTarget = 1;
    uint32_t seed = 0x9E3779B9u;
};
} // namespace kick
