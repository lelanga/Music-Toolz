// EEzy Synth wavetable + sample data (original code). No JUCE dependency: unit-testable stand-alone.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace es
{
constexpr int kN = 2048;       // samples per wavetable frame
constexpr int kLevels = 10;    // mip levels: level l keeps 1024>>l harmonics
constexpr int kMaxFrames = 128;
constexpr double kPi = 3.14159265358979323846;

inline void fft (std::vector<std::complex<double>>& a, bool inverse)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = 2.0 * kPi / (double) len * (inverse ? 1.0 : -1.0);
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl;
            }
        }
    }
    if (inverse) for (auto& x : a) x /= (double) n;
}

// Band-limited mip-mapped wavetable. Every frame stores kLevels tables, each with fewer harmonics, so the
// oscillator can pick the level that stays below Nyquist for the note: alias-free without oversampling.
struct Wavetable
{
    std::string name = "Empty";
    int frames = 0, stride = 0;
    std::array<int, kLevels> size {}, offset {};
    std::vector<float> data; // frames * stride
    std::vector<float> raw;  // frames * kN time-domain source (kept for state save / re-build)

    const float* table (int frame, int level) const noexcept { return data.data() + (size_t) frame * (size_t) stride + (size_t) offset[(size_t) level]; }

    static std::shared_ptr<Wavetable> make (const std::vector<float>& rawFrames, int nFrames, const std::string& nm)
    {
        auto w = std::make_shared<Wavetable>();
        nFrames = std::max (1, std::min (nFrames, kMaxFrames));
        w->name = nm; w->frames = nFrames;
        w->raw.assign (rawFrames.begin(), rawFrames.begin() + (size_t) nFrames * kN);
        // global normalisation (keeps relative frame loudness), DC removed per frame
        float peak = 1.0e-9f;
        for (int f = 0; f < nFrames; ++f)
        {
            double dc = 0; for (int i = 0; i < kN; ++i) dc += w->raw[(size_t) f * kN + (size_t) i];
            dc /= kN;
            for (int i = 0; i < kN; ++i) { auto& s = w->raw[(size_t) f * kN + (size_t) i]; s -= (float) dc; peak = std::max (peak, std::fabs (s)); }
        }
        const float norm = 0.95f / peak;
        for (auto& s : w->raw) s *= norm;
        int off = 0;
        for (int l = 0; l < kLevels; ++l)
        {
            const int h = 1024 >> l;
            w->size[(size_t) l] = h >= 512 ? 2048 : std::max (512, 4 * h);
            w->offset[(size_t) l] = off; off += w->size[(size_t) l];
        }
        w->stride = off;
        w->data.assign ((size_t) nFrames * (size_t) w->stride, 0.0f);
        std::vector<std::complex<double>> X (kN), Y;
        for (int f = 0; f < nFrames; ++f)
        {
            for (int i = 0; i < kN; ++i) X[(size_t) i] = w->raw[(size_t) f * kN + (size_t) i];
            fft (X, false);
            for (int l = 0; l < kLevels; ++l)
            {
                const int n = w->size[(size_t) l], H = std::min (1024 >> l, n / 2 - 1);
                Y.assign ((size_t) n, { 0, 0 });
                for (int k = 1; k <= H; ++k)
                {
                    double win = 1.0;
                    if (l > 0) { const double x = kPi * k / (H + 1.0); win = std::sin (x) / x; } // sigma factor: tames Gibbs ringing
                    const auto v = X[(size_t) k] * (win * (double) n / (double) kN);
                    Y[(size_t) k] = v; Y[(size_t) (n - k)] = std::conj (v);
                }
                fft (Y, true);
                float* dst = w->data.data() + (size_t) f * (size_t) w->stride + (size_t) w->offset[(size_t) l];
                for (int i = 0; i < n; ++i) dst[i] = (float) Y[(size_t) i].real();
            }
        }
        return w;
    }
};

