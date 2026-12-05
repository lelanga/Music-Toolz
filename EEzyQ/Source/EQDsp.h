#pragma once
#include "Params.h"
#include <array>
#include <cmath>
#include <complex>

namespace eq
{
// ---- Filter design ----------------------------------------------------------
// Biquad coefficients normalised so a0 = 1. Designs follow the standard bilinear-transform
// (RBJ "Audio EQ Cookbook") formulas; cuts are Butterworth cascades.
struct Coeffs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

constexpr int kMaxSections = 8;

struct BandDesign
{
    int numSections = 0;
    std::array<Coeffs, kMaxSections> s {};
};

struct BandSettings
{
    Type type = Type::bell;
    float freq = 1000.0f, gainDb = 0.0f, q = 0.71f;
    int slope = 2;
};

namespace detail
{
    inline Coeffs normalise (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    inline Coeffs firstOrder (bool highPass, double w0)
    {
        const double k = std::tan (w0 * 0.5);
        const double a0 = k + 1.0;
        return highPass ? Coeffs { 1.0 / a0, -1.0 / a0, 0.0, (k - 1.0) / a0, 0.0 }
                        : Coeffs { k / a0, k / a0, 0.0, (k - 1.0) / a0, 0.0 };
    }
}

inline BandDesign design (const BandSettings& b, double sampleRate)
{
    using namespace detail;
    BandDesign d;
    const double f = juce::jlimit (5.0, sampleRate * 0.4995, (double) b.freq);
    const double w0 = juce::MathConstants<double>::twoPi * f / sampleRate;
    const double cw = std::cos (w0), sw = std::sin (w0);
    const double q = juce::jmax (0.05, (double) b.q);
    const double alpha = sw / (2.0 * q);
    const double A = std::pow (10.0, b.gainDb / 40.0);

    switch (b.type)
    {
        case Type::bell:
            d.numSections = 1;
            d.s[0] = normalise (1 + alpha * A, -2 * cw, 1 - alpha * A, 1 + alpha / A, -2 * cw, 1 - alpha / A);
            break;
        case Type::lowShelf:
        case Type::highShelf:
        {
            const double sa = 2.0 * std::sqrt (A) * alpha;
            d.numSections = 1;
            if (b.type == Type::lowShelf)
                d.s[0] = normalise (A * ((A + 1) - (A - 1) * cw + sa), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - sa),
                                    (A + 1) + (A - 1) * cw + sa, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sa);
            else
                d.s[0] = normalise (A * ((A + 1) + (A - 1) * cw + sa), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - sa),
                                    (A + 1) - (A - 1) * cw + sa, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - sa);
            break;
        }
        case Type::lowCut:
        case Type::highCut:
        {
            const bool hp = b.type == Type::lowCut;
            const int order = slopeDbPerOct (juce::jlimit (0, 6, b.slope)) / 6;
            if (order == 1) { d.numSections = 1; d.s[0] = firstOrder (hp, w0); break; }

            // Butterworth: order/2 second-order sections. Resonance (q) shapes the last section,
            // so 0.71 gives a flat Butterworth response and higher values add a peak at the corner.
            const int n = order / 2;
            d.numSections = n;
            for (int k = 0; k < n; ++k)
            {
                double qk = 1.0 / (2.0 * std::cos (juce::MathConstants<double>::pi * (2 * k + 1) / (4.0 * n)));
                if (k == n - 1) qk *= q / 0.7071;
                const double a = sw / (2.0 * qk);
                d.s[(size_t) k] = hp ? normalise ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + a, -2 * cw, 1 - a)
                                     : normalise ((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + a, -2 * cw, 1 - a);
            }
            break;
        }
        case Type::notch:
            d.numSections = 1;
            d.s[0] = normalise (1, -2 * cw, 1, 1 + alpha, -2 * cw, 1 - alpha);
            break;
        case Type::bandPass:
            d.numSections = 1;
            d.s[0] = normalise (alpha, 0, -alpha, 1 + alpha, -2 * cw, 1 - alpha);
            break;
    }
    return d;
}

// Magnitude (linear) of a design at frequency f, for drawing curves.
inline double magnitudeAt (const BandDesign& d, double f, double sampleRate)
{
    const double w = juce::MathConstants<double>::twoPi * f / sampleRate;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    double mag = 1.0;
    for (int i = 0; i < d.numSections; ++i)
    {
        const auto& c = d.s[(size_t) i];
        mag *= std::abs ((c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2));
    }
    return mag;
}

// ---- Runtime ----------------------------------------------------------------
struct Biquad // transposed direct form II, double precision state for stable low-frequency cuts
{
    Coeffs c;
    double z1 = 0, z2 = 0;
    float process (float xf) noexcept
    {
        const double x = xf;
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return (float) y;
    }
    void reset() noexcept { z1 = z2 = 0; }
};

struct Cascade
{
    std::array<Biquad, kMaxSections> st;
    int n = 0;
    void set (const BandDesign& d) noexcept
    {
        if (d.numSections != n) for (auto& s : st) s.reset();
        n = d.numSections;
        for (int i = 0; i < n; ++i) st[(size_t) i].c = d.s[(size_t) i];
    }
    float process (float x) noexcept { for (int i = 0; i < n; ++i) x = st[(size_t) i].process (x); return x; }
    void reset() noexcept { for (auto& s : st) s.reset(); }
};

