#pragma once
// EEzy Log Drum importers (original code). Every importer returns an honest fidelity report.
//  * Audio one-shots (.wav/.aif/.flac/.mp3/.ogg): sample layer + "Match Sound" analysis (pitch drop, decay, FM brightness,
//    knock, tail bend) - works for log drum presets from ANY synth: bounce one note and drop it in.
//  * Vital .vital (JSON): oscillator/envelope/filter/glide/pitch-envelope routing mapped (medium).
//  * Ableton .adg/.adv (gzip XML): Simpler/Sampler sample is loaded and matched; synth device parameters by name (low).
//  * .fxp/.fxb: plain-XML patch chunks (e.g. Surge) by name (low); opaque chunks (Serum 1, Sylenth1...) name only.
//  * Serum 2 .SerumPreset: zstd+CBOR body is not decoded; name/tags only. u-he .h2p and other key=value text: heuristic.
//  * .eezylog: our own preset export (exact).
// The structure follows EEzy Synth's importers (EEzySynth/Source/Import.h), adapted to the log drum parameter set.
#include "Params.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace limp
{
struct Result
{
    juce::String name, report, base; // base: preset values the import starts from
    int fidelity = 0;                // 0 none, 1 low, 2 medium, 3 high
    std::vector<std::pair<juce::String, float>> vals;
    std::unique_ptr<ld::Sample> sample;
    bool ok = false;
    void set (const juce::String& id, double v)
    {
        const auto* d = lp::find (id);
        if (d == nullptr) return;
        float x = (float) v;
        if (d->kind != lp::choice && d->kind != lp::flag) x = juce::jlimit (d->lo, d->hi, x);
        for (auto& p : vals) if (p.first == id) { p.second = x; return; }
        vals.emplace_back (id, x);
    }
};
inline const char* fidelityName (int f) { static const char* n[4] = { "NONE", "LOW", "MEDIUM", "HIGH" }; return n[juce::jlimit (0, 3, f)]; }

// ---- audio ------------------------------------------------------------------------------------------------------
// YIN-style fundamental estimate of x[a, a+w) in 35-500 Hz. Returns 0 if unpitched.
inline double yinRange (const std::vector<float>& x, double sr, size_t a, size_t w, double fLo, double fHi, double& conf)
{
    conf = 0;
    const int tMin = juce::jmax (2, (int) (sr / fHi)), tMax = (int) (sr / fLo);
    if (a + w + (size_t) tMax >= x.size() || tMax <= tMin + 2) return 0;
    std::vector<double> d ((size_t) tMax + 1, 0.0);
    for (int t = 1; t <= tMax; ++t) { double s = 0; for (size_t i = 0; i < w; ++i) { const double e = x[a + i] - x[a + i + (size_t) t]; s += e * e; } d[(size_t) t] = s; }
    double run = 0; std::vector<double> c ((size_t) tMax + 1, 1.0);
    for (int t = 1; t <= tMax; ++t) { run += d[(size_t) t]; c[(size_t) t] = run > 0 ? d[(size_t) t] * t / run : 1.0; }
    int best = -1;
    for (int t = tMin; t < tMax; ++t) if (c[(size_t) t] < 0.2 && c[(size_t) t] <= c[(size_t) t + 1]) { best = t; break; }
    if (best < 0) { double m = 1e9; for (int t = tMin; t <= tMax; ++t) if (c[(size_t) t] < m) { m = c[(size_t) t]; best = t; } if (m > 0.45) return 0; }
    const double y0 = c[(size_t) best - 1], y1 = c[(size_t) best], y2 = c[(size_t) best + 1], den = y0 - 2 * y1 + y2;
    const double tau = best + (std::abs (den) > 1e-12 ? 0.5 * (y0 - y2) / den : 0.0);
    conf = 1.0 - juce::jlimit (0.0, 1.0, y1);
    return sr / tau;
}
inline double yin (const std::vector<float>& x, double sr, size_t a, size_t w, double& conf) { return yinRange (x, sr, a, w, 35.0, 500.0, conf); }

// Reads a one-shot: mono, trimmed to the onset, max 3 s, normalised, faded out. nullptr if unreadable/silent.
inline std::unique_ptr<ld::Sample> readSample (const juce::File& f)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr || rd->lengthInSamples < 256 || rd->sampleRate < 8000) return nullptr;
    const int n = (int) std::min ((int64_t) rd->lengthInSamples, (int64_t) (rd->sampleRate * 3.0));
    juce::AudioBuffer<float> b ((int) juce::jmax (1u, rd->numChannels), n);
    rd->read (&b, 0, n, 0, true, true);
    auto s = std::make_unique<ld::Sample>();
    s->rate = rd->sampleRate; s->name = f.getFileNameWithoutExtension();
    s->d.resize ((size_t) n);
    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        float v = 0; for (int c = 0; c < b.getNumChannels(); ++c) v += b.getSample (c, i);
        v /= (float) b.getNumChannels(); if (! std::isfinite (v)) v = 0;
        s->d[(size_t) i] = v; peak = juce::jmax (peak, std::abs (v));
    }
    if (peak < 1.0e-4f) return nullptr;
    size_t start = 0; while (start + 1 < s->d.size() && std::abs (s->d[start]) < 0.02f * peak) ++start;
    start = start > 16 ? start - 16 : 0;
    s->d.erase (s->d.begin(), s->d.begin() + (long) start);
    const size_t fade = std::min<size_t> (s->d.size() / 4, (size_t) (s->rate * 0.01));
    for (size_t i = 0; i < fade; ++i) s->d[s->d.size() - 1 - i] *= (float) i / (float) fade;
    for (auto& v : s->d) v *= 0.9f / peak;
    return s;
}

