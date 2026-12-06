#pragma once
#include "Params.h"
#include <juce_dsp/juce_dsp.h>

namespace lm
{
inline float toDb (float g) noexcept { return 20.0f * std::log10 (g + 1.0e-12f); }
inline float fromDb (float d) noexcept { return std::exp (d * 0.11512925f); }
inline float coef (float ms, double sr) noexcept { return 1.0f - std::exp (-1.0f / (0.001f * juce::jmax (0.001f, ms) * (float) sr)); }

// ---- Biquad (TDF-II, double) and RBJ designs ----------------------------------
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2) noexcept
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    void reset() noexcept { z1 = z2 = 0; }
    float process (float xf) noexcept
    {
        const double x = xf, y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void highPass (double hz, double sr, double q = 0.7071)
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (1.0, sr * 0.45, hz) / sr, cs = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
    }
    void lowPass (double hz, double sr, double q = 0.7071)
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (1.0, sr * 0.45, hz) / sr, cs = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + al, -2 * cs, 1 - al);
    }
    void shelf (bool high, double hz, double gainDb, double sr)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = juce::MathConstants<double>::twoPi * juce::jlimit (1.0, sr * 0.45, hz) / sr;
        const double cs = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sa = 2.0 * std::sqrt (A) * al;
        if (high)
            set (A * ((A + 1) + (A - 1) * cs + sa), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - sa),
                 (A + 1) - (A - 1) * cs + sa, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - sa);
        else
            set (A * ((A + 1) - (A - 1) * cs + sa), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - sa),
                 (A + 1) + (A - 1) * cs + sa, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - sa);
    }
    // ITU-R BS.1770 K-weighting at any rate (stage 1 shelf, stage 2 RLB high-pass), as used by open implementations.
    void kShelf (double sr)
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (juce::MathConstants<double>::pi * f0 / sr), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        set (Vh + Vb * K / Q + K * K, 2 * (K * K - Vh), Vh - Vb * K / Q + K * K, 1 + K / Q + K * K, 2 * (K * K - 1), 1 - K / Q + K * K);
    }
    void kHighPass (double sr)
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (juce::MathConstants<double>::pi * f0 / sr);
        set (1, -2, 1, 1 + K / Q + K * K, 2 * (K * K - 1), 1 - K / Q + K * K);
        b0 = 1.0; b1 = -2.0; b2 = 1.0; // the RLB stage keeps a unity numerator, as in BS.1770
    }
};

// ---- True-peak interpolator: polyphase windowed-sinc, 12 taps per phase ---------
// Phases estimate the signal between n - kDelay and n - kDelay + 1. kDelay = 6 input samples.
// The meter uses 4x (BS.1770); the limiter detects at 8x for extra safety margin on bright material.
template <int Phases>
struct TruePeakT
{
    static constexpr int kTaps = 12, kPhases = Phases, kDelay = 6;
    std::array<std::array<float, kTaps>, kPhases> h {};
    std::array<float, kTaps * 2> hist {};
    int pos = 0;