struct BandTarget
{
    bool on = false;
    BandSettings s;
    Place place = Place::stereo;
    float dynThr = -24.0f, dynRange = 0.0f;
};

class Band
{
public:
    void prepare (double sr) noexcept
    {
        sampleRate = sr;
        freq.reset (sr, 0.03); gain.reset (sr, 0.03); q.reset (sr, 0.03);
        attack = (float) std::exp (-1.0 / (0.005 * sr));
        release = (float) std::exp (-1.0 / (0.12 * sr));
        reset();
        initialised = false;
    }

    void reset() noexcept
    {
        for (auto& c : filt) c.reset();
        for (auto& d : detector) d.reset();
        env = 0.0f;
        dynOffsetDb = 0.0f;
    }

    void setTarget (const BandTarget& t) noexcept
    {
        if (! initialised || t.s.type != target.s.type || t.s.slope != target.s.slope || (t.on && ! target.on))
        {
            freq.setCurrentAndTargetValue (t.s.freq); gain.setCurrentAndTargetValue (t.s.gainDb); q.setCurrentAndTargetValue (t.s.q);
            if (initialised) reset();
            initialised = true;
            dirty = true;
        }
        freq.setTargetValue (t.s.freq); gain.setTargetValue (t.s.gainDb); q.setTargetValue (t.s.q);
        if (! juce::exactlyEqual (t.s.freq, target.s.freq) || ! juce::exactlyEqual (t.s.gainDb, target.s.gainDb) || ! juce::exactlyEqual (t.s.q, target.s.q))
            dirty = true;
        target = t;
        if (! dynamicActive()) dynOffsetDb = 0.0f;
    }

    bool isOn() const noexcept { return target.on; }
    float getDynOffsetDb() const noexcept { return dynOffsetDb; }

    // l/r are processed in place; r may be null for mono.
    void process (float* l, float* r, int numSamples) noexcept
    {
        if (! target.on) return;
        const bool dyn = dynamicActive();
        const bool msMode = r != nullptr && (target.place == Place::mid || target.place == Place::side);
        const bool useL = r == nullptr || target.place != Place::right;
        const bool useR = r != nullptr && (target.place == Place::stereo || target.place == Place::right);

        for (int start = 0; start < numSamples; start += kChunk)
        {
            const int n = juce::jmin (kChunk, numSamples - start);
            if (dirty || dyn || freq.isSmoothing() || gain.isSmoothing() || q.isSmoothing())
                updateCoefficients (n);

            for (int i = start; i < start + n; ++i)
            {
                float a = l[i], b = r != nullptr ? r[i] : 0.0f;
                if (msMode) { const float m = 0.5f * (a + b), s = 0.5f * (a - b); a = m; b = s; }
                float& x = (msMode && target.place == Place::side) ? b : a; // channel 0 path (L / M / S)

                if (dyn)
                {
                    float level = std::abs (detector[0].process (msMode ? x : (useL ? a : b)));
                    if (useL && useR) level = juce::jmax (level, std::abs (detector[1].process (b)));
                    env = level > env ? level + attack * (env - level) : level + release * (env - level);
                }

                if (msMode) x = filt[0].process (x);
                else
                {
                    if (useL) a = filt[0].process (a);
                    if (useR) b = filt[1].process (b);
                }

                if (msMode) { const float m = a, s = b; a = m + s; b = m - s; }
                l[i] = a;
                if (r != nullptr) r[i] = b;
            }
        }
    }

private:
    static constexpr int kChunk = 16;

    bool dynamicActive() const noexcept { return target.on && hasGain (target.s.type) && std::abs (target.dynRange) > 0.01f; }

    void updateCoefficients (int advance) noexcept
    {
        BandSettings s = target.s;
        s.freq = freq.skip (advance);
        s.gainDb = gain.skip (advance);
        s.q = q.skip (advance);

        if (dynamicActive())
        {
            const float levelDb = juce::Decibels::gainToDecibels (env, -120.0f);
            const float amount = juce::jlimit (0.0f, 1.0f, (levelDb - target.dynThr) / 6.0f); // full range 6 dB over threshold
            const float offset = amount * target.dynRange;
            dynOffsetDb = offset;
            s.gainDb += offset;

            BandSettings det { Type::bandPass, s.freq, 0.0f, juce::jlimit (0.5f, 8.0f, s.q), 0 };
            const auto dd = design (det, sampleRate);
            for (auto& d : detector) d.c = dd.s[0];
        }

        const auto d = design (s, sampleRate);
        for (auto& c : filt) c.set (d);
        dirty = false;
    }

    double sampleRate = 44100.0;
    BandTarget target;
    std::array<Cascade, 2> filt;
    std::array<Biquad, 2> detector;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freq, q;
    juce::SmoothedValue<float> gain;
    float env = 0.0f, attack = 0.99f, release = 0.999f;
    std::atomic<float> dynOffsetDb { 0.0f };
    bool dirty = true, initialised = false;
};
} // namespace eq
