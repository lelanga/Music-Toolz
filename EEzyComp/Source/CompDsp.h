#pragma once
#include "Params.h"

namespace cp
{
inline float toDb (float g) noexcept { return 20.0f * std::log10 (g + 1.0e-9f); }
inline float fromDb (float d) noexcept { return std::exp (d * 0.11512925f); } // 10^(d/20)
inline float coef (float ms, double sr) noexcept { return 1.0f - std::exp (-1.0f / (0.001f * juce::jmax (0.01f, ms) * (float) sr)); }

// Static curve (soft knee), returns gain change in dB (<= 0).
inline float staticGr (float x, float thr, float ratio, float knee) noexcept
{
    const float over = x - thr;
    const float slope = 1.0f / ratio - 1.0f;
    if (knee > 0.0f && std::abs (over) * 2.0f <= knee)
    {
        const float t = over + knee * 0.5f;
        return slope * t * t / (2.0f * knee);
    }
    return over > 0.0f ? slope * over : 0.0f;
}

// 2nd-order high-pass (RBJ), float TDF-II. Used for the sidechain filter and the mono-bass side filter.
struct HighPass
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void design (float hz, double sr) noexcept
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jlimit (5.0, sr * 0.45, (double) hz) / sr;
        const double cs = std::cos (w), alpha = std::sin (w) / (2.0 * 0.7071);
        const double a0 = 1.0 + alpha;
        b0 = (float) ((1.0 + cs) * 0.5 / a0); b1 = (float) (-(1.0 + cs) / a0); b2 = b0;
        a1 = (float) (-2.0 * cs / a0); a2 = (float) ((1.0 - alpha) / a0);
    }
    void reset() noexcept { z1 = z2 = 0.0f; }
    float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// Per-block settings shared by all detector channels.
struct DetectorSettings
{
    float thr = -18, ratio = 3, knee = 6, range = 40, rms = 0, feedback = 0, punch = 0, twoStage = 0;
    float aAtt = 0, aRel = 0, aRelSlow = 0, aRms = 0, aTrFast = 0, aTrFastRel = 0, aTrSlow = 0, aCrest = 0;
    bool smart = false;
};

// One detector + gain smoother. Works in the log domain; returns gain change in dB.
struct Detector
{
    float rmsSq = 0, grFast = 0, grSlow = 0, lastGr = 0;
    float trFast = -120, trSlow = -120, crestPk = -120, crestAvg = -120;

    void reset() noexcept { *this = Detector(); }

    // Instantaneous detector level (linear) for one sidechain sample, before linking.
    float level (float x, const DetectorSettings& s) noexcept
    {
        rmsSq += s.aRms * (x * x - rmsSq);
        const float pk = std::abs (x);
        return s.rms <= 0.0f ? pk : pk + s.rms * (std::sqrt (2.0f * rmsSq) - pk);
    }

    float process (float lvl, float thrOffset, const DetectorSettings& s) noexcept
    {
        const float xDb = toDb (lvl);
        const float det = xDb + s.feedback * lastGr;
        float target = juce::jmax (-s.range, staticGr (det, s.thr + thrOffset, s.ratio, s.knee));

        if (s.punch > 0.0f) // Transient Guard: back off the gain reduction during detected attacks
        {
            trFast += (xDb > trFast ? s.aTrFast : s.aTrFastRel) * (xDb - trFast);
            trSlow += s.aTrSlow * (xDb - trSlow);
            const float tr = juce::jlimit (0.0f, 1.0f, (trFast - trSlow - 2.0f) * 0.125f);
            target *= 1.0f - s.punch * tr;
        }

        grFast += (target < grFast ? s.aAtt : s.aRel) * (target - grFast);
        float gr = grFast;
        float w = s.twoStage;
        if (s.smart) // Smart Release: sustained material (low crest factor) leans on the slow stage
        {
            crestPk = xDb > crestPk ? xDb : crestPk + s.aCrest * (xDb - crestPk);
            crestAvg += s.aCrest * (xDb - crestAvg);
            w = juce::jmax (w, 0.8f * juce::jlimit (0.0f, 1.0f, (12.0f - (crestPk - crestAvg)) * 0.125f));
        }
        if (w > 0.0f)
        {
            grSlow += (target < grSlow ? s.aAtt : s.aRelSlow) * (target - grSlow);
            gr += w * (grSlow - grFast);
        }
        lastGr = gr;
        return gr;
    }
};

// Style-coloured saturation: odd/even = drive amount x style weights. Affects mostly peaks.
inline float saturate (float x, float odd, float even) noexcept
{
    const float v = juce::jlimit (-3.0f, 3.0f, x * 1.5f);
    const float t = v * (27.0f + v * v) / (27.0f + 9.0f * v * v) * (1.0f / 1.5f); // rational tanh
    return x + odd * (t - x) + even * 0.3f * t * t; // even term adds DC: caller runs a DC blocker
}

// Smooth safety ceiling: transparent below -1 dBFS, soft-saturates up to just under 0 dBFS.
inline float safeClip (float x) noexcept
{
    constexpr float t = 0.891f, room = 1.0f - t;
    const float a = std::abs (x);
    if (a <= t) return x;
    const float u = (a - t) / room;
    const float y = t + room * u / (1.0f + u);
    return x < 0.0f ? -y : y;
}
} // namespace cp