    TruePeakT()
    {
        constexpr int N = kTaps * kPhases;
        const auto besselI0 = [] (double v) { double sum = 1, term = 1; for (int k = 1; k < 30; ++k) { term *= (v / (2 * k)) * (v / (2 * k)); sum += term; } return sum; };
        constexpr double beta = 5.0; // Kaiser window: flat passband to ~20 kHz at 48 kHz
        for (int p = 0; p < kPhases; ++p)
        {
            double sum = 0;
            for (int k = 0; k < kTaps; ++k)
            {
                const int n = k * kPhases + (kPhases - 1 - p);
                const double t = (n - N * 0.5) / kPhases; // centre at tap N/2 = kDelay input samples
                const double sinc = std::abs (t) < 1e-9 ? 1.0 : std::sin (juce::MathConstants<double>::pi * t) / (juce::MathConstants<double>::pi * t);
                const double r = 2.0 * n / N - 1.0;
                const double w = besselI0 (beta * std::sqrt (juce::jmax (0.0, 1.0 - r * r))) / besselI0 (beta);
                h[(size_t) p][(size_t) k] = (float) (sinc * w);
                sum += sinc * w;
            }
            for (auto& v : h[(size_t) p]) v = (float) (v / sum);
        }
    }
    void reset() noexcept { hist.fill (0.0f); pos = 0; }
    // Push one sample; returns the largest |value| of the 4 interpolated points plus the delayed sample itself.
    float push (float x) noexcept
    {
        hist[(size_t) pos] = hist[(size_t) pos + kTaps] = x;
        pos = (pos + 1) % kTaps;
        const float* s = hist.data() + pos; // oldest .. newest
        float peak = std::abs (s[kTaps - 1 - kDelay]);
        for (int p = 0; p < kPhases; ++p)
        {
            float acc = 0.0f;
            for (int k = 0; k < kTaps; ++k) acc += h[(size_t) p][(size_t) k] * s[kTaps - 1 - k];
            peak = juce::jmax (peak, std::abs (acc));
        }
        return peak;
    }
    // Sample-peak only path with the same delay (keeps latency identical when true peak is off).
    float pushSamplePeak (float x) noexcept
    {
        hist[(size_t) pos] = hist[(size_t) pos + kTaps] = x;
        pos = (pos + 1) % kTaps;
        return std::abs (hist[(size_t) (pos + kTaps - 1 - kDelay)]);
    }
};
using TruePeak = TruePeakT<4>;

// ---- Clipper shapes (unity slope at 0, output bounded to +/-1) -----------------
inline float rtanh (float x) noexcept
{
    const float v = juce::jlimit (-3.0f, 3.0f, x);
    return v * (27.0f + v * v) / (27.0f + 9.0f * v * v);
}

inline float clipShape (ClipType t, float u) noexcept
{
    switch (t)
    {
        case ClipType::hard:   return juce::jlimit (-1.0f, 1.0f, u);
        case ClipType::soft:   return rtanh (u);
        case ClipType::smooth:
        {
            const float a = std::abs (u);
            if (a <= 0.7f) return u;
            const float y = 0.7f + 0.3f * rtanh ((a - 0.7f) / 0.3f);
            return u < 0.0f ? -y : y;
        }
        case ClipType::cubic:
        {
            const float v = juce::jlimit (-1.0f, 1.0f, u * (2.0f / 3.0f));
            return 1.5f * (v - v * v * v / 3.0f);
        }
        case ClipType::sine:   return std::abs (u) >= juce::MathConstants<float>::halfPi ? (u < 0.0f ? -1.0f : 1.0f) : std::sin (u);
        case ClipType::analog: return u >= 0.0f ? rtanh (u) : rtanh (u * 1.15f) / 1.15f; // slight asymmetry: a touch of 2nd harmonic
    }
    return u;
}

// ---- Saturation (one channel; runs at the oversampled rate) ---------------------
struct Saturator
{
    Biquad lp, hp, tone;
    float dcX = 0, dcY = 0, dcR = 0.9995f;
    SatType type = SatType::tape;
    double rate = 0;

    void prepare (SatType t, double sr)
    {
        if (t == type && juce::exactlyEqual (sr, rate)) return;
        type = t;
        rate = sr;
        lp.lowPass (150.0, sr);       // transformer: saturate the lows
        hp.highPass (3000.0, sr);     // exciter: harmonics from the highs
        tone.lowPass (t == SatType::tape ? 16000.0 : 14000.0, sr, 0.6); // tape / warm high-frequency softening
        dcR = (float) std::exp (-juce::MathConstants<double>::twoPi * 8.0 / sr);
        reset();
    }
    void reset() noexcept { lp.reset(); hp.reset(); tone.reset(); dcX = dcY = 0; }