// Downsampled (~12 kHz) copy for analysis.
inline std::vector<float> decimate (const std::vector<float>& x, double sr, double& outRate)
{
    const int fac = juce::jmax (1, (int) std::lround (sr / 12000.0));
    outRate = sr / fac;
    eezy::Biquad a, b; a.lowPass (outRate * 0.4, sr); b = a;
    std::vector<float> y; y.reserve (x.size() / (size_t) fac + 1);
    for (size_t i = 0; i < x.size(); ++i) { const float v = b.process (a.process (x[i])); if (i % (size_t) fac == 0) y.push_back (v); }
    return y;
}

inline double goertzel (const std::vector<float>& x, double sr, size_t a, size_t n, double hz)
{
    if (hz >= sr * 0.48 || a + n > x.size()) return 0;
    const double w = 6.283185307179586 * hz / sr, c = 2 * std::cos (w);
    double s1 = 0, s2 = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (6.283185307179586 * (double) i / (double) n);
        const double s0 = x[a + i] * win + c * s1 - s2; s2 = s1; s1 = s0;
    }
    return s1 * s1 + s2 * s2 - c * s1 * s2;
}

struct Match { double rootHz = 0, pDrop = 0, pTime = 30, aA = 0.5, aD = 380, bend = 0, bendTime = 400, fmAmt = 0.3, fmRatio = 2, fmDec = 90, knock = 0.3; bool pitched = false; };