// ---- Built-in tables, generated from spectra (original designs) -------------------------------------
constexpr int kBuiltinCount = 12;
inline const char* const kBuiltinNames[kBuiltinCount] = { "Basic", "Saw Stack", "PWM", "Organ", "Vowels", "Glass", "Digital", "Strings", "Growl", "Noise Pad", "Pluck", "Reed" };

inline std::shared_ptr<Wavetable> makeBuiltin (int id, int nFrames = 48)
{
    std::vector<float> raw ((size_t) nFrames * kN);
    std::vector<std::complex<double>> X (kN);
    uint32_t rng = 12345u + (uint32_t) id * 7919u;
    const auto rnd = [&] { rng = rng * 1664525u + 1013904223u; return (double) (rng >> 8) / 16777216.0; };
    for (int f = 0; f < nFrames; ++f)
    {
        const double t = nFrames > 1 ? (double) f / (nFrames - 1) : 0.0;
        std::fill (X.begin(), X.end(), std::complex<double> (0, 0));
        const auto put = [&] (int h, double amp, double phase) // amp in sine amplitude
        {
            if (h < 1 || h > 300) return;
            // not std::polar: libc++ (macOS) returns NaN for a negative magnitude, and some tables use signed amplitudes
            const double r = amp * kN / 2.0, ph = phase - kPi / 2.0; const std::complex<double> v (r * std::cos (ph), r * std::sin (ph));
            X[(size_t) h] += v; X[(size_t) (kN - h)] += std::conj (v);
        };
        if (id == 0) // sine -> triangle -> saw -> square
        {
            for (int h = 1; h <= 255; ++h)
            {
                const double sine = h == 1 ? 1.0 : 0.0, tri = (h & 1) ? ((((h - 1) / 2) & 1) ? -1.0 : 1.0) / (double) (h * h) * 8.0 / (kPi * kPi) : 0.0;
                const double saw = 1.0 / h * 2.0 / kPi, sq = (h & 1) ? 1.0 / h * 4.0 / kPi : 0.0;
                const double u = t * 3.0; double a;
                if (u < 1) a = sine * (1 - u) + tri * u; else if (u < 2) a = tri * (2 - u) + saw * (u - 1); else a = saw * (3 - u) + sq * (u - 2);
                put (h, a, 0.0);
            }
        }
        else if (id == 1) { const int top = 1 + (int) (t * 200); for (int h = 1; h <= top; ++h) put (h, 1.0 / h * 0.64, 0.0); }
        else if (id == 2) { const double d = 0.5 - 0.47 * t; for (int h = 1; h <= 255; ++h) put (h, 2.0 / (kPi * h) * std::sin (kPi * h * d), -kPi * h * d + kPi / 2); }
        else if (id == 3) // drawbar sets: 1,2,3,4,6,8 + sub
        {
            const double bars[9] = { 1.0, 0.0, 0.8, 0.0, 0.0, 0.5, 0.0, 0.0, 0.3 };
            for (int h = 1; h <= 9; ++h) put (h, bars[h - 1] * (1.0 - t) + (h == 1 || h == 2 || h == 4 || h == 8 ? 0.8 : 0.1) * t, 0.0);
        }
        else if (id == 4) // formant bands sweeping a-e-i-o-u (F1,F2 in multiples of a 110 Hz-ish fundamental)
        {
            const double f1[5] = { 700, 450, 300, 450, 320 }, f2[5] = { 1200, 1800, 2300, 900, 800 };
            const double u = t * 4.0; const int i0 = std::min (3, (int) u); const double m = u - i0;
            const double a = f1[i0] * (1 - m) + f1[i0 + 1] * m, b = f2[i0] * (1 - m) + f2[i0 + 1] * m;
            for (int h = 1; h <= 120; ++h)
            {
                const double fr = h * 110.0;
                put (h, (1.0 / std::sqrt ((double) h)) * (std::exp (-std::pow ((fr - a) / 160.0, 2)) + 0.7 * std::exp (-std::pow ((fr - b) / 260.0, 2)) + 0.03), 0.0);
            }
        }
        else if (id == 5) // glass/bell: sparse prime-ish partials with swept brightness
        {
            const int parts[] = { 1, 2, 3, 5, 7, 8, 11, 13, 17, 19, 23, 29, 31 };
            for (size_t i = 0; i < sizeof (parts) / sizeof (int); ++i) put (parts[i], std::pow (0.78, (double) i * (1.4 - t)) , 0.4 * (double) i);
        }
        else if (id == 6) // phase-modulation edge: sine with growing self-PM
        {
            const double idx = t * 6.0;
            for (int i = 0; i < kN; ++i) { const double ph = 2 * kPi * i / kN; raw[(size_t) f * kN + (size_t) i] = (float) std::sin (ph + idx * std::sin (2.0 * ph + 1.0 * std::sin (ph))); }
            continue;
        }
        else if (id == 7) { for (int h = 1; h <= 200; ++h) put (h, (1.0 / h) * (0.55 + 0.45 * std::cos (kPi * h * (0.15 + t))), 0.0); }
        else if (id == 8) { for (int h = 1; h <= 150; ++h) { const double fc = 2.0 + 18.0 * t; put (h, (h & 1 ? 1.0 : 0.35) / std::sqrt ((double) h) * std::exp (-std::pow ((h - fc) / 6.0, 2)) * 2.0 + 0.9 / h, h * 0.9 * t); } }
        else if (id == 9) { for (int h = 1; h <= 200; ++h) put (h, std::pow ((double) h, -(0.6 + 1.2 * (1.0 - t))), 2 * kPi * rnd()); }
        else if (id == 10) { for (int h = 1; h <= 120; ++h) put (h, std::exp (-h * (0.05 + 0.5 * t)) * 1.1 / std::pow ((double) h, 0.3), 0.0); }
        else { for (int h = 1; h <= 255; h += 2) put (h, 1.0 / h * (0.2 + 0.8 * t) * (h < 40 ? 1.0 : 0.2), 0.0); put (2, 0.0, 0); }
        fft (X, true);
        for (int i = 0; i < kN; ++i) raw[(size_t) f * kN + (size_t) i] = (float) X[(size_t) i].real();
    }
    return Wavetable::make (raw, nFrames, kBuiltinNames[id]);
}