    // amount 0..1
    float process (float x, float amount) noexcept
    {
        const float k = 1.0f + amount * 3.0f; // up to +12 dB into the shaper
        float y = x;
        switch (type)
        {
            case SatType::tape:
            {
                const float s = rtanh (k * x + 0.06f * amount) / k; // gentle compression, slight bias
                y = x + amount * (tone.process (s) - x);
                break;
            }
            case SatType::tube:
            {
                const float v = k * x;
                const float s = (v >= 0.0f ? rtanh (v) : rtanh (v * 0.6f) / 0.6f) / k; // asymmetric: even harmonics
                y = s;
                break;
            }
            case SatType::warm:
            {
                const float v = juce::jlimit (-1.5f, 1.5f, k * x * 0.8f);
                const float s = (v - v * v * v * (4.0f / 27.0f) + 0.08f * v * v) / (k * 0.8f);
                y = x + amount * (tone.process (s) - x);
                break;
            }
            case SatType::transformer:
            {
                const float lo = lp.process (x);
                const float k2 = 1.0f + amount * 5.0f;
                y = x - lo + rtanh (k2 * lo + 0.03f * amount) / k2;
                break;
            }
            case SatType::transistor:
            {
                const float v = juce::jlimit (-1.0f, 1.0f, k * x * (2.0f / 3.0f));
                y = 1.5f * (v - v * v * v / 3.0f) / k;
                break;
            }
            case SatType::console:
            {
                const float v = juce::jlimit (-1.2f, 1.2f, x * (1.0f + amount));
                y = x + amount * 0.35f * ((v - 0.15f * v * v * v + 0.04f * v * v) / (1.0f + amount) - x);
                break;
            }
            case SatType::exciter:
            {
                const float hi = hp.process (x);
                const float v = hi * (2.0f + 6.0f * amount);
                y = x + amount * 0.35f * (rtanh (v) + 0.5f * std::abs (rtanh (v))) / (2.0f + 6.0f * amount) * 4.0f;
                break;
            }
        }
        // DC blocker (even-order shapes and bias create a small offset).
        dcY = y - dcX + dcR * dcY;
        dcX = y;
        return dcY;
    }
};

// ---- Lookahead brickwall limiter ------------------------------------------------
// Peak (or true peak) -> required gain -> sliding-window minimum (attack + hold) -> box filter (smooth attack ramp)
// -> program-dependent release -> applied to the audio delayed by the window.
class Limiter
{
public:
    struct Settings
    {
        float ceiling = 1.0f, attackMs = 2.0f, holdMs = 3.0f, releaseMs = 80.0f, fast = 0.3f, slow = 2.5f, link = 1.0f, sideExp = 1.0f;
        bool truePeak = true, autoRelease = true, midSide = false;
    };

    void prepare (double sampleRate, float maxAttackMs)
    {
        sr = sampleRate;
        wMax = juce::jmax (2, (int) std::ceil (maxAttackMs * 0.001 * sr));
        const int holdMax = (int) std::ceil (0.02 * sr);
        ringSize = juce::nextPowerOfTwo (wMax + holdMax + 16);
        for (auto& c : ch)
        {
            c.r.assign ((size_t) ringSize, 1.0f);
            c.dqPos.assign ((size_t) ringSize, 0);
            c.dqVal.assign ((size_t) ringSize, 1.0f);
            c.box.assign ((size_t) wMax, 1.0f);
            c.gainDelay.assign ((size_t) juce::nextPowerOfTwo (wMax + 1), 1.0f);
            c.audio.assign ((size_t) ringSize, 0.0f);
            c.tp.reset();
            c.head = c.tail = 0;
            c.boxPos = 0;
            c.boxSum = (double) wMax;
            c.g = 1.0f;
            c.grAvg = 0.0f;
        }
        w = wMax;
        n = 0;
    }

    int latency() const noexcept { return wMax - 1 + TruePeak::kDelay; }

    void setWindow (int newW) noexcept
    {
        newW = juce::jlimit (2, wMax, newW);
        if (newW == w) return;
        w = newW;
        for (auto& c : ch) // rebuild the running sum over the newest w held values
        {
            double s = 0;
            for (int i = 1; i <= w; ++i) s += c.box[(size_t) ((c.boxPos - i + wMax) % wMax)];
            c.boxSum = s;
        }
    }