// "Match Sound": estimates log drum synth settings from a one-shot.
inline Match analyse (const ld::Sample& s)
{
    Match m;
    double r = 0; const auto x = decimate (s.d, s.rate, r);
    const size_t hop = (size_t) (r * 0.005), win = (size_t) (r * 0.05);
    if (x.size() < win * 3) return m;
    // amplitude envelope (5 ms RMS frames)
    std::vector<double> env;
    for (size_t a = 0; a + hop <= x.size(); a += hop) { double e = 0; for (size_t i = 0; i < hop; ++i) e += (double) x[a + i] * x[a + i]; env.push_back (std::sqrt (e / (double) hop)); }
    size_t pk = 0; for (size_t i = 0; i < env.size(); ++i) if (env[i] > env[pk]) pk = i;
    size_t end = pk; while (end + 1 < env.size() && env[end] > env[pk] * 0.01) ++end;
    m.aA = juce::jlimit (0.1, 50.0, (double) pk * 5.0);
    m.aD = juce::jlimit (20.0, 3000.0, (double) (end - pk) * 5.0);
    // pitch track
    std::vector<std::pair<double, double>> f0; // time ms, hz
    for (size_t a = 0; a + win + (size_t) (r / 35.0) + 1 < x.size() && a / hop <= end; a += hop)
    {
        double c = 0; const double hz = yin (x, r, a, win, c);
        if (hz > 0 && c > 0.5) f0.emplace_back ((double) a / r * 1000.0, hz);
    }
    if (f0.size() < 4) return m;
    const auto median = [] (std::vector<double> v) { std::sort (v.begin(), v.end()); return v.empty() ? 0.0 : v[v.size() / 2]; };
    std::vector<double> mid, late;
    const double endMs = (double) end * 5.0;
    for (auto& [t, hz] : f0) { if (t >= 50 && t <= juce::jmin (220.0, endMs * 0.6)) mid.push_back (hz); if (t >= endMs * 0.65) late.push_back (hz); }
    if (mid.empty()) for (auto& q : f0) mid.push_back (q.second);
    const double settled = median (mid);
    if (settled <= 0) return m;
    m.pitched = true; m.rootHz = settled;
    // pitch drop: re-track the first 80 ms with short windows (~2 periods), then fit drop(t) = D * exp(-t / tau)
    {
        const size_t w2 = (size_t) juce::jmax (24.0, 2.2 * r / settled), h2 = (size_t) juce::jmax (1.0, r * 0.002);
        double sx = 0, sy = 0, sxx = 0, sxy = 0; int cnt = 0;
        for (size_t a = 0; a + w2 + (size_t) (r / (settled * 0.8)) + 2 < x.size() && (double) a / r < 0.08; a += h2)
        {
            double c = 0; const double hz = yinRange (x, r, a, w2, settled * 0.8, settled * 8.0, c);
            if (hz <= 0 || c < 0.5) continue;
            const double st = 12.0 * std::log2 (hz / settled);
            if (st < 0.25) break;
            const double t = ((double) a + 0.5 * (double) w2) / r * 1000.0;
            sx += t; sy += std::log (st); sxx += t * t; sxy += t * std::log (st); ++cnt;
        }
        if (cnt >= 3)
        {
            const double slope = (cnt * sxy - sx * sy) / juce::jmax (1.0e-9, cnt * sxx - sx * sx), icpt = (sy - slope * sx) / cnt;
            if (slope < 0) { m.pDrop = juce::jlimit (0.0, 36.0, std::exp (icpt)); m.pTime = juce::jlimit (2.0, 300.0, 4.6 / -slope); }
        }
    }
    if (late.size() >= 3) { const double b = 12.0 * std::log2 (median (late) / settled); if (std::abs (b) > 0.3) { m.bend = juce::jlimit (-12.0, 12.0, b * 1.4); m.bendTime = juce::jlimit (20.0, 2000.0, endMs * 0.8); } }
    // harmonic brightness early vs later -> phase-modulation depth and decay
    const auto bright = [&] (double ms0, int& evenOut)
    {
        const size_t a = (size_t) (ms0 * 0.001 * r), n = (size_t) (0.04 * r);
        const double e1 = goertzel (x, r, a, n, settled); double odd = 0, even = 0;
        for (int k = 2; k <= 8; ++k) (k % 2 ? odd : even) += goertzel (x, r, a, n, settled * k);
        evenOut = even > odd ? 1 : 0;
        return e1 > 0 ? std::sqrt ((odd + even) / e1) : 0.0;
    };
    int ev1 = 0, ev2 = 0;
    const double b1 = bright (10, ev1), b2 = bright (juce::jmin (90.0, juce::jmax (40.0, endMs * 0.4)), ev2);
    m.fmRatio = ev1 ? 1.0 : 2.0;
    const double beta = juce::jlimit (0.0, 4.5, b1 * 2.0);
    m.fmAmt = juce::jlimit (0.0, 1.0, std::sqrt (beta / 4.5));
    if (b1 > 0.05 && b2 < b1 * 0.9) m.fmDec = juce::jlimit (5.0, 800.0, 4.6 * (juce::jmin (90.0, juce::jmax (40.0, endMs * 0.4)) - 10.0) / std::log (b1 / juce::jmax (1.0e-3, b2)));
    else m.fmDec = 400;
    // knock: share of energy above ~2 kHz in the first 10 ms (full-rate signal)
    {
        const size_t n10 = juce::jmin (s.d.size(), (size_t) (s.rate * 0.01));
        eezy::Biquad h; h.highPass (2000.0, s.rate);
        double eh = 0, et = 0; for (size_t i = 0; i < n10; ++i) { const float v = h.process (s.d[i]); eh += v * v; et += s.d[i] * s.d[i]; }
        m.knock = et > 0 ? juce::jlimit (0.0, 1.0, std::sqrt (eh / et) * 2.5) : 0.0;
    }
    return m;
}

