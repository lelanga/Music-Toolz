// EEzy Synth importers (original code): wavetable/sample WAV, SFZ, Vital, heuristic u-he h2p, Serum container sniffing,
// and "Match Sound" (audio -> patch). Every importer returns an honest fidelity report.
#pragma once
#include "Params.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace imp
{
struct Result
{
    juce::String name, report; int fidelity = 0; // 0 none, 1 low, 2 medium, 3 high
    std::vector<std::pair<juce::String, float>> params;
    std::shared_ptr<es::Wavetable> wtA, wtB; std::shared_ptr<es::SampleBank> bank;
    std::array<juce::String, es::kMacros> macroNames;
    bool ok = false;
    void set (const juce::String& id, float v) { for (auto& p : params) if (p.first == id) { p.second = v; return; } params.emplace_back (id, v); }
};

inline juce::String noteName (int n) { static const char* nm[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return juce::String (nm[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1); }
inline float clampf (double v, double lo, double hi) { return (float) juce::jlimit (lo, hi, v); }

// ---- audio file reading ----------------------------------------------------------------------------------
struct Audio { std::vector<float> l, r; double rate = 44100; int clmFrame = 0; };

inline int findClmFrameSize (const juce::File& f)
{
    juce::FileInputStream in (f);
    if (! in.openedOk()) return 0;
    char hdr[12]; if (in.read (hdr, 12) != 12 || std::memcmp (hdr, "RIFF", 4) != 0) return 0;
    while (! in.isExhausted())
    {
        char id[4]; if (in.read (id, 4) != 4) break;
        const auto sz = (juce::uint32) in.readInt();
        if (std::memcmp (id, "clm ", 4) == 0)
        {
            juce::MemoryBlock mb; in.readIntoMemoryBlock (mb, (int) juce::jmin ((juce::uint32) 256, sz));
            const auto txt = juce::String::fromUTF8 ((const char*) mb.getData(), (int) mb.getSize());
            const int i = txt.indexOf ("<!>");
            if (i >= 0) return txt.substring (i + 3).getIntValue();
            return 0;
        }
        in.setPosition (in.getPosition() + sz + (sz & 1));
    }
    return 0;
}

inline bool readAudio (const juce::File& f, Audio& a, int maxSamples = 12000000)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (! rd || rd->lengthInSamples < 16 || rd->lengthInSamples > maxSamples) return false;
    juce::AudioBuffer<float> b ((int) juce::jmin (2u, rd->numChannels), (int) rd->lengthInSamples);
    rd->read (&b, 0, (int) rd->lengthInSamples, 0, true, true);
    a.rate = rd->sampleRate;
    a.l.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    if (b.getNumChannels() > 1) a.r.assign (b.getReadPointer (1), b.getReadPointer (1) + b.getNumSamples());
    a.clmFrame = findClmFrameSize (f);
    return true;
}

inline std::vector<float> monoOf (const Audio& a)
{
    if (a.r.empty()) return a.l;
    std::vector<float> m (a.l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (a.l[i] + a.r[i]);
    return m;
}

// Build a wavetable from a frame-concatenated mono signal; frames resampled to 2048 and decimated to <=128.
inline std::shared_ptr<es::Wavetable> tableFromFrames (const std::vector<float>& mono, int frameSize, const juce::String& name)
{
    frameSize = juce::jmax (16, frameSize);
    const int n = juce::jmax (1, (int) mono.size() / frameSize);
    const int keep = juce::jmin (n, es::kMaxFrames);
    std::vector<float> raw ((size_t) keep * es::kN);
    for (int k = 0; k < keep; ++k)
    {
        const int src = keep == n ? k : (int) std::round ((double) k * (n - 1) / (keep - 1));
        if (frameSize == es::kN) std::memcpy (&raw[(size_t) k * es::kN], &mono[(size_t) src * es::kN], sizeof (float) * es::kN);
        else es::resampleCycle (&mono[(size_t) src * (size_t) frameSize], frameSize, &raw[(size_t) k * es::kN]);
    }
    return es::Wavetable::make (raw, keep, name.toStdString());
}

inline bool looksLikeWavetable (const Audio& a, const juce::File& f)
{
    if (a.clmFrame > 0) return true;
    const auto n = (int) a.l.size(); const auto nm = f.getFileNameWithoutExtension().toLowerCase();
    if (nm.contains ("wavetable") || nm.startsWith ("wt") || nm.contains ("_wt") || nm.contains ("single cycle") || nm.contains ("singlecycle")) return n >= 64;
    return (n % 2048 == 0 && n <= 2048 * 256 && n / 2048 >= 1 && n <= 2048 * 256 && n < 2048 * 257 && n / 2048 >= 2) || n == 2048 || n == 1024 || n == 512 || n == 256;
}

inline void wavetableResult (Result& r, const Audio& a, const juce::File& f)
{
    int fs = a.clmFrame; const int n = (int) a.l.size();
    if (fs <= 0) { fs = n; for (int c : { 2048, 1024, 512, 256 }) if (n % c == 0 && n / c >= 1) { fs = c; break; } }
    if (n % fs != 0) r.report << "Note: length is not a whole number of " << fs << "-sample frames; last partial frame dropped.\n";
    r.wtA = tableFromFrames (monoOf (a), fs, f.getFileNameWithoutExtension());
    r.name = f.getFileNameWithoutExtension(); r.ok = true; r.fidelity = 3;
    r.set ("aWt", (float) es::kBuiltinCount); r.set ("aSrc", 0.0f);
    r.report << "Wavetable loaded into Osc A: " << r.wtA->frames << " frames of " << fs << " samples"
             << (a.clmFrame > 0 ? " (frame size read from the file's 'clm ' chunk)" : " (frame size auto-detected)") << ".\n"
             << "Band-limited mip tables built; sounds the same as the source table. Fidelity: exact.\n";
}

// ---- pitch detection + sample import ------------------------------------------------------------------------
inline double detectPitch (const std::vector<float>& x, double sr, double& conf)
{
    conf = 0.0;
    const int len = (int) x.size(); if (len < 4096) return 0;
    int start = juce::jmin (len - 4096, (int) (len * 0.25));
    const int minLag = (int) (sr / 2000.0), maxLag = juce::jmin (2048, (int) (sr / 40.0)), W = 2048;
    double best = 0; int bestLag = 0; std::vector<double> ac ((size_t) maxLag + 2, 0.0);
    double e0 = 1.0e-12; for (int i = 0; i < W; ++i) e0 += (double) x[(size_t) (start + i)] * x[(size_t) (start + i)];
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double s = 0, e1 = 1.0e-12;
        for (int i = 0; i < W; ++i) { s += (double) x[(size_t) (start + i)] * x[(size_t) (start + i + lag)]; e1 += (double) x[(size_t) (start + i + lag)] * x[(size_t) (start + i + lag)]; }
        ac[(size_t) lag] = s / std::sqrt (e0 * e1);
    }
    for (int lag = minLag + 1; lag < maxLag; ++lag)
        if (ac[(size_t) lag] > ac[(size_t) lag - 1] && ac[(size_t) lag] >= ac[(size_t) lag + 1] && ac[(size_t) lag] > best * 0.97 + (bestLag ? 0.0 : 0.3)) { if (ac[(size_t) lag] > best) { best = ac[(size_t) lag]; bestLag = lag; } }
    if (! bestLag) return 0;
    // prefer the shortest lag whose peak is within 10% of the best (avoid octave-down errors)
    for (int lag = minLag + 1; lag < bestLag; ++lag)
        if (ac[(size_t) lag] > ac[(size_t) lag - 1] && ac[(size_t) lag] >= ac[(size_t) lag + 1] && ac[(size_t) lag] > 0.9 * best) { bestLag = lag; best = ac[(size_t) lag]; break; }
    const double a = ac[(size_t) bestLag - 1], b = ac[(size_t) bestLag], c = ac[(size_t) bestLag + 1], d = a - 2 * b + c;
    const double frac = std::fabs (d) > 1.0e-9 ? 0.5 * (a - c) / d : 0.0;
    conf = best;
    return sr / ((double) bestLag + frac);
}

inline void addRegion (es::SampleBank& bank, const Audio& a, int root)
{
    es::Region rg; rg.l = a.l; rg.r = a.r; rg.rate = a.rate; rg.rootKey = root; rg.loKey = 0; rg.hiKey = 127;
    float pk = 1.0e-6f; for (auto s : rg.l) pk = juce::jmax (pk, std::fabs (s));
    rg.gain = juce::jmin (4.0f, 0.9f / pk);
    bank.regions.push_back (std::move (rg));
}

inline void sampleResult (Result& r, const Audio& a, const juce::File& f)
{
    double conf = 0; const double hz = detectPitch (monoOf (a), a.rate, conf);
    int root = 60; juce::String pitchTxt = "no clear pitch (percussive/noisy): root = C4";
    if (hz > 20.0 && conf > 0.6) { root = juce::jlimit (0, 127, (int) std::lround (69.0 + 12.0 * std::log2 (hz / 440.0))); pitchTxt = "detected " + juce::String (hz, 1) + " Hz = " + noteName (root) + " (confidence " + juce::String (conf, 2) + ")"; }
    r.bank = std::make_shared<es::SampleBank>(); r.bank->name = f.getFileNameWithoutExtension().toStdString();
    addRegion (*r.bank, a, root);
    r.name = f.getFileNameWithoutExtension(); r.ok = true; r.fidelity = 3;
    r.set ("aSrc", 1.0f); r.set ("aLvl", 0.9f); r.set ("cutoff", 20000.0f); r.set ("fType", 0.0f); r.set ("res", 0.0f); r.set ("aS", 1.0f); r.set ("aR", 0.15f);
    r.report << "Sample loaded into Osc A (" << pitchTxt << "), " << juce::String ((double) a.l.size() / a.rate, 2) << " s, " << (a.r.empty() ? "mono" : "stereo")
             << ". Keys are pitched by resampling around the root key. Fidelity: exact (it is the recording).\n";
}

// ---- SFZ (subset) ---------------------------------------------------------------------------------------------
inline int sfzNote (const juce::String& s)
{
    if (s.containsOnly ("0123456789-")) return juce::jlimit (0, 127, s.getIntValue());
    static const int base[7] = { 9, 11, 0, 2, 4, 5, 7 };
    auto t = s.toLowerCase(); if (t.isEmpty() || t[0] < 'a' || t[0] > 'g') return 60;
    int n = base[t[0] - 'a'], i = 1; if (i < t.length() && (t[i] == '#' || t[i] == 'b')) { n += t[i] == '#' ? 1 : -1; ++i; }
    return juce::jlimit (0, 127, (t.substring (i).getIntValue() + 1) * 12 + n);
}

inline void sfzResult (Result& r, const juce::File& f)
{
    auto text = f.loadFileAsString();
    juce::StringArray lines; lines.addLines (text);
    std::map<juce::String, juce::String> ctl, glob, mst, grp, reg; juce::String scope = "";
    struct R { std::map<juce::String, juce::String> o; }; std::vector<R> regions;
    const auto commit = [&] { if (scope == "region") { R x; for (auto* m : { &glob, &mst, &grp, &reg }) for (auto& kv : *m) x.o[kv.first] = kv.second; regions.push_back (x); } };
    juce::String defaultPath; int sampleCount = 0, missing = 0;
    for (auto line : lines)
    {
        const int cm = line.indexOf ("//"); if (cm >= 0) line = line.substring (0, cm);
        auto rest = line.trim();
        while (rest.isNotEmpty())
        {
            if (rest.startsWithChar ('<'))
            {
                const int e = rest.indexOfChar ('>'); if (e < 0) break;
                const auto h = rest.substring (1, e).toLowerCase(); rest = rest.substring (e + 1).trim();
                commit();
                if (h == "region") { reg.clear(); scope = "region"; } else if (h == "group") { grp.clear(); reg.clear(); scope = "group"; }
                else if (h == "master") { mst.clear(); grp.clear(); reg.clear(); scope = "master"; } else if (h == "global") { glob.clear(); mst.clear(); grp.clear(); reg.clear(); scope = "global"; }
                else if (h == "control") scope = "control"; else scope = "other";
                continue;
            }
            const int eq = rest.indexOfChar ('=');
            if (eq < 0) break;
            const auto key = rest.substring (0, eq).trim().toLowerCase(); auto after = rest.substring (eq + 1);
            // value runs until the next " opcode=" or "<"
            int end = after.length();
            for (int i = 0; i < after.length(); ++i)
                if (after[i] == '<') { end = i; break; }
                else if (after[i] == ' ' && key != "sample" )
                {
                    const int sp = after.indexOfChar (i + 1, ' '); const int eq2 = after.indexOfChar (i + 1, '=');
                    if (eq2 > 0 && (sp < 0 || eq2 < sp)) { end = i; break; }
                    (void) sp;
                }
                else if (after[i] == ' ' && key == "sample") { const int eq2 = after.indexOfChar (i + 1, '='); const int sp = after.indexOfChar (i + 1, ' '); if (eq2 > 0 && (sp < 0 || eq2 < sp)) { end = i; break; } }
            const auto val = after.substring (0, end).trim(); rest = after.substring (end).trim();
            if (scope == "control") { if (key == "default_path") defaultPath = val; }
            else if (scope == "global") glob[key] = val; else if (scope == "master") mst[key] = val; else if (scope == "group") grp[key] = val; else if (scope == "region") reg[key] = val;
        }
    }
    commit();
    r.bank = std::make_shared<es::SampleBank>(); r.bank->name = f.getFileNameWithoutExtension().toStdString();
    size_t total = 0; float atk = -1, rel = -1;
    for (auto& rg : regions)
    {
        const auto get = [&] (const char* k, const juce::String& d = {}) { auto it = rg.o.find (k); return it == rg.o.end() ? d : it->second; };
        auto sm = get ("sample"); if (sm.isEmpty()) continue;
        sm = sm.replaceCharacter ('\\', '/');
        juce::File sf = f.getParentDirectory().getChildFile (defaultPath.replaceCharacter ('\\', '/')).getChildFile (sm);
        if (! sf.existsAsFile()) sf = f.getParentDirectory().getChildFile (sm);
        Audio a; if (! sf.existsAsFile() || total > 12000000u || ! readAudio (sf, a, 6000000)) { ++missing; continue; }
        total += a.l.size(); ++sampleCount;
        es::Region e; e.l = std::move (a.l); e.r = std::move (a.r); e.rate = a.rate;
        const int key = get ("key").isNotEmpty() ? sfzNote (get ("key")) : -1;
        e.loKey = key >= 0 ? key : sfzNote (get ("lokey", "0")); e.hiKey = key >= 0 ? key : sfzNote (get ("hikey", "127"));
        e.rootKey = get ("pitch_keycenter").isNotEmpty() ? sfzNote (get ("pitch_keycenter")) : (key >= 0 ? key : 60);
        e.loVel = get ("lovel", "1").getIntValue(); e.hiVel = get ("hivel", "127").getIntValue();
        e.tuneCents = get ("tune", "0").getFloatValue() + 100.0f * get ("transpose", "0").getFloatValue();
        e.gain = std::pow (10.0f, get ("volume", "0").getFloatValue() / 20.0f);
        const auto lm = get ("loop_mode").toLowerCase();
        if (lm == "loop_continuous" || lm == "loop_sustain") { e.loopMode = 1; e.loopStart = get ("loop_start", "0").getLargeIntValue(); e.loopEnd = get ("loop_end", juce::String ((juce::int64) e.l.size() - 1)).getLargeIntValue(); e.loopEnd = juce::jlimit<long> (0, (long) e.l.size() - 1, e.loopEnd); }
        if (get ("ampeg_attack").isNotEmpty() && atk < 0) atk = get ("ampeg_attack").getFloatValue();
        if (get ("ampeg_release").isNotEmpty() && rel < 0) rel = get ("ampeg_release").getFloatValue();
        r.bank->regions.push_back (std::move (e));
    }
    r.name = f.getFileNameWithoutExtension();
    if (r.bank->regions.empty()) { r.bank.reset(); r.report << "SFZ: no usable regions found (" << missing << " samples missing or unreadable).\n"; return; }
    r.ok = true; r.fidelity = 3;
    r.set ("aSrc", 1.0f); r.set ("aLvl", 0.9f); r.set ("cutoff", 20000.0f); r.set ("fType", 0.0f); r.set ("res", 0.0f); r.set ("aS", 1.0f);
    if (atk >= 0) r.set ("aA", clampf (atk, 0.001, 10));
    r.set ("aR", rel >= 0 ? clampf (rel, 0.002, 12) : 0.2f);
    r.report << "SFZ: " << sampleCount << " regions loaded (" << missing << " missing). Mapped: sample, key ranges, root key, velocity layers, tune/transpose, volume, loop points, ampeg attack/release.\n"
             << "Not supported: round robin, LFOs/filters inside the SFZ, #include/#define, crossfades. Fidelity: high for the sample mapping.\n";
}

// ---- Vital (.vital JSON) ----------------------------------------------------------------------------------------
inline void collectKeyframes (const juce::var& v, std::vector<std::pair<int, std::vector<float>>>& out, int& unsupported)
{
    if (auto* o = v.getDynamicObject())
    {
        if (o->hasProperty ("wave_data"))
        {
            juce::MemoryOutputStream mo; const auto b64 = o->getProperty ("wave_data").toString();
            if (juce::Base64::convertFromBase64 (mo, b64) && mo.getDataSize() >= 64 * sizeof (float))
            {
                std::vector<float> w (mo.getDataSize() / sizeof (float)); std::memcpy (w.data(), mo.getData(), w.size() * sizeof (float));
                out.emplace_back ((int) o->getProperty ("position"), std::move (w));
            }
        }
        if (o->hasProperty ("type") && (o->getProperty ("type").toString().contains ("Audio") || o->getProperty ("type").toString().contains ("Line") || o->getProperty ("type").toString().contains ("Shape"))) ++unsupported;
        for (auto& kv : o->getProperties()) collectKeyframes (kv.value, out, unsupported);
    }
    else if (auto* a = v.getArray()) for (auto& e : *a) collectKeyframes (e, out, unsupported);
}

inline std::shared_ptr<es::Wavetable> vitalTable (const juce::var& wt, const juce::String& name, int& unsupported)
{
    std::vector<std::pair<int, std::vector<float>>> kf; collectKeyframes (wt, kf, unsupported);
    if (kf.empty()) return nullptr;
    std::sort (kf.begin(), kf.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
    const int frames = kf.size() == 1 ? 1 : 64;
    std::vector<float> raw ((size_t) frames * es::kN);
    for (int f = 0; f < frames; ++f)
    {
        const double pos = frames == 1 ? kf[0].first : (double) f / (frames - 1) * 255.0;
        size_t hi = 0; while (hi < kf.size() && (double) kf[hi].first < pos) ++hi;
        std::vector<float> fa (es::kN), fb (es::kN);
        const auto at = [&] (size_t i, std::vector<float>& d) { es::resampleCycle (kf[i].second.data(), (int) kf[i].second.size(), d.data()); };
        if (hi == 0) { at (0, fa); fb = fa; } else if (hi >= kf.size()) { at (kf.size() - 1, fa); fb = fa; }
        else
        {
            at (hi - 1, fa); at (hi, fb);
            const double t = (pos - kf[hi - 1].first) / std::max (1, kf[hi].first - kf[hi - 1].first);
            for (int i = 0; i < es::kN; ++i) fa[(size_t) i] = (float) (fa[(size_t) i] * (1 - t) + fb[(size_t) i] * t);
            fb = fa;
        }
        std::memcpy (&raw[(size_t) f * es::kN], fa.data(), sizeof (float) * es::kN);
    }
    return es::Wavetable::make (raw, frames, name.toStdString());
}

inline void vitalResult (Result& r, const juce::File& f)
{
    const auto root = juce::JSON::parse (f);
    auto* ro = root.getDynamicObject(); auto* st = ro ? ro->getProperty ("settings").getDynamicObject() : nullptr;
    if (! st) { r.report << "Not a valid .vital file (no 'settings' object).\n"; return; }
    r.name = ro->getProperty ("preset_name").toString(); if (r.name.isEmpty()) r.name = f.getFileNameWithoutExtension();
    const auto num = [&] (const juce::String& k, double d) { return st->hasProperty (k) ? (double) st->getProperty (k) : d; };
    int mapped = 0, approx = 0; juce::StringArray notes, lost;
    const auto hzOfNote = [] (double n) { return 440.0 * std::pow (2.0, (n - 69.0) / 12.0); };
    const auto envTime = [] (double raw) { return std::pow (std::max (0.0, raw), 4.0); };

    for (int o = 1; o <= 2; ++o)
    {
        const auto P = "osc_" + juce::String (o) + "_"; const char* L = o == 1 ? "a" : "b";
        const bool on = num (P + "on", o == 1 ? 1 : 0) > 0.5;
        if (o == 2) r.set ("bOn", on ? 1.0f : 0.0f);
        if (! on && o == 1) r.set ("aLvl", 0.0f);
        r.set (juce::String (L) + "Lvl", clampf (std::sqrt (std::max (0.0, num (P + "level", 0.7071))) * 0.95 + 0.0, 0, 1) * (on ? 1.0f : 0.0f));
        r.set (juce::String (L) + "Tune", clampf (std::round (num (P + "transpose", 0)), -24, 24));
        r.set (juce::String (L) + "Fine", clampf (num (P + "tune", 0) * 100.0, -100, 100));
        r.set (juce::String (L) + "Pos", clampf (num (P + "wave_frame", 0) / 256.0, 0, 1));
        if (o == 1)
        {
            r.set ("uni", clampf (num (P + "unison_voices", 1), 1, 7)); r.set ("uniDet", clampf (num (P + "unison_detune", 4.47) * 5.0, 0, 100));
            if (num (P + "unison_voices", 1) > 7) notes.add ("Osc 1 unison " + juce::String ((int) num (P + "unison_voices", 1)) + " voices capped at 7");
            ++approx;
        }
        ++mapped;
        int unsup = 0; juce::var wtv; if (auto* arr = st->getProperty ("wavetables").getArray()) if (arr->size() >= o) wtv = (*arr)[o - 1];
        auto tbl = vitalTable (wtv, r.name + " osc" + juce::String (o), unsup);
        if (tbl) { (o == 1 ? r.wtA : r.wtB) = tbl; r.set (juce::String (L) + "Wt", (float) es::kBuiltinCount); ++mapped; }
        else if (on) { r.set (juce::String (L) + "Wt", o == 1 ? 1.0f : 0.0f); lost.add ("Osc " + juce::String (o) + " wavetable has no stored keyframes (generated by line/shape/audio components): substituted a built-in table"); }
        if (unsup) lost.add ("Osc " + juce::String (o) + ": " + juce::String (unsup) + " procedural wavetable component(s) (line/shape/audio-file) not reconstructed; baked keyframes used if present");
    }
    // filter 1
    if (num ("filter_1_on", 0) > 0.5)
    {
        static const int modelMap[8] = { 1, 1, 5, 1, 5, 3, 4, 4 };
        const int model = (int) num ("filter_1_model", 0); r.set ("fType", (float) modelMap[juce::jlimit (0, 7, model)]);
        r.set ("cutoff", clampf (hzOfNote (num ("filter_1_cutoff", 60)), 20, 20000));
        r.set ("res", clampf (num ("filter_1_resonance", 0.5) * 0.9, 0, 1)); r.set ("fDrive", clampf (num ("filter_1_drive", 0) / 20.0 * 0.6, 0, 1));
        r.set ("keytrk", clampf (num ("filter_1_keytrack", 0), 0, 1)); mapped += 4; ++approx;
        if (model >= 5) notes.add ("Filter model " + juce::String (model) + " (formant/comb/phase) approximated by a band/notch filter");
    }
    else { r.set ("cutoff", 20000.0f); r.set ("res", 0.0f); r.set ("fType", 0.0f); ++mapped; }
    // envelopes
    const auto env = [&] (int e, const char* a, const char* d, const char* s, const char* rl)
    {
        const auto P = "env_" + juce::String (e) + "_";
        r.set (a, clampf (envTime (num (P + "attack", 0.1495)), 0.001, 10)); r.set (d, clampf (envTime (num (P + "decay", 1.0)), 0.002, 10));
        r.set (s, clampf (num (P + "sustain", 1.0), 0, 1)); r.set (rl, clampf (envTime (num (P + "release", 0.5476)), 0.002, 12)); mapped += 4; ++approx;
    };
    env (1, "aA", "aD", "aS", "aR"); env (2, "eA", "eD", "eS", "eR");
    for (int l = 1; l <= 2; ++l) { r.set ("l" + juce::String (l) + "Rate", clampf (std::pow (2.0, num ("lfo_" + juce::String (l) + "_frequency", 1)), 0.02, 30)); ++approx; }
    notes.add ("LFO shapes are drawn curves in Vital: mapped to sine (LFO 1) / triangle (LFO 2)");
    // modulation routing
    int slot = 0, droppedMods = 0, mappedMods = 0;
    if (auto* mods = st->getProperty ("modulations").getArray())
    {
        for (int i = 0; i < mods->size(); ++i)
        {
            auto* m = (*mods)[i].getDynamicObject(); if (! m) continue;
            const auto sName = m->getProperty ("source").toString(), dName = m->getProperty ("destination").toString();
            if (sName.isEmpty() || dName.isEmpty()) continue;
            if (num ("modulation_" + juce::String (i + 1) + "_bypass", 0) > 0.5) continue;
            const double amt = num ("modulation_" + juce::String (i + 1) + "_amount", 0);
            int src = 0;
            if (sName == "lfo_1") src = es::sLfo1; else if (sName == "lfo_2") src = es::sLfo2; else if (sName == "env_2") src = es::sEnvF; else if (sName == "env_1") src = es::sEnvA;
            else if (sName == "velocity") src = es::sVel; else if (sName == "mod_wheel" || sName == "modwheel") src = es::sWheel; else if (sName == "note") src = es::sKey; else if (sName == "random") src = es::sRand;
            else if (sName.startsWith ("macro_control_")) src = es::sMac1 + juce::jlimit (0, 3, sName.getTrailingIntValue() - 1);
            int dst = 0; double scale = 1.0;
            if (dName == "filter_1_cutoff") { dst = es::dCutoff; scale = 128.0 / 60.0; } else if (dName == "filter_1_resonance") dst = es::dRes;
            else if (dName == "osc_1_wave_frame") dst = es::dPosA; else if (dName == "osc_2_wave_frame") dst = es::dPosB;
            else if (dName.endsWith ("_tune") || dName.endsWith ("_transpose") || dName == "pitch") { dst = es::dPitch; scale = dName.endsWith ("_transpose") ? 8.0 : 0.083; }
            else if (dName.endsWith ("_level") || dName == "volume") dst = es::dLevel; else if (dName.endsWith ("_pan")) dst = es::dPan;
            else if (dName.endsWith ("unison_detune")) dst = es::dDetune; else if (dName == "filter_1_drive") dst = es::dDrive;
            else if (dName == "reverb_dry_wet") dst = es::dReverb; else if (dName == "delay_dry_wet") dst = es::dDelay; else if (dName == "chorus_dry_wet") dst = es::dChorus;
            if (! src || ! dst) { ++droppedMods; lost.add ("modulation " + sName + " -> " + dName); continue; }
            const float a = clampf (amt * scale, -1, 1);
            if (src == es::sEnvF && dst == es::dCutoff) { r.set ("fEnv", a); ++mappedMods; continue; }
            if (slot >= es::kSlots) { ++droppedMods; lost.add ("modulation " + sName + " -> " + dName + " (all 6 slots used)"); continue; }
            ++slot; r.set ("m" + juce::String (slot) + "Src", (float) src); r.set ("m" + juce::String (slot) + "Dst", (float) dst); r.set ("m" + juce::String (slot) + "Amt", a); ++mappedMods;
        }
    }
    for (int m = 1; m <= 4; ++m) { r.set ("mac" + juce::String (m), clampf (num ("macro_control_" + juce::String (m), 0), 0, 1)); r.macroNames[(size_t) m - 1] = ro->getProperty ("macro" + juce::String (m)).toString(); }
    // effects
    if (num ("chorus_on", 0) > 0.5) { r.set ("chorus", clampf (num ("chorus_dry_wet", 0.5), 0, 1)); ++mapped; }
    if (num ("delay_on", 0) > 0.5) { r.set ("dly", clampf (num ("delay_dry_wet", 0.3), 0, 1)); r.set ("dlyFb", clampf (num ("delay_feedback", 0.4), 0, 0.9)); ++mapped; }
    if (num ("reverb_on", 0) > 0.5) { r.set ("rev", clampf (num ("reverb_dry_wet", 0.25), 0, 1)); r.set ("revSz", clampf (num ("reverb_size", 0.5), 0, 1)); ++mapped; }
    if (num ("distortion_on", 0) > 0.5) { r.set ("mDrive", clampf (num ("distortion_drive", 0) / 30.0 + 0.2, 0, 1)); ++approx; }
    if (num ("phaser_on", 0) > 0.5 || num ("flanger_on", 0) > 0.5 || num ("eq_on", 0) > 0.5 || num ("compressor_on", 0) > 0.5) lost.add ("phaser/flanger/EQ/compressor effects (EEzy Synth has chorus, delay, reverb, drive)");
    if (num ("filter_2_on", 0) > 0.5) lost.add ("filter 2");
    if (num ("osc_3_on", 0) > 0.5) lost.add ("oscillator 3");
    if (num ("sample_on", 0) > 0.5) lost.add ("Vital sample layer");
    r.set ("poly", clampf (num ("polyphony", 8), 1, 16)); r.set ("bend", clampf (num ("pitch_bend_range", 2), 0, 24)); r.set ("mono", num ("legato", 0) > 0.5 && num ("polyphony", 8) <= 1 ? 1.0f : 0.0f);
    r.ok = true;
    const bool haveWt = r.wtA != nullptr;
    r.fidelity = haveWt && lost.size() <= 2 ? 2 : 1;
    r.report << "Vital preset '" << r.name << "' imported. " << mapped << " settings mapped directly, " << approx << " mapped approximately, " << mappedMods << " modulation routings kept, " << droppedMods << " dropped.\n";
    if (haveWt) r.report << "Wavetables: baked keyframes reconstructed (linear morph between keyframes, 64 frames). Same raw waveforms as Vital.\n";
    for (auto& n : notes) r.report << "~ " << n << "\n";
    for (auto& n : lost) r.report << "x lost: " << n << "\n";
    r.report << "Fidelity: MEDIUM at best. Waveforms/envelopes/filter settings carry over, but Vital's filter, unison and LFO algorithms differ, so expect the same character, not a null-test match.\n";
}

// ---- u-he Diva/Hive .h2p (heuristic) and Serum containers ---------------------------------------------------------
inline void h2pResult (Result& r, const juce::File& f)
{
    auto text = f.loadFileAsString();
    while (true) { const int a = text.indexOf ("/*"), b = text.indexOf ("*/"); if (a < 0 || b < a) break; text = text.substring (0, a) + text.substring (b + 2); }
    juce::StringArray lines; lines.addLines (text);
    juce::String section; int matched = 0, seen = 0; juce::StringArray ignored;
    const auto norm = [] (double v, double lo, double hi, bool logScale) { return logScale ? lo * std::pow (hi / lo, juce::jlimit (0.0, 1.0, v)) : lo + (hi - lo) * juce::jlimit (0.0, 1.0, v); };
    r.name = f.getFileNameWithoutExtension();
    for (auto line : lines)
    {
        line = line.trim(); if (line.isEmpty()) continue;
        if (line.startsWithIgnoreCase ("#cm=")) { section = line.substring (4).trim().toLowerCase(); continue; }
        if (line.startsWithChar ('#')) continue;
        const int eq = line.indexOfChar ('='); if (eq < 0) continue;
        ++seen;
        const auto key = (section + ":" + line.substring (0, eq).trim()).toLowerCase(); const double v = line.substring (eq + 1).trim().getDoubleValue();
        const bool nrm = v >= 0.0 && v <= 1.0; bool hit = true;
        const bool isAmp = key.contains ("vca") || key.contains ("env1") || key.contains ("env 1");
        if (key.contains ("cutoff")) r.set ("cutoff", nrm ? (float) norm (v, 20, 20000, true) : (v <= 135 ? clampf (440.0 * std::pow (2.0, (v - 69) / 12.0), 20, 20000) : clampf (v, 20, 20000)));
        else if (key.contains ("resonance") || key.endsWith (":res")) r.set ("res", clampf (v, 0, 1));
        else if (key.contains ("attack")) r.set (isAmp && ! key.contains ("env2") ? "aA" : "eA", nrm ? (float) norm (v, 0.001, 8, true) : clampf (v, 0.001, 10));
        else if (key.contains ("decay")) r.set (isAmp && ! key.contains ("env2") ? "aD" : "eD", nrm ? (float) norm (v, 0.005, 8, true) : clampf (v, 0.002, 10));
        else if (key.contains ("sustain")) r.set (isAmp && ! key.contains ("env2") ? "aS" : "eS", clampf (v, 0, 1));
        else if (key.contains ("release")) r.set (isAmp && ! key.contains ("env2") ? "aR" : "eR", nrm ? (float) norm (v, 0.005, 10, true) : clampf (v, 0.002, 12));
        else if (key.contains ("detune") && key.contains ("osc")) r.set ("uniDet", clampf (v * 40.0, 0, 100));
        else if (key.contains ("chorus") && (key.contains ("mix") || key.contains ("level") || key.contains ("amount"))) r.set ("chorus", clampf (v, 0, 1));
        else if (key.contains ("reverb") && (key.contains ("mix") || key.contains ("level") || key.contains ("amount"))) r.set ("rev", clampf (v, 0, 1));
        else if (key.contains ("delay") && (key.contains ("mix") || key.contains ("level") || key.contains ("amount"))) r.set ("dly", clampf (v, 0, 1));
        else if (key.contains ("polyphony") || key.contains ("voices")) r.set ("poly", clampf (std::round (v), 1, 16));
        else hit = false;
        if (hit) ++matched; else if (ignored.size() < 12) ignored.add (key);
    }
    r.ok = matched > 0; r.fidelity = matched > 0 ? 1 : 0;
    if (! r.ok) { r.report << "No recognisable parameters found in this .h2p (" << seen << " key=value lines read).\n"; return; }
    r.set ("aWt", 1.0f); r.set ("aPos", 1.0f);
    r.report << "u-he .h2p text preset: " << matched << " of " << seen << " lines matched by fuzzy name (cutoff, resonance, envelopes, detune, chorus/reverb/delay, polyphony). "
             << "Oscillator waveforms/VCO models/filter models are NOT mapped (a saw table is used). Fidelity: LOW - this parser is heuristic because the .h2p key names could not be verified against official docs. "
             << "For an exact copy, bounce a note from Diva and use Match Sound.\n";
}

inline void serumResult (Result& r, const juce::File& f)
{
    juce::MemoryBlock mb; f.loadFileAsData (mb);
    const auto* d = (const unsigned char*) mb.getData(); const size_t n = mb.getSize();
    juce::String meta, nameGuess = f.getFileNameWithoutExtension(); bool xfer = false;
    for (size_t i = 0; i + 17 < n && i < 4096; ++i)
        if (std::memcmp (d + i, "XferJson", 8) == 0)
        {
            xfer = true; size_t j = i + 8; if (d[j] == 0) ++j;
            juce::uint64 len = 0; for (int b = 0; b < 8; ++b) len |= (juce::uint64) d[j + (size_t) b] << (8 * b);
            j += 8; if (len > 0 && len < 200000 && j + len <= n) meta = juce::String::fromUTF8 ((const char*) d + j, (int) len);
            break;
        }
    auto lower = (nameGuess + " " + meta).toLowerCase();
    struct T { const char* key; const char* preset; }; const T tm[] = { { "bass", "Sub Bass" }, { "lead", "Saw Stack Lead" }, { "pad", "Warm Pad" }, { "pluck", "Soft Pluck" }, { "key", "Tine Keys" }, { "arp", "Digital Arp" }, { "seq", "Digital Arp" }, { "fx", "Alien Morph" }, { "sub", "Sub Bass" }, { "string", "Orbital Strings" }, { "organ", "Organ Keys" } };
    const char* pick = nullptr; for (auto& t : tm) if (lower.contains (t.key)) { pick = t.preset; break; }
    r.name = nameGuess;
    if (pick) for (auto& p : sy::presets()) if (juce::String (p.name) == pick)
    {
        juce::StringArray tok; tok.addTokens (p.values, " ", ""); for (auto& t : tok) { const int e = t.indexOfChar ('='); if (e > 0) r.set (t.substring (0, e), t.substring (e + 1).getFloatValue()); }
    }
    r.ok = true; r.fidelity = 0;
    r.report << (xfer ? "Serum container recognised (XferJson header). " : "Serum/VST2 preset file recognised. ")
             << "The sound data inside is a proprietary compressed format (zstd + CBOR / opaque chunk) that this plug-in cannot decode, so NO Serum parameters or embedded wavetables were read. "
             << (pick ? juce::String ("Loaded the closest EEzy template (") + pick + ") from the preset name/tags only. " : "No category tag found, so the patch was left unchanged. ")
             << "To get the real sound: (1) load Serum's own wavetable .wav files with Import (exact), and/or (2) bounce a held note from Serum and use Match Sound. Fidelity: none for parameters.\n";
}

// ---- Match Sound: audio recording -> editable patch ---------------------------------------------------------------
inline void matchResult (Result& r, const juce::File& f)
{
    Audio a; if (! readAudio (f, a, 4000000)) { r.report << "Could not read audio (needs a WAV/AIFF/FLAC of 0.3 - 80 s).\n"; return; }
    auto x = monoOf (a); const int n = (int) x.size(); const double sr = a.rate;
    const int hop = (int) (sr * 0.01); const int nw = n / hop; if (nw < 12) { r.report << "Audio too short to analyse.\n"; return; }
    std::vector<float> rms ((size_t) nw);
    for (int w = 0; w < nw; ++w) { double s = 0; for (int i = 0; i < hop; ++i) s += (double) x[(size_t) (w * hop + i)] * x[(size_t) (w * hop + i)]; rms[(size_t) w] = (float) std::sqrt (s / hop); }
    const float pk = *std::max_element (rms.begin(), rms.end()); if (pk < 1.0e-4f) { r.report << "Audio is silent.\n"; return; }
    int on = 0; while (on < nw && rms[(size_t) on] < pk * 0.01f) ++on;
    int pkW = on; for (int w = on; w < nw; ++w) if (rms[(size_t) w] > rms[(size_t) pkW]) pkW = w;
    int end = nw - 1; while (end > pkW && rms[(size_t) end] < pk * 0.01f) --end;
    int a90 = on; // attack ends when the level stops growing quickly (<12% per 100 ms), or at the peak
    while (a90 < pkW && a90 + 10 < nw && rms[(size_t) (a90 + 10)] > rms[(size_t) a90] * 1.12f) ++a90;
    const double attack = juce::jmax (0.002, (a90 - on) * 0.01);
    // sustain = median level over the 30%-60% span after the peak (or the tail if short)
    std::vector<float> mid; const int s0 = pkW + (end - pkW) * 3 / 10, s1 = pkW + (end - pkW) * 6 / 10; for (int w = s0; w <= s1 && w < nw; ++w) mid.push_back (rms[(size_t) w]);
    float sus = 0; if (! mid.empty()) { std::sort (mid.begin(), mid.end()); sus = mid[mid.size() / 2] / pk; }
    const bool sustained = sus > 0.12f;
    double decay = 0.3; int dW = pkW; while (dW < end && rms[(size_t) dW] > pk * (sus + (1 - sus) * 0.15f)) ++dW; decay = juce::jmax (0.02, (dW - pkW) * 0.01);
    int rW = end; while (rW > pkW && rms[(size_t) rW] < pk * juce::jmax (0.05f, sus * 0.5f)) --rW;
    double release = juce::jlimit (0.05, 4.0, (end - rW) * 0.01 + 0.08);
    double conf = 0; const int pitchStart = on + (int) ((end - on) * 0.2); std::vector<float> seg (x.begin() + (size_t) juce::jmin (n - 8192, pitchStart * hop), x.end());
    const double hz = detectPitch (seg, sr, conf);
    r.name = f.getFileNameWithoutExtension() + " (match)";
    // exact reference: the recording itself as a sample region (switch Osc A source to compare)
    r.bank = std::make_shared<es::SampleBank>(); r.bank->name = f.getFileNameWithoutExtension().toStdString();
    r.report << "Analysis: onset " << juce::String (on * 0.01, 2) << " s, attack " << juce::String (attack * 1000, 0) << " ms, decay " << juce::String (decay, 2) << " s, sustain "
             << juce::String (sus, 2) << ", release ~" << juce::String (release, 2) << " s.\n";
    if (hz > 30 && conf > 0.55)
    {
        const int root = juce::jlimit (0, 127, (int) std::lround (69.0 + 12.0 * std::log2 (hz / 440.0)));
        Audio ref = a; ref.l.assign (x.begin() + (size_t) on * (size_t) hop, x.end()); ref.r.clear(); addRegion (*r.bank, ref, root);
        const int K = 32; std::vector<float> raw ((size_t) K * es::kN);
        const double P = sr / hz; const int safe = n - (int) (3 * P) - 4;
        const int tOn = juce::jmin (safe, on * hop + (int) (attack * sr * 0.5) + (int) (2 * P));
        const int t1 = juce::jmax (tOn + (int) (0.1 * sr), juce::jmin (safe, rW * hop)); const int t0 = tOn;
        for (int k = 0; k < K; ++k)
        {
            int tk = t0 + (int) ((double) (t1 - t0) * k / (K - 1));
            int z = tk; for (int i = 0; i < (int) P; ++i) if (x[(size_t) (tk + i)] <= 0.0f && x[(size_t) (tk + i + 1)] > 0.0f) { z = tk + i; break; }
            double e = 0;
            for (int i = 0; i < es::kN; ++i)
            {
                const double p = z + (double) i * P / es::kN; const int i0 = (int) p; const float fr = (float) (p - i0);
                const float v = x[(size_t) i0] * (1 - fr) + x[(size_t) i0 + 1] * fr; raw[(size_t) k * es::kN + (size_t) i] = v; e += (double) v * v;
            }
            const float g = (float) (0.3 / std::sqrt (e / es::kN + 1.0e-12)); for (int i = 0; i < es::kN; ++i) raw[(size_t) k * es::kN + (size_t) i] *= g;
        }
        r.wtA = es::Wavetable::make (raw, K, "Matched " + f.getFileNameWithoutExtension().toStdString());
        r.set ("aWt", (float) es::kBuiltinCount); r.set ("aSrc", 0.0f); r.set ("aPos", 0.0f); r.set ("aLvl", 0.9f); r.set ("bOn", 0.0f); r.set ("uni", 1.0f);
        r.set ("cutoff", 20000.0f); r.set ("fType", 0.0f); r.set ("res", 0.0f); r.set ("fEnv", 0.0f);
        r.set ("m1Src", (float) es::sEnvF); r.set ("m1Dst", (float) es::dPosA); r.set ("m1Amt", 1.0f);
        r.set ("eA", clampf ((t1 - on * hop) / sr, 0.05, 10)); r.set ("eS", 1.0f); r.set ("eD", 1.0f);
        r.set ("aA", clampf (attack, 0.001, 5)); r.set ("aD", clampf (decay, 0.01, 10)); r.set ("aS", clampf (sustained ? sus : 0.0, 0, 1)); r.set ("aR", clampf (release, 0.01, 8));
        r.set ("quality", 1.0f); r.set ("autoLvl", 1.0f);
        r.report << "Pitch " << juce::String (hz, 1) << " Hz = " << noteName (root) << " (confidence " << juce::String (conf, 2) << "). Built a " << K << "-frame morphing wavetable from successive single cycles of the "
                 << "sustain (timbre evolution follows Env 2 -> Osc A position), plus amp envelope. PLAY " << noteName (root) << " to match the original pitch. "
                 << "The raw recording is also loaded as a sample: set Osc A Source to 'Sample' for an exact A/B reference.\n"
                 << "Fidelity: MEDIUM for pitched, evolving single-voice sounds (pads, leads, basses, keys). Not captured: unison/chorus width, resonant sweeps faster than ~0.1 s, FX tails, polyphonic or noisy sounds.\n";
        r.fidelity = 2;
    }
    else
    {
        Audio ref = a; ref.l.assign (x.begin() + (size_t) on * (size_t) hop, x.end()); ref.r.clear(); addRegion (*r.bank, ref, 60);
        r.set ("aSrc", 1.0f); r.set ("aLvl", 0.9f); r.set ("cutoff", 20000.0f); r.set ("fType", 0.0f); r.set ("res", 0.0f); r.set ("aS", 1.0f); r.set ("aR", 0.15f);
        r.report << "No stable pitch found (noisy, percussive or polyphonic), so the recording is loaded as a sample on C4 (exact). Fidelity: exact for this one sound.\n"; r.fidelity = 3;
    }
    r.ok = true;
}

inline Result importFile (const juce::File& f)
{
    Result r; const auto ext = f.getFileExtension().toLowerCase();
    if (! f.existsAsFile()) { r.report = "File not found.\n"; return r; }
    if (ext == ".vital") vitalResult (r, f);
    else if (ext == ".sfz") sfzResult (r, f);
    else if (ext == ".h2p") h2pResult (r, f);
    else if (ext == ".serumpreset" || ext == ".fxp" || ext == ".fxb") serumResult (r, f);
    else if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".ogg" || ext == ".mp3")
    {
        Audio a; if (! readAudio (f, a)) { r.report = "Could not read this audio file (too long or unsupported).\n"; return r; }
        if (looksLikeWavetable (a, f)) wavetableResult (r, a, f); else sampleResult (r, a, f);
    }
    else r.report << "Unsupported file type '" << ext << "'. Supported: .wav/.aif/.flac (wavetable or sample), .sfz, .vital, .h2p (heuristic), .fxp/.SerumPreset (recognised only).\n";
    return r;
}
} // namespace imp