    // In-place. Returns the minimum gain applied in this block (linear).
    float process (float* l, float* r, int num, const Settings& s, float* deltaL = nullptr, float* deltaR = nullptr) noexcept
    {
        const int numCh = r != nullptr ? 2 : 1;
        const int hold = (int) (s.holdMs * 0.001f * (float) sr);
        const int win = w + hold;
        const float target = s.truePeak ? s.ceiling * 0.989f : s.ceiling; // ~0.1 dB guard for inter-sample accuracy
        const float aRel = coef (s.releaseMs, sr), aFast = coef (s.releaseMs * s.fast, sr), aSlow = coef (s.releaseMs * s.slow, sr);
        const float aAvg = coef (400.0f, sr);
        const int gdMask = (int) ch[0].gainDelay.size() - 1, aMask = ringSize - 1;
        const int gainLag = wMax - w;
        const int audioLag = wMax - 1 + TruePeak::kDelay;
        float minGain = 1.0f;

        for (int i = 0; i < num; ++i, ++n)
        {
            float x[2] = { l[i], numCh > 1 ? r[i] : 0.0f };
            float req[2] = { 1.0f, 1.0f };
            for (int c = 0; c < numCh; ++c)
            {
                auto& st = ch[(size_t) c];
                const float pkNow = s.truePeak ? st.tp.push (x[c]) : st.tp.pushSamplePeak (x[c]);
                // An inter-sample peak sits between two samples: both of them must be turned down for it.
                const float pk = juce::jmax (pkNow, st.prevPeak);
                st.prevPeak = s.truePeak ? pkNow : 0.0f;
                req[c] = pk > target ? target / pk : 1.0f;
            }
            if (numCh > 1) // link: blend each channel's requirement toward the shared minimum
            {
                const float m = juce::jmin (req[0], req[1]);
                req[0] += s.link * (m - req[0]);
                req[1] += s.link * (m - req[1]);
            }

            float out[2] {};
            for (int c = 0; c < numCh; ++c)
            {
                auto& st = ch[(size_t) c];
                // Sliding-window minimum (monotonic deque) over attack + hold.
                while (st.head != st.tail && st.dqVal[(size_t) ((st.tail - 1) & aMask)] >= req[c]) st.tail = (st.tail - 1) & aMask;
                st.dqPos[(size_t) st.tail] = n;
                st.dqVal[(size_t) st.tail] = req[c];
                st.tail = (st.tail + 1) & aMask;
                while (st.dqPos[(size_t) st.head] <= n - win) st.head = (st.head + 1) & aMask;
                const float held = st.dqVal[(size_t) st.head];

                // Box filter over w samples: a linear attack ramp that is never above the requirement.
                const float old = st.box[(size_t) ((st.boxPos - w + wMax) % wMax)];
                st.boxSum += (double) held - (double) old;
                st.box[(size_t) st.boxPos] = held;
                st.boxPos = (st.boxPos + 1) % wMax;
                const float boxed = juce::jmin (1.0f, (float) (st.boxSum / (double) w));

                // Release: follow downward instantly, recover with a program-dependent time constant.
                if (boxed < st.g) st.g = boxed;
                else
                {
                    float a = aRel;
                    if (s.autoRelease)
                    {
                        const float grDb = -toDb (st.g);
                        st.grAvg += aAvg * (grDb - st.grAvg);
                        a = grDb > st.grAvg + 1.0f ? aFast : aSlow; // spikes recover fast, sustained reduction slowly
                    }
                    st.g += a * (boxed - st.g);
                }

                // Align the gain with the audio (window may be shorter than the fixed latency).
                st.gainDelay[(size_t) (n & gdMask)] = st.g;
                const float gApplied = st.gainDelay[(size_t) ((n - gainLag) & gdMask)];

                st.audio[(size_t) (n & aMask)] = x[c];
                out[c] = st.audio[(size_t) ((n - audioLag) & aMask)];
                minGain = juce::jmin (minGain, gApplied);
                x[c] = gApplied; // reuse as the gain for this channel
            }

            float yl, yr;
            if (numCh > 1 && s.midSide)
            {
                const float g = juce::jmin (x[0], x[1]);
                const float gs = juce::exactlyEqual (s.sideExp, 1.0f) ? g : std::pow (g, s.sideExp);
                const float m = 0.5f * (out[0] + out[1]), sd = 0.5f * (out[0] - out[1]);
                yl = m * g + sd * gs;
                yr = m * g - sd * gs;
            }
            else
            {
                yl = out[0] * x[0];
                yr = numCh > 1 ? out[1] * x[1] : 0.0f;
            }
            // Final guard: never pass a sample above the ceiling.
            yl = juce::jlimit (-s.ceiling, s.ceiling, yl);
            yr = juce::jlimit (-s.ceiling, s.ceiling, yr);
            if (deltaL != nullptr) { deltaL[i] = out[0] - yl; if (numCh > 1 && deltaR != nullptr) deltaR[i] = out[1] - yr; }
            l[i] = yl;
            if (numCh > 1) r[i] = yr;
        }
        return minGain;
    }

private:
    struct Chan
    {
        std::vector<float> r, dqVal, box, gainDelay, audio;
        std::vector<long> dqPos;
        TruePeakT<8> tp;
        int head = 0, tail = 0, boxPos = 0;
        double boxSum = 0;
        float g = 1.0f, grAvg = 0.0f, prevPeak = 0.0f;
    };
    std::array<Chan, 2> ch;
    double sr = 44100.0;
    int wMax = 2, w = 2, ringSize = 0;
    long n = 0;
};