inline void applyMatch (Result& r, const Match& m)
{
    r.set ("shape", 0); r.set ("aA", m.aA); r.set ("aD", m.aD); r.set ("aS", 0); r.set ("knock", m.knock);
    if (! m.pitched) return;
    r.set ("pDrop", m.pDrop); r.set ("pTime", m.pTime); r.set ("bend", m.bend); r.set ("bendTime", m.bendTime);
    r.set ("fmAmt", m.fmAmt); r.set ("fmRatio", m.fmRatio); r.set ("fmDec", m.fmDec); r.set ("wood", 0.1);
}

inline void audioResult (Result& r, const juce::File& f)
{
    r.sample = readSample (f);
    if (r.sample == nullptr) { r.report << "Could not read audio from " << f.getFileName() << " (or it is silent).\n"; return; }
    const auto m = analyse (*r.sample);
    r.sample->rootHz = (float) m.rootHz;
    r.name = f.getFileNameWithoutExtension(); r.ok = true;
    applyMatch (r, m);
    r.set ("smpLvl", 0.5);
    r.fidelity = m.pitched ? 2 : 1;
    r.report << "Sample '" << r.name << "' loaded as the Sample layer (" << juce::String ((double) r.sample->d.size() / r.sample->rate, 2) << " s, stored in your project).\n";
    if (m.pitched)
        r.report << "Match Sound: root " << juce::String (m.rootHz, 1) << " Hz (" << lp::noteName (69 + 12 * std::log2 (m.rootHz / 440.0)) << "), pitch drop " << juce::String (m.pDrop, 1)
                 << " st over " << juce::String (m.pTime, 0) << " ms, decay " << juce::String (m.aD, 0) << " ms, body FM " << juce::String (m.fmAmt * 100, 0) << " %, knock "
                 << juce::String (m.knock * 100, 0) << " %" << (std::abs (m.bend) > 0.01 ? ", tail bend " + juce::String (m.bend, 1) + " st" : juce::String()) << ".\n"
                 << "The sample follows the keyboard (tuned from its detected root) and the synth layer is set to resemble it. Turn Sample down to hear the synth alone.\n";
    else r.report << "No stable pitch found (noise or a chord?): the sample plays at its original pitch on A2 and only the envelope/knock were matched.\n";
}

