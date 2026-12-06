#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace eezy
{
inline float toDb (float g) noexcept { return 20.0f * std::log10 (g + 1.0e-12f); }
inline float fromDb (float d) noexcept { return std::exp (d * 0.11512925f); }
inline float rtanh (float x) noexcept
{
    const float v = juce::jlimit (-3.0f, 3.0f, x);
    return v * (27.0f + v * v) / (27.0f + 9.0f * v * v);
}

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
    static double w0 (double hz, double sr) { return juce::MathConstants<double>::twoPi * juce::jlimit (1.0, sr * 0.45, hz) / sr; }
    void lowPass (double hz, double sr, double q = 0.70710678)
    {
        const double w = w0 (hz, sr), cs = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + al, -2 * cs, 1 - al);
    }
    void highPass (double hz, double sr, double q = 0.70710678)
    {
        const double w = w0 (hz, sr), cs = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
    }
    void allPass (double hz, double sr, double q = 0.70710678)
    {
        const double w = w0 (hz, sr), cs = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 - al, -2 * cs, 1 + al, 1 + al, -2 * cs, 1 - al);
    }
};

// Phase-flat N-band splitter: sequential Linkwitz-Riley 4th order crossovers, with all-pass compensation so the bands sum flat.
template <int N>
class MultiBand
{
public:
    static_assert (N >= 2 && N <= 8, "2..8 bands");
    void design (const std::array<float, N - 1>& freqs, double sr)
    {
        for (int k = 0; k < N - 1; ++k)
        {
            lp1[(size_t) k].lowPass (freqs[(size_t) k], sr); lp2[(size_t) k] = lp1[(size_t) k];
            hp1[(size_t) k].highPass (freqs[(size_t) k], sr); hp2[(size_t) k] = hp1[(size_t) k];
            for (int j = 0; j < k; ++j) ap[(size_t) j][(size_t) k].allPass (freqs[(size_t) k], sr);
        }
    }
    void reset()
    {
        for (int k = 0; k < N - 1; ++k)
        {
            lp1[(size_t) k].reset(); lp2[(size_t) k].reset(); hp1[(size_t) k].reset(); hp2[(size_t) k].reset();
            for (int j = 0; j < N - 1; ++j) ap[(size_t) j][(size_t) k].reset();
        }
    }
    // Coefficients are shared between filters, states are per filter: copy coefficients only when redesigning.
    void split (float x, float* out) noexcept
    {
        float rem = x;
        for (int k = 0; k < N - 1; ++k)
        {
            out[k] = lp2[(size_t) k].process (lp1[(size_t) k].process (rem));
            rem = hp2[(size_t) k].process (hp1[(size_t) k].process (rem));
        }
        out[N - 1] = rem;
        for (int j = 0; j < N - 2; ++j)
            for (int k = j + 1; k < N - 1; ++k) out[j] = ap[(size_t) j][(size_t) k].process (out[j]);
    }
private:
    std::array<Biquad, N> lp1, lp2, hp1, hp2;
    std::array<std::array<Biquad, N>, N> ap;
};

// Peak meter feed shared by the plug-ins.
inline void peakStore (std::atomic<float>& a, float v) noexcept { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); }
} // namespace eezy