// ---- Loudness meter: BS.1770 / EBU R128 (M, S, I, LRA), true peak, RMS, correlation --
class LoudnessMeter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& k : kw) { k[0].kShelf (sr); k[1].kHighPass (sr); k[0].reset(); k[1].reset(); }
        blockLen = juce::jmax (1, (int) std::round (sr * 0.1));
        aCorr = coef (300.0f, sr);
        reset();
    }

    void reset()
    {
        sub.fill (0.0); subCount = 0; subPos = 0; acc = 0; accN = 0;
        histI.fill (0); histS.fill (0);
        momentary = shortTerm = integrated = -120.0f; lra = 0.0f;
        tpMax = 0.0f; tpRecent.fill (0.0f); tpBlock = 0.0f;
        rmsAcc = 0; sLL = sRR = sLR = 0; correlation = 1.0f;
        for (auto& t : tp) t.reset();
        for (auto& k : kw) { k[0].reset(); k[1].reset(); }
    }

    // Returns true when a new 100 ms block finished (values updated).
    bool process (const float* l, const float* r, int num, bool measureTruePeak = true)
    {
        bool updated = false;
        for (int i = 0; i < num; ++i)
        {
            const float xl = l[i], xr = r != nullptr ? r[i] : xl;
            const float kl = kw[0][1].process (kw[0][0].process (xl));
            const float kr = r != nullptr ? kw[1][1].process (kw[1][0].process (xr)) : kl;
            acc += (double) kl * kl + (r != nullptr ? (double) kr * kr : 0.0);
            rmsAcc += (double) xl * xl + (double) xr * xr;
            sLL += aCorr * (xl * xl - sLL); sRR += aCorr * (xr * xr - sRR); sLR += aCorr * (xl * xr - sLR);
            if (measureTruePeak)
                tpBlock = juce::jmax (tpBlock, tp[0].push (xl), r != nullptr ? tp[1].push (xr) : 0.0f);
            if (++accN >= blockLen) { finishBlock (r != nullptr ? 2 : 1); updated = true; }
        }
        return updated;
    }

    float momentary = -120, shortTerm = -120, integrated = -120, lra = 0, tpMax = 0, rmsDb = -120, correlation = 1;
    float truePeakRecentDb() const noexcept { return toDb (*std::max_element (tpRecent.begin(), tpRecent.end())); }
    double shortTermPower() const noexcept { return lastShortPower; }