// ---- Vital -------------------------------------------------------------------------------------------------------
inline void vitalResult (Result& r, const juce::File& f)
{
    const auto root = juce::JSON::parse (f);
    auto* ro = root.getDynamicObject(); auto* st = ro ? ro->getProperty ("settings").getDynamicObject() : nullptr;
    if (! st) { r.report << "Not a valid .vital file (no 'settings' object).\n"; return; }
    r.name = ro->getProperty ("preset_name").toString(); if (r.name.isEmpty()) r.name = f.getFileNameWithoutExtension();
    const auto has = [st] (const char* k) { return st->hasProperty (k); };
    const auto num = [st] (const juce::String& k, double d) { return st->hasProperty (k) ? (double) st->getProperty (k) : d; };
    const auto envTime = [] (double raw) { return std::pow (juce::jmax (0.0, raw), 4.0) * 1000.0; }; // ms
    juce::StringArray ok, approx, lost;
    // amp envelope
    if (has ("env_1_decay"))
    {
        r.set ("aA", envTime (num ("env_1_attack", 0.1495))); r.set ("aD", envTime (num ("env_1_decay", 1.0))); r.set ("aS", num ("env_1_sustain", 1.0)); r.set ("aR", envTime (num ("env_1_release", 0.5476)));
        approx.add ("amp envelope (Vital curve shapes not modelled)");
    }
    // glide
    const double porta = num ("portamento_time", -10.0);
    if (porta > -9.0) { r.set ("glide", std::exp2 (porta) * 1000.0); r.set ("glideMode", num ("portamento_force", 0) > 0.5 ? 2 : 1); ok.add ("glide time and mode"); }
    else r.set ("glideMode", 0);
    r.set ("voiceMode", num ("polyphony", 8) <= 1.5 ? (num ("legato", 0) > 0.5 ? 1 : 0) : 2);
    // oscillators: a second oscillator with osc 1 FM'd by it, or a plain body
    const bool o1 = num ("osc_1_on", 1) > 0.5, o2 = num ("osc_2_on", 0) > 0.5;
    if (o1 && num ("osc_1_distortion_type", 0) > 0.5 && num ("osc_1_distortion_amount", 0) > 0.01)
    {
        r.set ("fmAmt", juce::jlimit (0.0, 1.0, num ("osc_1_distortion_amount", 0.5) * 0.9));
        if (o2) r.set ("fmRatio", juce::jlimit (0.5, 8.0, std::exp2 ((num ("osc_2_transpose", 0) - num ("osc_1_transpose", 0)) / 12.0)));
        approx.add ("osc 1 phase distortion/FM -> Body FM (Vital wave shapes not reconstructed)");
    }
    else { r.set ("fmAmt", o2 ? 0.2 : 0.1); approx.add ("oscillator waveforms -> sine/triangle body (Vital wavetables are not used here)"); }
    if (o2 && num ("osc_2_transpose", 0) <= -11.5) { r.set ("sub", juce::jlimit (0.0, 1.0, std::sqrt (num ("osc_2_level", 0.7)))); ok.add ("osc 2 an octave down -> Sub"); }
    if (num ("osc_3_on", 0) > 0.5) lost.add ("oscillator 3");
    if (num ("sample_on", 0) > 0.5) lost.add ("Vital sample/noise layer (try Knock instead)");
    // pitch envelope: any env -> osc_1_transpose / pitch routing
    bool pitchEnv = false;
    if (auto* mods = st->getProperty ("modulations").getArray())
        for (int i = 0; i < mods->size(); ++i)
        {
            auto* mo = (*mods)[i].getDynamicObject(); if (! mo) continue;
            const auto src = mo->getProperty ("source").toString(), dst = mo->getProperty ("destination").toString();
            if (src.isEmpty() || dst.isEmpty()) continue;
            if (! src.startsWith ("env_") || src == "env_1") { lost.add ("modulation " + src + " -> " + dst); continue; }
            const double amt = num ("modulation_" + juce::String (i + 1) + "_amount", 0);
            const auto E = src + "_";
            if (dst.endsWith ("_transpose") || dst.endsWith ("_tune") || dst == "pitch")
            {
                r.set ("pDrop", std::abs (amt) * (dst.endsWith ("_tune") ? 2.0 : 96.0));
                r.set ("pTime", envTime (num (E + "decay", 0.5)));
                pitchEnv = true;
            }
            else if (dst == "filter_1_cutoff") { r.set ("fEnv", std::abs (amt) * 2.0); r.set ("fDec", envTime (num (E + "decay", 0.5))); }
            else if (dst.contains ("distortion_amount")) r.set ("fmDec", envTime (num (E + "decay", 0.5)));
            else lost.add ("modulation " + src + " -> " + dst);
        }
    if (pitchEnv) approx.add ("pitch envelope depth/time (Vital modulation amounts are relative to the destination range)");
    else { r.set ("pDrop", 0); lost.add ("no pitch envelope found: Pitch Drop set to 0 (add some for the classic knock)"); }
    if (num ("filter_1_on", 0) > 0.5)
    {
        r.set ("cutoff", 440.0 * std::exp2 ((num ("filter_1_cutoff", 60) - 69.0) / 12.0)); r.set ("res", num ("filter_1_resonance", 0.5) * 0.8);
        if (num ("filter_1_model", 0) >= 5) { r.set ("talk", 0.5); approx.add ("formant/comb filter model -> Talk"); }
        approx.add ("filter 1 cutoff/resonance");
    }
    else r.set ("cutoff", 20000);
    if (num ("distortion_on", 0) > 0.5) { r.set ("drive", juce::jlimit (0.0, 1.0, num ("distortion_drive", 0) / 30.0 + 0.2)); approx.add ("distortion -> Drive"); }
    else r.set ("drive", 0);
    if (num ("delay_on", 0) > 0.5) { r.set ("dlyMix", num ("delay_dry_wet", 0.3)); r.set ("dlyFb", num ("delay_feedback", 0.4)); ok.add ("delay mix/feedback"); }
    if (num ("reverb_on", 0) > 0.5 || num ("chorus_on", 0) > 0.5 || num ("phaser_on", 0) > 0.5) lost.add ("reverb/chorus/phaser effects");
    r.set ("bendRange", juce::jlimit (1.0, 24.0, num ("pitch_bend_range", 2)));
    r.ok = true; r.fidelity = pitchEnv ? 2 : 1;
    r.report << "Vital preset '" << r.name << "' imported.\n";
    for (auto& s : ok) r.report << "= " << s << "\n";
    for (auto& s : approx) r.report << "~ " << s << "\n";
    for (auto& s : lost) r.report << "x lost: " << s << "\n";
    r.report << "Expect the same feel (drop, glide, decay), not an identical sound. For a closer match, bounce one note from Vital and drop the .wav here.\n";
}