// Resample one cycle of arbitrary length to kN (cubic-free linear is fine at 2048 points).
inline void resampleCycle (const float* src, int len, float* dst)
{
    for (int i = 0; i < kN; ++i)
    {
        const double p = (double) i * len / kN; const int i0 = (int) p; const float fr = (float) (p - i0);
        dst[i] = src[i0 % len] * (1 - fr) + src[(i0 + 1) % len] * fr;
    }
}

// ---- Sample bank (one-shot / looped multi-sample, SFZ-style regions) --------------------------------
struct Region
{
    std::vector<float> l, r;   // r empty = mono
    double rate = 44100.0;
    int rootKey = 60, loKey = 0, hiKey = 127, loVel = 1, hiVel = 127;
    int loopMode = 0;          // 0 none (one-shot to end), 1 loop continuous
    long loopStart = 0, loopEnd = 0;
    float tuneCents = 0.0f, gain = 1.0f;
    long length() const { return (long) l.size(); }
};

struct SampleBank
{
    std::string name;
    std::vector<Region> regions;
    float attack = -1, release = -1; // from SFZ ampeg, if present (-1 = not specified)
    const Region* find (int key, int vel) const noexcept
    {
        const Region* best = nullptr; int bestDist = 1000;
        for (auto& rg : regions)
        {
            if (key >= rg.loKey && key <= rg.hiKey && vel >= rg.loVel && vel <= rg.hiVel) return &rg;
            const int d = std::abs (key - rg.rootKey);
            if (d < bestDist) { bestDist = d; best = &rg; }
        }
        return best;
    }
};
} // namespace es