private:
    static constexpr int kBins = 800; // 0.1 LU bins from -70 LUFS
    static float powerToLufs (double p) noexcept { return p > 0 ? (float) (-0.691 + 10.0 * std::log10 (p)) : -120.0f; }
    static int binOf (float lufs) noexcept { return juce::jlimit (0, kBins - 1, (int) ((lufs + 70.0f) * 10.0f)); }
    static float lufsOf (int bin) noexcept { return (float) bin * 0.1f - 70.0f + 0.05f; }

    void finishBlock (int channels)
    {
        juce::ignoreUnused (channels);
        sub[(size_t) subPos] = acc / (double) accN;
        rmsDb = toDb ((float) std::sqrt (rmsAcc / (2.0 * accN))) + 3.01f; // AES17 sine-referenced RMS
        acc = 0; rmsAcc = 0; accN = 0;
        subPos = (subPos + 1) % 30;
        subCount = juce::jmin (subCount + 1, 30);

        const auto meanLast = [this] (int count)
        {
            double s = 0;
            for (int k = 1; k <= count; ++k) s += sub[(size_t) ((subPos - k + 30) % 30)];
            return s / (double) count;
        };
        if (subCount >= 4)
        {
            const double pm = meanLast (4);
            momentary = powerToLufs (pm);
            if (momentary > -70.0f) ++histI[(size_t) binOf (momentary)]; // 400 ms blocks, 75 % overlap
        }
        if (subCount >= 30)
        {
            lastShortPower = meanLast (30);
            shortTerm = powerToLufs (lastShortPower);
            if (shortTerm > -70.0f) ++histS[(size_t) binOf (shortTerm)];
        }
        else if (subCount > 0)
        {
            lastShortPower = meanLast (subCount);
            shortTerm = powerToLufs (lastShortPower);
        }
        integrated = gatedMean (histI, -10.0f);
        computeLra();

        tpRecent[(size_t) tpPos] = tpBlock;
        tpPos = (tpPos + 1) % (int) tpRecent.size();
        tpMax = juce::jmax (tpMax, tpBlock);
        tpBlock = 0.0f;
        const double den = std::sqrt ((double) sLL * sRR);
        correlation = den > 1.0e-10 ? (float) juce::jlimit (-1.0, 1.0, (double) sLR / den) : 1.0f;
    }

    float gatedMean (const std::array<int, kBins>& h, float relGate) const
    {
        double p = 0; long cnt = 0;
        for (int b = 0; b < kBins; ++b) if (h[(size_t) b] > 0) { p += h[(size_t) b] * std::pow (10.0, (lufsOf (b) + 0.691) / 10.0); cnt += h[(size_t) b]; }
        if (cnt == 0) return -120.0f;
        const float gate = powerToLufs (p / (double) cnt) + relGate;
        p = 0; cnt = 0;
        for (int b = binOf (gate); b < kBins; ++b) if (h[(size_t) b] > 0) { p += h[(size_t) b] * std::pow (10.0, (lufsOf (b) + 0.691) / 10.0); cnt += h[(size_t) b]; }
        return cnt > 0 ? powerToLufs (p / (double) cnt) : -120.0f;
    }

    void computeLra()
    {
        const float absGated = gatedMean (histS, 0.0f);
        if (absGated < -100.0f) { lra = 0.0f; return; }
        // EBU Tech 3342: relative gate -20 LU (computed on the absolute-gated mean of short-term values).
        double p = 0; long cnt = 0;
        for (int b = 0; b < kBins; ++b) if (histS[(size_t) b] > 0) { p += histS[(size_t) b] * std::pow (10.0, (lufsOf (b) + 0.691) / 10.0); cnt += histS[(size_t) b]; }
        const int start = binOf (powerToLufs (p / (double) cnt) - 20.0f);
        long total = 0;
        for (int b = start; b < kBins; ++b) total += histS[(size_t) b];
        if (total < 2) { lra = 0.0f; return; }
        long run = 0; float lo = 0, hi = 0; bool haveLo = false;
        for (int b = start; b < kBins; ++b)
        {
            run += histS[(size_t) b];
            if (! haveLo && run >= (long) std::ceil (total * 0.10)) { lo = lufsOf (b); haveLo = true; }
            if (run >= (long) std::ceil (total * 0.95)) { hi = lufsOf (b); break; }
        }
        lra = juce::jmax (0.0f, hi - lo);
    }

    double sr = 48000;
    std::array<std::array<Biquad, 2>, 2> kw;
    std::array<TruePeak, 2> tp;
    std::array<double, 30> sub {};
    std::array<int, kBins> histI {}, histS {};
    std::array<float, 30> tpRecent {};
    int tpPos = 0;
    int subCount = 0, subPos = 0, accN = 0, blockLen = 4800;
    double acc = 0, rmsAcc = 0, lastShortPower = 0;
    float tpBlock = 0, sLL = 0, sRR = 0, sLR = 0, aCorr = 0.001f;
};
} // namespace lm