// ---- generic name/value heuristics (Ableton XML, Surge XML, u-he text) ---------------------------------------------
// keys: lower-case parameter names; values in the source's own units. Only plausible values are used.
inline int mapByName (Result& r, const std::vector<std::pair<juce::String, double>>& kv, juce::StringArray& notes, bool msUnits)
{
    int used = 0;
    const auto pick = [&] (std::initializer_list<const char*> must, std::initializer_list<const char*> avoid, double& out)
    {
        for (auto& [k, v] : kv)
        {
            bool m = true; for (auto* w : must) if (! k.contains (w)) { m = false; break; }
            for (auto* w : avoid) if (k.contains (w)) m = false;
            if (m && std::isfinite (v)) { out = v; return true; }
        }
        return false;
    };
    double v = 0;
    const auto ms = [msUnits] (double x) { return msUnits ? x : (x <= 20.0 ? x * 1000.0 : x); };
    if (pick ({ "glide" }, { "mode", "on", "legato" }, v) || pick ({ "portamento" }, { "mode" }, v)) { if (v > 0) { r.set ("glide", ms (v)); r.set ("glideMode", 1); notes.add ("glide time"); ++used; } }
    if (pick ({ "attack" }, { "filter", "mod", "env2", "fe" }, v)) { r.set ("aA", ms (v)); notes.add ("amp attack"); ++used; }
    if (pick ({ "decay" }, { "filter", "mod", "env2", "fe", "delay", "reverb" }, v)) { r.set ("aD", ms (v)); notes.add ("amp decay"); ++used; }
    if (pick ({ "sustain" }, { "filter", "mod", "env2", "fe" }, v)) { r.set ("aS", v > 1.0 ? v / 100.0 : v); notes.add ("amp sustain"); ++used; }
    if (pick ({ "release" }, { "filter", "mod", "env2", "fe", "delay", "reverb" }, v)) { r.set ("aR", ms (v)); notes.add ("amp release"); ++used; }
    if (pick ({ "cutoff" }, {}, v) || pick ({ "filterfreq" }, {}, v)) { if (v > 30) { r.set ("cutoff", v); notes.add ("filter cutoff (Hz)"); ++used; } }
    if (pick ({ "reson" }, {}, v) || pick ({ "filterq" }, {}, v)) { r.set ("res", v > 1.0 ? v / 100.0 : v); notes.add ("filter resonance"); ++used; }
    if (pick ({ "drive" }, {}, v)) { r.set ("drive", v > 1.0 ? v / 100.0 : v); notes.add ("drive"); ++used; }
    return used;
}

inline void templateFromName (Result& r, const juce::String& name)
{
    const auto n = name.toLowerCase();
    const char* pick = "Log Classic";
    if (n.contains ("deep") || n.contains ("sub") || n.contains ("low") || n.contains ("dark")) pick = "Deep Sub Log";
    else if (n.contains ("talk") || n.contains ("wah") || n.contains ("vowel") || n.contains ("voice")) pick = "Talk To Me";
    else if (n.contains ("pluck") || n.contains ("short") || n.contains ("marimba") || n.contains ("kalimba") || n.contains ("bell") || n.contains ("wood")) pick = "Marimba Log";
    else if (n.contains ("hard") || n.contains ("dist") || n.contains ("gqom") || n.contains ("grit") || n.contains ("dirty")) pick = "Gqom Grit";
    else if (n.contains ("walk") || n.contains ("slide") || n.contains ("glide") || n.contains ("rubber")) pick = "Rubber Walk";
    for (auto& p : lp::presets()) if (juce::String (p.name) == pick) r.base = p.values;
    r.report << "Starting point: factory sound '" << pick << "' chosen from the preset name.\n";
}

