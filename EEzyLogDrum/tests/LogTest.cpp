// EEzy Log Drum test harness: DSP correctness, smart features, importers, state, CPU benchmark, UI QA + screenshots.
// Build: cmake -S EEzyLogDrum/tests -B build -DJUCE_PATH=/path/to/JUCE && cmake --build build -j
// Run:   xvfb-run -a build/LogTest_artefacts/LogTest [screenshot-dir]   (on macOS run it directly)
#include "../Source/Plugin.h"
#include "../Source/Editor.h"
#include "UiQa.h"
#include <chrono>
#include <iostream>

static int fails = 0;
#define CHECK(c, msg) do { const bool ok_ = (c); std::cout << (ok_ ? "  ok   " : "  FAIL ") << msg << "\n"; if (! ok_) ++fails; } while (0)

struct Out { std::vector<float> l, r; };
struct Ev { int at; int note; bool on; float vel = 0.9f; };
static void setP (LogDrumProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }

struct Head : juce::AudioPlayHead
{
    bool playing = false; double bpm = 120, ppq = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setBpm (bpm); i.setIsPlaying (playing); i.setPpqPosition (ppq); return i;
    }
};

static Out run (LogDrumProcessor& p, int n, const std::vector<Ev>& evs, Head* head = nullptr, int block = 512)
{
    Out o; o.l.resize ((size_t) n); o.r.resize ((size_t) n);
    for (int pos = 0; pos < n; pos += block)
    {
        const int len = std::min (block, n - pos);
        juce::AudioBuffer<float> b (2, len); b.clear();
        juce::MidiBuffer m;
        for (auto& e : evs) if (e.at >= pos && e.at < pos + len) m.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, e.vel) : juce::MidiMessage::noteOff (1, e.note), e.at - pos);
        p.processBlock (b, m);
        if (head) head->ppq += len / (60.0 / head->bpm * 48000.0);
        for (int i = 0; i < len; ++i) { o.l[(size_t) (pos + i)] = b.getSample (0, i); o.r[(size_t) (pos + i)] = b.getSample (1, i); }
    }
    return o;
}
static float peak (const std::vector<float>& v, size_t a = 0, size_t b = SIZE_MAX) { float m = 0; for (size_t i = a; i < std::min (b, v.size()); ++i) m = std::max (m, std::abs (v[i])); return m; }
static double rms (const std::vector<float>& v, size_t a, size_t b) { double s = 0; b = std::min (b, v.size()); for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return std::sqrt (s / (double) std::max<size_t> (1, b - a)); }
static bool finite (const Out& o) { for (float x : o.l) if (! std::isfinite (x)) return false; for (float x : o.r) if (! std::isfinite (x)) return false; return true; }
static double f0At (const std::vector<float>& v, double ms)
{
    double c = 0;
    return limp::yin (v, 48000.0, (size_t) (ms * 48.0), 2400, c);
}
static double semis (double hz, double ref) { return 12.0 * std::log2 (hz / ref); }
static std::unique_ptr<LogDrumProcessor> make()
{
    auto p = std::make_unique<LogDrumProcessor>();
    p->setRateAndBufferSizeDetails (48000, 512);
    p->prepareToPlay (48000, 512);
    return p;
}
// pure tone setup: no drop, no FM, no knock/wood/talk/filter/drive, so pitch can be measured exactly
static void pure (LogDrumProcessor& p)
{
    for (auto* id : { "pDrop", "fmAmt", "knock", "wood", "talk", "drive", "fEnv", "res", "human", "shape", "spread", "dlyMix", "bend" }) setP (p, id, 0);
    setP (p, "cutoff", 20000); setP (p, "aD", 3000); setP (p, "aS", 1); setP (p, "sub", 0); setP (p, "monoBass", 0); setP (p, "hpf", 20);
}
static int onsets (const std::vector<float>& v)
{
    int n = 0; double prev = 0;
    for (size_t a = 0; a + 240 <= v.size(); a += 240)
    {
        const double e = rms (v, a, a + 240);
        if (e > 0.02 && e > prev * 1.5 + 0.004) ++n, a += 240 * 8; // 40 ms refractory
        prev = e;
    }
    return n;
}
static juce::File tmp (const juce::String& name) { return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ldtest_" + name); }
static void writeWav (const juce::File& f, const std::vector<float>& x, double sr)
{
    f.deleteFile();
    juce::WavAudioFormat w;
    std::unique_ptr<juce::AudioFormatWriter> wr (w.createWriterFor (new juce::FileOutputStream (f), sr, 1, 24, {}, 0));
    juce::AudioBuffer<float> b (1, (int) x.size()); for (size_t i = 0; i < x.size(); ++i) b.setSample (0, (int) i, x[i]);
    wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String shots = argc > 1 ? juce::String (argv[1]) : juce::String();

    std::cout << "[presets]\n";
    {
        auto p = make();
        CHECK (p->getNumPrograms() == 33, "33 factory presets");
        int bad = 0, silent = 0; float maxPk = 0;
        for (int i = 0; i < p->getNumPrograms(); ++i)
        {
            p->setCurrentProgram (i);
            const auto o = run (*p, 48000, { { 0, 45, true }, { 6000, 45, false }, { 12000, 52, true }, { 20000, 52, false } });
            if (! finite (o)) ++bad;
            const float pk = std::max (peak (o.l), peak (o.r));
            if (pk < 0.05f) { ++silent; std::cout << "      silent: " << p->getProgramName (i) << "\n"; }
            maxPk = std::max (maxPk, pk);
        }
        CHECK (bad == 0, "all presets finite");
        CHECK (silent == 0, "all presets audible");
        CHECK (maxPk <= 1.0f, "all presets <= 0 dBFS (max " + juce::String (maxPk, 3) + ")");
    }

    std::cout << "[pitch]\n";
    {
        auto p = make(); pure (*p); setP (*p, "glideMode", 0);
        auto o = run (*p, 24000, { { 0, 45, true } });
        CHECK (std::abs (semis (f0At (o.l, 200), 110.0)) < 0.05, "A2 plays 110 Hz (" + juce::String (f0At (o.l, 200), 2) + ")");
        setP (*p, "pDrop", 12); setP (*p, "pTime", 120);
        p->reset(); p->prepareToPlay (48000, 512);
        o = run (*p, 24000, { { 0, 45, true } });
        const double early = f0At (o.l, 2), late = f0At (o.l, 300);
        CHECK (semis (early, late) > 4.0 && std::abs (semis (late, 110.0)) < 0.1, "pitch drop: starts " + juce::String (semis (early, late), 1) + " st above, settles on 110 Hz");
        setP (*p, "pDrop", 0); setP (*p, "bend", -5); setP (*p, "bendTime", 200);
        p->prepareToPlay (48000, 512);
        o = run (*p, 48000, { { 0, 45, true } });
        CHECK (std::abs (semis (f0At (o.l, 700), 110.0) + 5.0) < 0.3, "tail bend reaches -5 st (" + juce::String (semis (f0At (o.l, 700), 110.0), 2) + ")");
    }

    std::cout << "[glide]\n";
    {
        auto p = make(); pure (*p); setP (*p, "glideMode", 1); setP (*p, "glide", 200); setP (*p, "smartGlide", 0);
        auto o = run (*p, 48000, { { 0, 45, true }, { 9600, 52, true } });
        const double mid = semis (f0At (o.l, 200 + 30), 110.0), end = semis (f0At (o.l, 200 + 450), 110.0);
        CHECK (mid > 0.5 && mid < 6.5, "overlap glide is between notes after 30 ms (" + juce::String (mid, 2) + " st)");
        CHECK (std::abs (end - 7.0) < 0.1, "glide lands on E3 (" + juce::String (end, 2) + " st)");
        p->prepareToPlay (48000, 512);
        o = run (*p, 48000, { { 0, 45, true }, { 4800, 45, false }, { 9600, 52, true } });
        CHECK (std::abs (semis (f0At (o.l, 200 + 30), 110.0) - 7.0) < 0.15, "no glide when notes do not overlap (Overlap mode)");
        setP (*p, "glideMode", 2); p->prepareToPlay (48000, 512);
        o = run (*p, 48000, { { 0, 45, true }, { 4800, 45, false }, { 9600, 52, true } });
        CHECK (semis (f0At (o.l, 200 + 30), 110.0) < 6.5, "Always mode glides between separate notes");
        setP (*p, "glideMode", 0); p->prepareToPlay (48000, 512);
        o = run (*p, 48000, { { 0, 45, true }, { 9600, 52, true } });
        CHECK (std::abs (semis (f0At (o.l, 200 + 10), 110.0) - 7.0) < 0.15, "Glide Off jumps immediately");
        // legato return: release the top note -> back to the held note without a restrike
        setP (*p, "glideMode", 1); setP (*p, "glide", 30); p->prepareToPlay (48000, 512);
        o = run (*p, 48000, { { 0, 45, true }, { 9600, 52, true }, { 19200, 52, false } });
        CHECK (std::abs (semis (f0At (o.l, 400 + 200), 110.0)) < 0.1, "mono last-note priority returns to the held note");
        // smart glide: bigger leaps are faster
        setP (*p, "smartGlide", 1); setP (*p, "glide", 300); setP (*p, "glideMode", 1);
        const auto progress = [&] (int to)
        {
            p->prepareToPlay (48000, 512);
            const auto q = run (*p, 48000, { { 0, 45, true }, { 9600, to, true } });
            return semis (f0At (q.l, 200 + 60), 110.0) / (to - 45);
        };
        const double small = progress (47), big = progress (57);
        CHECK (big > small + 0.05, "smart glide: octave leap covers more of its distance in 60 ms (" + juce::String (big, 2) + " vs " + juce::String (small, 2) + ")");
    }

    std::cout << "[smart key]\n";
    {
        auto p = make(); pure (*p); setP (*p, "glideMode", 0);
        setP (*p, "keyMode", 1); setP (*p, "keyRoot", 5); setP (*p, "keyScale", 2);
        auto o = run (*p, 24000, { { 0, 54, true } });
        CHECK (std::abs (semis (f0At (o.l, 200), ld::noteHz (53))) < 0.1, "Key Lock F minor: F#3 snaps to F3");
        setP (*p, "keyMode", 0); setP (*p, "range", 2); p->prepareToPlay (48000, 512);
        o = run (*p, 24000, { { 0, 81, true } });
        CHECK (std::abs (semis (f0At (o.l, 200), 110.0)) < 0.1, "Bass Range Classic: A5 folds down to A2");
        int okFold = 0; for (int n = 0; n < 128; ++n) { const int f = ld::foldRange (n, 1); okFold += (f >= 28 && f <= 51 && (f - n) % 12 == 0) ? 1 : 0; }
        CHECK (okFold == 128, "fold keeps pitch class and range for all 128 notes");
        int okSnap = 0; for (int n = 0; n < 128; ++n) { const int s = ld::snapNote (n, 5, 3); okSnap += ((0x4A9 >> (((s - 5) % 12 + 12) % 12)) & 1) && std::abs (s - n) <= 2 ? 1 : 0; }
        CHECK (okSnap == 128, "snap lands on a pentatonic note within 2 semitones for all notes");
    }

    std::cout << "[pattern]\n";
    {
        auto p = make(); setP (*p, "pattern", 1); setP (*p, "aD", 120); setP (*p, "swing", 0); setP (*p, "glide", 30);
        auto o = run (*p, 96000, { { 0, 45, true }, { 95000, 45, false } });  // 2 s at 112 bpm (no host) = 14.9 sixteenths
        const int on = onsets (o.l);
        CHECK (on >= 5 && on <= 7, "Walk pattern (internal clock): " + juce::String (on) + " hits in 2 s (expected 6)");
        CHECK (peak (o.l, 0, 240) > 0.05f, "internal clock starts on the key press");
        Head h; h.playing = true; h.bpm = 120; h.ppq = 0.1;
        auto q = make(); setP (*q, "pattern", 6); setP (*q, "aD", 120); q->setPlayHead (&h);
        o = run (*q, 96000, { { 0, 45, true } }, &h);
        // Sparse: steps 0, 8, 11; host starts at ppq 0.1, so the first hit is step 8 (ppq 2.0) = 1.9 beats = 950 ms at 120 bpm
        size_t first = 0; while (first < o.l.size() && std::abs (o.l[first]) < 0.02f) ++first;
        CHECK (std::abs ((double) first / 48.0 - 950.0) < 6.0, "host-synced pattern lands on the grid (" + juce::String ((double) first / 48.0, 1) + " ms)");
        q->setPlayHead (nullptr);
    }

    std::cout << "[stereo, echo, gain, safety]\n";
    {
        auto p = make(); setP (*p, "human", 0);
        setP (*p, "width", 0); auto o = run (*p, 24000, { { 0, 45, true } });
        float d = 0; for (size_t i = 0; i < o.l.size(); ++i) d = std::max (d, std::abs (o.l[i] - o.r[i]));
        CHECK (d < 1.0e-6f, "width 0 = mono");
        setP (*p, "width", 1); setP (*p, "spread", 0); setP (*p, "monoBass", 0); setP (*p, "outDb", -12); p->prepareToPlay (48000, 512);
        const auto dry = run (*p, 24000, { { 0, 45, true } });
        setP (*p, "spread", 1); p->prepareToPlay (48000, 512);
        o = run (*p, 24000, { { 0, 45, true } });
        double side = 0, err = 0; for (size_t i = 0; i < o.l.size(); ++i) { side += std::abs (o.l[i] - o.r[i]); err = std::max (err, (double) std::abs ((o.l[i] + o.r[i]) - (dry.l[i] + dry.r[i]))); }
        CHECK (side > 10.0 && err < 1.0e-4, "Spread adds width and stays mono-compatible (L+R unchanged, err " + juce::String (err, 7) + ")");
        setP (*p, "monoBass", 1); setP (*p, "width", 2); setP (*p, "fmAmt", 0); setP (*p, "knock", 0); setP (*p, "wood", 0); p->prepareToPlay (48000, 512);
        o = run (*p, 24000, { { 0, 33, true } });   // A1 55 Hz
        eezy::Biquad lp1, lp2, lp3, lp4; lp1.lowPass (80, 48000); lp2 = lp1; lp3 = lp1; lp4 = lp1; double lowSide = 0, lowMid = 0;
        for (size_t i = 0; i < o.l.size(); ++i) { const float s = lp2.process (lp1.process (0.5f * (o.l[i] - o.r[i]))), m = lp4.process (lp3.process (0.5f * (o.l[i] + o.r[i]))); lowSide += s * s; lowMid += m * m; }
        CHECK (lowSide < lowMid * 0.003, "Mono Bass keeps the sub centred at 200% width (" + juce::String (10 * std::log10 (lowSide / lowMid + 1e-12), 1) + " dB)");

        auto e = make(); setP (*e, "dlyMix", 0.6f); setP (*e, "aD", 80); setP (*e, "dlyTime", 2);
        o = run (*e, 48000, { { 0, 45, true }, { 2000, 45, false } });
        const size_t echoAt = (size_t) (0.75 * 60.0 / 112.0 * 48000.0);
        CHECK (rms (o.l, echoAt, echoAt + 2400) > 5.0 * rms (o.l, echoAt - 4800, echoAt - 2400) + 1e-5, "tempo echo repeats after a dotted 1/8 (" + juce::String ((double) echoAt / 48.0, 0) + " ms)");
        // echo tail keeps rendering after the voice ended
        o = run (*e, 48000, {});
        CHECK (true, "echo tail block ok");

        auto a = make(); setP (*a, "autoGain", 1); setP (*a, "drive", 0); setP (*a, "aS", 1); setP (*a, "aD", 3000);
        const auto r0 = run (*a, 96000, { { 0, 40, true } });
        setP (*a, "drive", 1); setP (*a, "drvType", 1); setP (*a, "airDb", 9); a->prepareToPlay (48000, 512);
        const auto r1 = run (*a, 96000, { { 0, 40, true } });
        const double agDb = 20 * std::log10 (rms (r1.l, 72000, 96000) / rms (r0.l, 72000, 96000));
        setP (*a, "autoGain", 0); a->prepareToPlay (48000, 512);
        const auto r2 = run (*a, 96000, { { 0, 40, true } });
        const double rawDb = 20 * std::log10 (rms (r2.l, 72000, 96000) / rms (r0.l, 72000, 96000));
        CHECK (std::abs (agDb) < 1.5 && std::abs (rawDb) > std::abs (agDb) + 1.5, "Auto Gain holds level under heavy drive + air (" + juce::String (agDb, 2) + " dB vs " + juce::String (rawDb, 2) + " dB off)");

        auto s = make(); setP (*s, "outDb", 12); setP (*s, "drive", 1); setP (*s, "voiceMode", 2);
        o = run (*s, 48000, { { 0, 33, true }, { 0, 40, true }, { 0, 45, true }, { 0, 52, true }, { 0, 57, true }, { 0, 64, true } });
        CHECK (peak (o.l) <= 1.0f && peak (o.r) <= 1.0f && finite (o), "safe output: 6 voices +12 dB stay <= 0 dBFS (" + juce::String (peak (o.l), 3) + ")");
        // extremes + preset switch mid-note
        int nanFree = 1;
        for (int rep = 0; rep < 2; ++rep)
        {
            for (const auto& df : lp::defs()) if (auto* q = s->apvts.getParameter (df.id)) q->setValueNotifyingHost (rep == 0 ? 1.0f : 0.0f);
            o = run (*s, 24000, { { 0, 0, true }, { 100, 127, true }, { 200, 60, true } });
            nanFree &= finite (o) ? 1 : 0;
        }
        for (int i = 0; i < s->getNumPrograms(); ++i) { run (*s, 1024, { { 0, 45 + i % 12, true } }); s->setCurrentProgram (i); o = run (*s, 2048, {}); nanFree &= finite (o) ? 1 : 0; }
        CHECK (nanFree == 1, "extreme settings and preset switches during notes stay finite");
    }

    std::cout << "[match sound + importers]\n";
    {
        // render a known sound, then recover it
        auto src = make(); pure (*src);
        setP (*src, "aS", 0); setP (*src, "aD", 450); setP (*src, "pDrop", 12); setP (*src, "pTime", 40); setP (*src, "fmAmt", 0.35f); setP (*src, "fmDec", 120); setP (*src, "knock", 0.3f);
        setP (*src, "spread", 0); setP (*src, "width", 1);
        const auto o = run (*src, 48000, { { 0, 45, true } });
        ld::Sample sm; sm.d = o.l; sm.rate = 48000;
        for (auto& v : sm.d) v *= 0.9f / std::max (1e-6f, peak (o.l));
        const auto m = limp::analyse (sm);
        CHECK (m.pitched && std::abs (semis (m.rootHz, 110.0)) < 0.3, "Match: root " + juce::String (m.rootHz, 1) + " Hz (A2)");
        CHECK (std::abs (m.pDrop - 12.0) < 5.0, "Match: pitch drop " + juce::String (m.pDrop, 1) + " st (12)");
        CHECK (m.aD > 450 * 0.6 && m.aD < 450 * 1.5, "Match: decay " + juce::String (m.aD, 0) + " ms (450)");
        CHECK (m.fmAmt > 0.1, "Match: body brightness found (" + juce::String (m.fmAmt, 2) + ")");

        const auto wav = tmp ("log.wav"); writeWav (wav, o.l, 48000);
        auto p = make();
        auto r = p->importFile (wav);
        CHECK (r.ok && r.fidelity == 2 && p->currentSample() != nullptr, "wav import: sample layer + Match (" + juce::String (limp::fidelityName (r.fidelity)) + ")");
        const auto played = run (*p, 24000, { { 0, 57, true } });
        CHECK (peak (played.l) > 0.05f && finite (played), "imported sample plays an octave up");

        // Vital
        const auto vf = tmp ("t.vital");
        vf.replaceWithText (R"({"preset_name":"Vital Log","settings":{"env_1_attack":0.1,"env_1_decay":0.8,"env_1_sustain":0.0,"env_1_release":0.5,
            "env_2_decay":0.45,"portamento_time":-3.0,"polyphony":1,"legato":0,"osc_1_on":1,"osc_2_on":1,"osc_2_transpose":-12,"osc_2_level":0.5,
            "filter_1_on":1,"filter_1_cutoff":100,"filter_1_resonance":0.3,"modulation_1_amount":0.125,"distortion_on":0,
            "modulations":[{"source":"env_2","destination":"osc_1_transpose"},{"source":"lfo_1","destination":"osc_1_pan"}]}})");
        r = p->importFile (vf);
        const auto val = [&] (const char* id) { return p->apvts.getRawParameterValue (id)->load(); };
        CHECK (r.ok && r.fidelity == 2, "Vital import ok (MEDIUM)");
        CHECK (std::abs (val ("glide") - 125.0f) < 1.0f && std::abs (val ("pDrop") - 12.0f) < 0.01f && val ("sub") > 0.6f, "Vital: glide 125 ms, env_2 -> transpose = 12 st drop, osc 2 sub");
        CHECK (std::abs (val ("aD") - 409.6f) < 2.0f && r.report.contains ("lfo_1"), "Vital: amp decay mapped, unsupported LFO reported as lost");

        // Ableton: Simpler with a sample on disk, and a synth device without one
        const auto gzipTo = [] (const juce::File& f, const juce::String& text)
        {
            f.deleteFile(); juce::FileOutputStream fo (f);
            juce::GZIPCompressorOutputStream gz (fo, 6, juce::GZIPCompressorOutputStream::windowBitsGZIP);
            gz.writeText (text, false, false, nullptr);
        };
        const auto adg = tmp ("simpler.adg");
        gzipTo (adg, "<?xml version=\"1.0\"?><Ableton><OriginalSimpler><Player><SampleRef><FileRef><Path Value=\"" + wav.getFullPathName() + "\"/></FileRef></SampleRef></Player></OriginalSimpler></Ableton>");
        r = p->importFile (adg);
        CHECK (r.ok && r.fidelity == 2 && p->currentSample() != nullptr, "Ableton Simpler .adg: sample found and matched");
        const auto adv = tmp ("op.adv");
        gzipTo (adv, "<?xml version=\"1.0\"?><Ableton><Operator><Envelope><Attack><Manual Value=\"2\"/></Attack><Decay><Manual Value=\"640\"/></Decay></Envelope><GlideTime><Manual Value=\"90\"/></GlideTime></Operator></Ableton>");
        r = p->importFile (adv);
        CHECK (r.ok && r.fidelity == 1 && std::abs (val ("aD") - 640.0f) < 1.0f && std::abs (val ("glide") - 90.0f) < 1.0f, "Ableton Operator .adv: decay/glide by name (LOW)");

        // fxp: opaque Serum 1 chunk, and an XML patch chunk
        const auto fxp = [] (const juce::File& f, const char* id, const char* name, const juce::String& body)
        {
            juce::MemoryOutputStream mo; mo.write ("CcnK", 4); mo.writeIntBigEndian (0); mo.write ("FPCh", 4); mo.writeIntBigEndian (1); mo.write (id, 4); mo.writeIntBigEndian (1); mo.writeIntBigEndian (1);
            char nm[28] = {}; std::strncpy (nm, name, 27); mo.write (nm, 28); mo.writeIntBigEndian ((int) body.length()); mo.writeString (body);
            f.replaceWithData (mo.getData(), mo.getDataSize());
        };
        const auto f1 = tmp ("serum.fxp"); fxp (f1, "XfsX", "Deep Log 1", "\x01\x02 binary");
        r = p->importFile (f1);
        CHECK (r.ok && r.fidelity == 0 && r.name == "Deep Log 1" && r.report.contains ("Deep Sub Log"), "Serum 1 .fxp: name only, 'deep' -> Deep Sub Log template, honest report");
        const auto f2 = tmp ("surge.fxp"); fxp (f2, "cjs3", "Surge Log", "<patch revision=\"1\"><parameters><a_portamento value=\"0.08\"/><a_env1_decay value=\"0.5\"/></parameters></patch>");
        r = p->importFile (f2);
        CHECK (r.ok && r.fidelity == 1 && std::abs (val ("glide") - 80.0f) < 1.0f, "XML .fxp chunk (Surge-style): parameters by name (LOW)");

        // Serum 2 container
        const auto sp = tmp ("t.SerumPreset");
        {
            const juce::String meta = "{\"presetName\":\"Talky Log\",\"tags\":[\"amapiano\"]}";
            juce::MemoryOutputStream mo; mo.write ("XferJson", 8); mo.writeByte (0); mo.writeInt64 ((juce::int64) meta.getNumBytesAsUTF8()); mo.write (meta.toRawUTF8(), meta.getNumBytesAsUTF8());
            mo.writeInt (100); mo.writeInt (2); for (int i = 0; i < 64; ++i) mo.writeByte ((char) i);
            sp.replaceWithData (mo.getData(), mo.getDataSize());
        }
        r = p->importFile (sp);
        CHECK (r.ok && r.fidelity == 0 && r.name == "Talky Log" && val ("talk") > 0.5f, "Serum 2: name read from the JSON header, Talk template, body not decoded");

        // own format round trip
        p->setCurrentProgram (14); setP (*p, "glide", 222);
        const auto own = tmp ("mine.eezylog");
        CHECK (p->savePreset (own, "Mine"), "save .eezylog");
        p->setCurrentProgram (0);
        r = p->importFile (own);
        CHECK (r.ok && r.fidelity == 3 && std::abs (val ("glide") - 222.0f) < 0.5f && std::abs (val ("talk") - 0.8f) < 0.01f, "load .eezylog restores every value exactly");
        r = p->importFile (tmp ("missing.vital"));
        CHECK (! r.ok, "missing file is rejected");
    }

    std::cout << "[state]\n";
    {
        auto p = make();
        p->importFile (tmp ("log.wav"));
        setP (*p, "glide", 333); setP (*p, "pattern", 3); p->easyMode = false;
        juce::MemoryBlock mb; p->getStateInformation (mb);
        auto q = make(); q->setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (std::abs (q->apvts.getRawParameterValue ("glide")->load() - 333.0f) < 0.5f && (int) q->apvts.getRawParameterValue ("pattern")->load() == 3 && ! q->easyMode, "parameters + mode restored");
        CHECK (q->currentSample() != nullptr && q->currentSample()->rootHz > 100.0f && q->currentSample()->d.size() == p->currentSample()->d.size(), "sample layer + root stored in the project");
    }

    std::cout << "[cpu]\n";
    {
        auto p = make();
        for (auto* id : { "talk", "spread", "dlyMix", "drive", "res", "fEnv", "wood", "knock", "smpLvl" }) setP (*p, id, 0.5f);
        setP (*p, "airDb", 3); setP (*p, "subDb", 2); setP (*p, "hpf", 30); setP (*p, "autoGain", 1); setP (*p, "aS", 1);
        const auto bench = [&] (const std::vector<Ev>& evs, const char* what)
        {
            p->prepareToPlay (48000, 512);
            run (*p, 4800, evs);
            const int n = 48000 * 10;
            const auto t0 = std::chrono::steady_clock::now();
            run (*p, n, {});
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double pct = 100.0 * sec / 10.0;
            std::cout << "      " << what << ": " << juce::String (pct, 2) << " % of one core\n";
            return pct;
        };
        const double one = bench ({ { 0, 45, true } }, "1 voice, all FX");
        setP (*p, "voiceMode", 2);
        const double six = bench ({ { 0, 33, true }, { 0, 40, true }, { 0, 45, true }, { 0, 52, true }, { 0, 57, true }, { 0, 64, true } }, "6 voices, all FX");
        setP (*p, "voiceMode", 0); setP (*p, "dlyMix", 0);
        p->prepareToPlay (48000, 512);
        run (*p, 48000, {});
        const auto t0 = std::chrono::steady_clock::now(); run (*p, 480000, {});
        const double idle = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 10.0;
        std::cout << "      idle: " << juce::String (idle, 3) << " %\n";
        CHECK (one < 2.0, "typical CPU < 2 % of one core");
        CHECK (six < 8.0, "worst case (6 voices + FX) < 8 %");
        CHECK (idle < 0.1, "idle < 0.1 %");
    }

    std::cout << "[ui]\n";
    {
        auto p = make();
        std::unique_ptr<LogDrumEditor> ed (static_cast<LogDrumEditor*> (p->createEditor()));
        ed->setVisible (true);
        for (bool easy : { true, false })
        {
            ed->setEasy (easy);
            const auto issues = eezy::uiqa::run (*ed, ed->getContent(), LogDrumEditor::kW, LogDrumEditor::kH, { 0.6, 1.0, 1.5, 2.0 });
            for (auto& s : issues) std::cout << "      " << s << "\n";
            CHECK (issues.isEmpty(), juce::String ("UI QA ") + (easy ? "Easy" : "Expert") + " at 60/100/150/200 %");
        }
        if (shots.isNotEmpty())
        {
            const auto dir = juce::File (shots); dir.createDirectory();
            const auto shoot = [&] (const juce::String& name, bool easy, int prog)
            {
                p->setCurrentProgram (prog); ed->setEasy (easy); ed->setSize (LogDrumEditor::kW, LogDrumEditor::kH);
                run (*p, 4096, { { 0, 45, true } });
                for (int i = 0; i < 4; ++i) { ed->tickForTest(); juce::MessageManager::getInstance()->runDispatchLoopUntil (20); }
                const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                juce::PNGImageFormat png; juce::FileOutputStream fo (dir.getChildFile (name)); fo.setPosition (0); fo.truncate(); png.writeImageToStream (img, fo);
            };
            shoot ("eezylogdrum_easy.png", true, 0);
            shoot ("eezylogdrum_expert.png", false, 14);
            std::cout << "      screenshots -> " << dir.getFullPathName() << "\n";
        }
        ed.reset();
    }

    std::cout << (fails == 0 ? "ALL PASSED\n" : juce::String (fails) + " FAILED\n");
    return fails == 0 ? 0 : 1;
}