inline void abletonResult (Result& r, const juce::File& f)
{
    juce::FileInputStream in (f); if (! in.openedOk()) { r.report << "Could not open " << f.getFileName() << ".\n"; return; }
    juce::GZIPDecompressorInputStream gz (&in, false, juce::GZIPDecompressorInputStream::gzipFormat);
    const auto xmlText = gz.readEntireStreamAsString();
    auto xml = juce::parseXML (xmlText);
    if (xml == nullptr) { r.report << "Not a readable Ableton preset (expected gzip-compressed XML).\n"; return; }
    r.name = f.getFileNameWithoutExtension();
    // device type
    juce::String device; juce::String samplePath;
    std::vector<std::pair<juce::String, double>> kv;
    std::function<void (const juce::XmlElement&, int)> walk = [&] (const juce::XmlElement& e, int depth)
    {
        const auto tag = e.getTagName();
        if (device.isEmpty() && (tag == "Operator" || tag == "InstrumentVector" || tag == "OriginalSimpler" || tag == "MultiSampler" || tag == "UltraAnalog" || tag == "Drift" || tag == "InstrumentGroupDevice" || tag == "DrumGroupDevice"))
            device = tag;
        if (tag == "FileRef" && samplePath.isEmpty())
            for (auto* c : e.getChildIterator())
                if (c->getTagName() == "Path" && c->getStringAttribute ("Value").isNotEmpty()) samplePath = c->getStringAttribute ("Value");
        if (auto* man = e.getChildByName ("Manual"))
            if (man->hasAttribute ("Value")) { const auto s = man->getStringAttribute ("Value"); if (s.containsOnly ("-+.0123456789eE")) kv.emplace_back (tag.toLowerCase(), s.getDoubleValue()); }
        if (depth < 40) for (auto* c : e.getChildIterator()) walk (*c, depth + 1);
    };
    walk (*xml, 0);
    r.report << "Ableton preset '" << r.name << "' (" << (device.isEmpty() ? juce::String ("unknown device") : device) << ").\n";
    templateFromName (r, r.name);
    const juce::File smp (samplePath);
    if (samplePath.isNotEmpty() && smp.existsAsFile())
    {
        Result a; audioResult (a, smp);
        if (a.ok) { r.sample = std::move (a.sample); r.vals = a.vals; r.report << a.report; r.ok = true; r.fidelity = 2; return; }
    }
    else if (samplePath.isNotEmpty()) r.report << "x the preset's sample '" << samplePath << "' is not on this computer: drop the .wav itself to use it.\n";
    juce::StringArray notes;
    const int used = mapByName (r, kv, notes, true);
    r.ok = true; r.fidelity = used > 0 ? 1 : 0;
    r.report << "~ " << used << " parameters matched by name (" << notes.joinIntoString (", ") << "). Ableton stores " << (int) kv.size() << " values; units and routings are guessed.\n"
             << "Fidelity is LOW: for the real sound, freeze/bounce one note in Live and drop the .wav here (Match Sound).\n";
}

inline void fxpResult (Result& r, const juce::File& f)
{
    juce::MemoryBlock mb; f.loadFileAsData (mb);
    const auto* d = static_cast<const char*> (mb.getData());
    if (mb.getSize() < 60 || juce::String (d, 4) != "CcnK") { r.report << "Not a VST preset (.fxp/.fxb header missing).\n"; return; }
    const juce::String magic (d + 8, 4), plugId (d + 16, 4);
    r.name = magic == "FPCh" || magic == "FxCk" ? juce::String (juce::CharPointer_UTF8 (d + 28), 28).trim() : juce::String();
    if (r.name.isEmpty()) r.name = f.getFileNameWithoutExtension();
    juce::String synth = plugId == "XfsX" ? "Serum (1)" : plugId == "syl1" ? "Sylenth1" : plugId == "cjs3" ? "Surge" : "plug-in ID '" + plugId + "'";
    r.report << "VST preset '" << r.name << "' for " << synth << ".\n";
    templateFromName (r, r.name);
    // plain XML patch chunk (Surge and others)
    static const char tagOpen[] = "<patch";
    const auto* hit = std::search (d, d + mb.getSize(), tagOpen, tagOpen + 6);
    if (hit != d + mb.getSize())
    {
        const auto* zero = std::find (hit, d + mb.getSize(), '\0');
        const juce::String raw (juce::CharPointer_UTF8 (hit), (size_t) (zero - hit));
        const int x1 = raw.indexOf ("</patch>");
        if (auto xml = juce::parseXML (raw.substring (0, x1 > 0 ? x1 + 8 : raw.length())))
        {
            std::vector<std::pair<juce::String, double>> kv;
            if (auto* ps = xml->getChildByName ("parameters"))
                for (auto* c : ps->getChildIterator()) if (c->hasAttribute ("value")) kv.emplace_back (c->getTagName().toLowerCase(), c->getDoubleAttribute ("value"));
            juce::StringArray notes; const int used = mapByName (r, kv, notes, false);
            r.ok = true; r.fidelity = used > 0 ? 1 : 0;
            r.report << "~ XML patch found: " << used << " of " << (int) kv.size() << " parameters matched by name (" << notes.joinIntoString (", ") << "); units are guessed.\n"
                     << "Fidelity is LOW. Bounce one note and drop the .wav here for Match Sound.\n";
            return;
        }
    }
    r.ok = true; r.fidelity = 0;
    r.report << "x the sound data is a private binary chunk (" << synth << " does not publish its format): only the name was used.\n"
             << "Best route: render one note of this preset in your DAW and drop the .wav here (Match Sound recreates drop, decay, brightness and knock).\n";
}

inline void serumResult (Result& r, const juce::File& f)
{
    juce::MemoryBlock mb; f.loadFileAsData (mb);
    const auto* d = static_cast<const char*> (mb.getData());
    r.name = f.getFileNameWithoutExtension();
    if (mb.getSize() > 17 && juce::String (d, 8) == "XferJson")
    {
        uint64_t len = 0; for (int i = 0; i < 8; ++i) len |= (uint64_t) (uint8_t) d[9 + i] << (8 * i);
        if (len > 0 && 17 + len <= mb.getSize())
        {
            const auto meta = juce::JSON::parse (juce::String (juce::CharPointer_UTF8 (d + 17), (size_t) len));
            if (auto* o = meta.getDynamicObject())
                for (auto& kvp : o->getProperties())
                    if (kvp.name.toString().toLowerCase().contains ("name") && kvp.value.toString().isNotEmpty()) { r.name = kvp.value.toString(); break; }
        }
    }
    r.report << "Serum 2 preset '" << r.name << "'.\n";
    templateFromName (r, r.name);
    r.ok = true; r.fidelity = 0;
    r.report << "x the sound data is zstd-compressed CBOR, which EEzy Log Drum does not decode: only the name was used.\n"
             << "Best route: render one note in your DAW and drop the .wav here (Match Sound).\n";
}

inline void textResult (Result& r, const juce::File& f)
{
    juce::StringArray lines; lines.addLines (f.loadFileAsString());
    std::vector<std::pair<juce::String, double>> kv;
    for (auto& l : lines)
    {
        const int eq = l.indexOfChar ('='); if (eq <= 0) continue;
        const auto v = l.substring (eq + 1).trim();
        if (v.isNotEmpty() && v.containsOnly ("-+.0123456789eE")) kv.emplace_back (l.substring (0, eq).trim().toLowerCase(), v.getDoubleValue());
    }
    r.name = f.getFileNameWithoutExtension();
    r.report << "Text preset '" << r.name << "' (" << (int) kv.size() << " values).\n";
    templateFromName (r, r.name);
    juce::StringArray notes; const int used = mapByName (r, kv, notes, false);
    r.ok = true; r.fidelity = used > 0 ? 1 : 0;
    r.report << "~ " << used << " parameters matched by name (" << notes.joinIntoString (", ") << "). Parameter meanings and units are guessed (u-he .h2p layouts are not documented).\n"
             << "Fidelity is LOW. Bounce one note and drop the .wav here for Match Sound.\n";
}

inline void eezyResult (Result& r, const juce::File& f)
{
    auto xml = juce::parseXML (f);
    if (xml == nullptr || ! xml->hasTagName ("EEzyLogDrum")) { r.report << "Not an EEzy Log Drum preset.\n"; return; }
    r.name = xml->getStringAttribute ("name", f.getFileNameWithoutExtension());
    r.base = xml->getStringAttribute ("values");
    r.ok = true; r.fidelity = 3;
    r.report << "EEzy Log Drum preset '" << r.name << "' loaded exactly.\n";
}

inline juce::String filePatterns() { return "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.vital;*.adg;*.adv;*.fxp;*.fxb;*.SerumPreset;*.h2p;*.eezylog"; }
inline bool canImport (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;vital;adg;adv;fxp;fxb;SerumPreset;h2p;eezylog"); }

inline Result importFile (const juce::File& f)
{
    Result r;
    if (! f.existsAsFile()) { r.report = "File not found."; return r; }
    if (f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) audioResult (r, f);
    else if (f.hasFileExtension ("vital")) vitalResult (r, f);
    else if (f.hasFileExtension ("adg;adv")) abletonResult (r, f);
    else if (f.hasFileExtension ("fxp;fxb")) fxpResult (r, f);
    else if (f.hasFileExtension ("SerumPreset")) serumResult (r, f);
    else if (f.hasFileExtension ("eezylog")) eezyResult (r, f);
    else textResult (r, f);
    r.report << "Fidelity: " << fidelityName (r.fidelity) << ".";
    return r;
}
} // namespace limp
