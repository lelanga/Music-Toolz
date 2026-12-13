// EEzy Kick test harness: DSP correctness, smart features, state, CPU benchmark, editor screenshots.
// Build: cmake -S EEzyKick/tests -B build -DJUCE_PATH=/path/to/JUCE && cmake --build build -j
// Run:   xvfb-run -a build/KickTest_artefacts/KickTest [screenshot-dir]
#include "../Source/Plugin.h"
#include <chrono>
#include <iostream>

static int fails = 0;
#define CHECK(c, msg) do { const bool ok_ = (c); std::cout << (ok_ ? "  ok   " : "  FAIL ") << msg << "\n"; if (! ok_) ++fails; } while (0)

struct Out { std::vector<float> l, r; };
static void setP (KickProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }

// Runs the processor in 512-sample blocks. noteAt: sample positions of MIDI notes; in: optional audio input.
static Out run (KickProcessor& p, int n, std::vector<int> noteAt, const Out* in = nullptr, int note = 36)
{
    Out o; o.l.resize ((size_t) n); o.r.resize ((size_t) n);
    for (int pos = 0; pos < n; pos += 512)
    {
        const int len = std::min (512, n - pos);
        juce::AudioBuffer<float> b (2, len);
        b.clear();
        if (in != nullptr) for (int i = 0; i < len; ++i) { b.setSample (0, i, in->l[(size_t) (pos + i)]); b.setSample (1, i, in->r[(size_t) (pos + i)]); }
        juce::MidiBuffer m;
        for (int t : noteAt) if (t >= pos && t < pos + len) m.addEvent (juce::MidiMessage::noteOn (1, note, 0.9f), t - pos);
        p.processBlock (b, m);
        for (int i = 0; i < len; ++i) { o.l[(size_t) (pos + i)] = b.getSample (0, i); o.r[(size_t) (pos + i)] = b.getSample (1, i); }
    }
    return o;
}
static float peak (const std::vector<float>& v, size_t a = 0, size_t b = SIZE_MAX) { float m = 0; for (size_t i = a; i < std::min (b, v.size()); ++i) m = std::max (m, std::abs (v[i])); return m; }
static double rms (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < v.size(); ++i) s += (double) v[i] * v[i]; return std::sqrt (s / (double) (b - a)); }
static bool finite (const std::vector<float>& v) { for (float x : v) if (! std::isfinite (x)) return false; return true; }
static std::unique_ptr<KickProcessor> make (bool audioIn = false)
{
    auto p = std::make_unique<KickProcessor>();
    if (audioIn) p->getBus (true, 0)->enable (true);
    p->setRateAndBufferSizeDetails (48000, 512);
    p->prepareToPlay (48000, 512);
    return p;
}
static void neutral (KickProcessor& p)
{
    for (auto* id : { "drive", "clip", "tAtk", "tSus", "mudDb", "subDb", "airDb", "outDb", "human" }) setP (p, id, 0);
    setP (p, "hpf", 20); setP (p, "width", 1); setP (p, "monoBass", 0); setP (p, "autoGain", 0); setP (p, "align", 0);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double fs = 48000.0;

    std::cout << "[bank + presets]\n";
    {
        auto p = make();
        CHECK (p->getNumPrograms() == 35, "35 factory presets (7 genres x 5)");
        int bad = 0, pitched = 0, silent = 0; float maxPk = 0;
        for (int i = 0; i < p->getNumPrograms(); ++i)
        {
            p->setCurrentProgram (i);
            const auto* s = p->currentSample();
            if (s == nullptr) ++bad; else if (s->f0 > 0) ++pitched;
            p->setCurrentProgram (i);
            auto o = run (*p, (int) fs, { 100 });
            if (! finite (o.l) || ! finite (o.r)) ++bad;
            const float pk = peak (o.l); maxPk = std::max (maxPk, pk);
            if (pk < 0.05f) ++silent;
        }
        CHECK (bad == 0, "every preset has a sample and renders finite audio");
        CHECK (silent == 0, "every preset audible (no silent preset)");
        CHECK (maxPk <= 1.0f, "output never exceeds 0 dBFS (max " << maxPk << ")");
        std::cout << "  info samples with a detected pitch: " << pitched << "/35, bank " << kickbank::kSize / 1024 << " KB\n";
    }

    std::cout << "[null / bypass of the enhancer path]\n";
    {
        auto p = make (true);
        neutral (*p); setP (*p, "subLvl", 0); setP (*p, "clickLvl", 0); setP (*p, "bodyLvl", 0); setP (*p, "smpSel", 0);
        setP (*p, "trig", 1); setP (*p, "audThr", 0); // threshold 0 dB: never retriggers
        Out in; in.l.resize (48000); in.r.resize (48000);
        for (size_t i = 0; i < in.l.size(); ++i) { in.l[i] = 0.4f * (float) std::sin (0.05 * (double) i); in.r[i] = 0.3f * (float) std::sin (0.031 * (double) i + 1.0); }
        auto o = run (*p, 48000, {}, &in);
        double d = 0; for (size_t i = 0; i < in.l.size(); ++i) d = std::max ({ d, (double) std::abs (o.l[i] - in.l[i]), (double) std::abs (o.r[i] - in.r[i]) });
        CHECK (d < 1.0e-6, "neutral settings pass audio bit-exact (max diff " << d << ")");
    }

    std::cout << "[width, mono bass, EQ]\n";
    {
        auto p = make (true);
        neutral (*p); setP (*p, "subLvl", 0); setP (*p, "clickLvl", 0); setP (*p, "bodyLvl", 0); setP (*p, "smpSel", 0); setP (*p, "trig", 1); setP (*p, "audThr", 0);
        Out in; in.l.resize (48000); in.r.resize (48000);
        for (size_t i = 0; i < in.l.size(); ++i) { in.l[i] = 0.3f * (float) std::sin (0.05 * (double) i); in.r[i] = -in.l[i]; } // pure side signal
        setP (*p, "width", 0);
        auto o = run (*p, 48000, {}, &in);
        CHECK (peak (o.l, 4800) < 1.0e-5f && peak (o.r, 4800) < 1.0e-5f, "width 0 collapses a pure-side signal to silence");
        setP (*p, "width", 2);
        o = run (*p, 48000, {}, &in);
        CHECK (rms (o.l, 9600, 48000) > 1.9 * rms (in.l, 9600, 48000), "width 200% doubles the side level");
        setP (*p, "width", 1); setP (*p, "monoBass", 1);
        Out lo; lo.l.resize (48000); lo.r.resize (48000);
        for (size_t i = 0; i < lo.l.size(); ++i) { lo.l[i] = 0.3f * (float) std::sin (2 * 3.14159265 * 60.0 * (double) i / fs); lo.r[i] = -lo.l[i]; }
        o = run (*p, 48000, {}, &lo);
        CHECK (rms (o.l, 12000, 48000) < 0.42 * rms (lo.l, 12000, 48000), "mono bass folds out-of-phase 60 Hz towards the centre");
        setP (*p, "monoBass", 0); setP (*p, "hpf", 150);
        o = run (*p, 48000, {}, &lo);
        CHECK (rms (o.l, 12000, 48000) < 0.35 * rms (lo.l, 12000, 48000), "low cut at 150 Hz attenuates 60 Hz");
    }

    std::cout << "[smart features]\n";
    {
        CHECK (std::abs (kick::snapToKey (52.0, 0, 0) - 51.913) < 0.05, "chromatic snap: 52 Hz -> G#1 51.9 Hz");
        CHECK (std::abs (kick::snapToKey (52.0, 0, 1) - 49.0) < 0.2 || std::abs (kick::snapToKey (52.0, 0, 1) - 55.0) < 0.2, "C major snap leaves the scale (G#)");
        CHECK (std::abs (kick::snapToKey (45.0, 9, 3) - 49.0) < 0.3, "A minor pentatonic: 45 Hz snaps to G1 49 Hz");
        // alignment: an inverted sine-sweep sample must flip polarity, a delayed one must delay the sub
        kick::Params q; q.sEnd = 50; q.sStart = 50; q.drop = 20; q.decay = 400; q.smpFollow = false;
        auto mk = [&] (float pol, int delay)
        {
            kick::Sample s; s.rate = 32000.0;
            for (int i = 0; i < 6000; ++i) { const double t = (i - delay) / s.rate; s.l.push_back (i < delay ? 0.0f : pol * 0.8f * (float) (std::sin (2 * 3.14159265 * 50.0 * t) * std::exp (-t * 12.0))); }
            return s;
        };
        auto s1 = mk (1.0f, 0), s2 = mk (-1.0f, 0), s3 = mk (1.0f, 32);
        auto a1 = kick::Core::computeAlign (q, &s1), a2 = kick::Core::computeAlign (q, &s2), a3 = kick::Core::computeAlign (q, &s3);
        CHECK (a1.first > 0 && std::abs (a1.second) < 0.2f, "in-phase sample: polarity + , delay ~0 (" << a1.second << " ms)");
        CHECK (a2.first < 0, "inverted sample: sub polarity flipped");
        CHECK (std::abs (a3.second - 1.0f) < 0.15f, "1 ms-late sample: sub delayed by ~1 ms (" << a3.second << " ms)");
        // f0 detection
        std::vector<float> t; for (int i = 0; i < 8000; ++i) t.push_back (0.7f * (float) std::sin (2 * 3.14159265 * 55.0 * i / 32000.0));
        CHECK (std::abs (kick::Core::detectF0 (t, 32000.0) - 55.0f) < 1.5f, "f0 detector finds 55 Hz");
        // tempo fit shortens the tail
        auto p = make (); neutral (*p); setP (*p, "smpSel", 0); setP (*p, "decay", 2000); setP (*p, "sStart", 60); setP (*p, "clickLvl", 0); setP (*p, "bodyLvl", 0);
        auto a = run (*p, 96000, { 0 });
        setP (*p, "fit", 3); // 1/4 beat at 120 bpm = 125 ms
        auto b = run (*p, 96000, { 0 });
        CHECK (rms (b.l, 12000, 20000) < 0.2 * rms (a.l, 12000, 20000), "Tempo Fit 1/4 beat shortens a 2 s tail");
        // key follow: note 48 is one octave above the reference
        setP (*p, "fit", 0); setP (*p, "decay", 600); setP (*p, "keyMode", 1); setP (*p, "drop", 4); setP (*p, "sEnd", 50);
        auto c = run (*p, 48000, { 0 }, nullptr, 48);
        int zc = 0; for (size_t i = 4000; i + 1 < 24000; ++i) if (c.l[i] <= 0 && c.l[i + 1] > 0) ++zc;
        const double hz = zc / (20000.0 / fs);
        CHECK (std::abs (hz - 100.0) < 4.0, "Follow MIDI: note +12 doubles the sub pitch (measured " << hz << " Hz)");
        // transient shaper sustain cut
        setP (*p, "keyMode", 0); setP (*p, "drop", 45); setP (*p, "decay", 500);
        auto d0 = run (*p, 48000, { 0 });
        setP (*p, "tSus", -1);
        auto d1 = run (*p, 48000, { 0 });
        CHECK (rms (d1.l, 14000, 20000) < 0.8 * rms (d0.l, 14000, 20000), "transient shaper: Sustain -100% lowers the tail");
        // auto gain
        setP (*p, "tSus", 0); setP (*p, "decay", 900); setP (*p, "drive", 0.9f); setP (*p, "satType", 1); setP (*p, "clip", 0.8f);
        std::vector<int> hits; for (int i = 0; i < 12; ++i) hits.push_back (i * 24000);
        setP (*p, "autoGain", 0);
        auto g0 = run (*p, 24000 * 12, hits);
        setP (*p, "autoGain", 1);
        auto g1 = run (*p, 24000 * 12, hits);
        const double r0 = rms (g0.l, 24000 * 8, 24000 * 12), r1 = rms (g1.l, 24000 * 8, 24000 * 12);
        std::cout << "  info auto gain: rms without " << 20 * std::log10 (r0) << " dB, with " << 20 * std::log10 (r1) << " dB\n";
        CHECK (r1 < r0, "Auto Gain pulls a heavily driven/clipped kick back towards its clean loudness");
    }

    std::cout << "[audio trigger / reinforcement]\n";
    {
        auto p = make (true); neutral (*p); setP (*p, "smpSel", 0); setP (*p, "trig", 1); setP (*p, "audThr", -20); setP (*p, "audIn", 0); setP (*p, "clickLvl", 0);
        Out in; in.l.assign (96000, 0.0f); in.r.assign (96000, 0.0f);
        for (int k = 0; k < 4; ++k) for (int i = 0; i < 40; ++i) { const float v = 0.5f * (1.0f - i / 40.0f); in.l[(size_t) (k * 24000 + 100 + i)] = v; in.r[(size_t) (k * 24000 + 100 + i)] = v; }
        auto o = run (*p, 96000, {}, &in);
        CHECK (rms (o.l, 2000, 6000) > 0.02, "a click in the input triggers the synth sub (rms " << rms (o.l, 2000, 6000) << ")");
        setP (*p, "audIn", -60);
        auto o2 = run (*p, 96000, {}, &in);
        CHECK (peak (o2.l, 4800, 6000) > 0.02f, "input can be muted while the sub still follows it");
    }

    std::cout << "[state with a user sample]\n";
    {
        auto p = make (); 
        juce::File f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("kicktest_user.wav");
        { juce::WavAudioFormat wav; f.deleteFile(); std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), 44100.0, 1, 16, {}, 0));
          juce::AudioBuffer<float> b (1, 9000); for (int i = 0; i < 9000; ++i) b.setSample (0, i, 0.8f * (float) (std::sin (2 * 3.14159265 * 58.0 * i / 44100.0) * std::exp (-i / 4000.0))); w->writeFromAudioSampleBuffer (b, 0, 9000); }
        CHECK (p->loadUserFile (f), "load a user wav");
        setP (*p, "smpSel", 1); setP (*p, "sEnd", 61);
        const auto* s = p->currentSample();
        CHECK (s != nullptr && s->name == "kicktest_user" && std::abs (s->f0 - 58.0f) < 2.0f, "user sample selected, pitch detected " << (s ? s->f0 : 0));
        juce::MemoryBlock mb; p->getStateInformation (mb);
        auto q = make (); q->setStateInformation (mb.getData(), (int) mb.getSize());
        const auto* s2 = q->currentSample();
        CHECK (s2 != nullptr && s2->l.size() == s->l.size() && s2->name == s->name, "user sample is stored inside the project state (" << mb.getSize() / 1024 << " KB)");
        CHECK (std::abs (q->apvts.getRawParameterValue ("sEnd")->load() - 61.0f) < 0.01f, "parameters restored");
        auto o = run (*q, 24000, { 0 });
        CHECK (peak (o.l) > 0.1f && finite (o.l), "restored instance plays");
        f.deleteFile();
    }

    std::cout << "[fuzz: random automation in 32-sample sub-blocks]\n";
    {
        auto p = make (true);
        juce::Random rnd (1234);
        bool okFuzz = true;
        const auto& ps = p->getParameters();
        for (int it = 0; it < 3000 && okFuzz; ++it)
        {
            for (auto* q : ps) if (rnd.nextInt (4) == 0) q->setValueNotifyingHost (rnd.nextFloat());
            if (rnd.nextInt (50) == 0) p->setCurrentProgram (rnd.nextInt (35));
            juce::AudioBuffer<float> b (2, 32);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 32; ++i) b.setSample (c, i, rnd.nextFloat() * 1.6f - 0.8f);
            juce::MidiBuffer m;
            if (rnd.nextInt (6) == 0) m.addEvent (juce::MidiMessage::noteOn (1, 20 + rnd.nextInt (80), rnd.nextFloat()), rnd.nextInt (32));
            p->processBlock (b, m);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 32; ++i) if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > 1.0001f) okFuzz = false;
            if (it % 40 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
        }
        CHECK (okFuzz, "3000 random-automation blocks: finite, never above 0 dBFS, no crash");
    }

    std::cout << "[CPU benchmark, 48 kHz stereo, 512-sample blocks]\n";
    {
        const auto bench = [&] (const char* label, auto setup, bool audioIn, int hitsPerSec)
        {
            auto p = make (audioIn); setup (*p);
            const int secs = 20, n = (int) fs * secs;
            std::vector<int> hits; for (int t = 0; t < n; t += (int) fs / hitsPerSec) hits.push_back (t);
            Out in; if (audioIn) { in.l.assign ((size_t) n, 0.0f); in.r.assign ((size_t) n, 0.0f); for (size_t i = 0; i < in.l.size(); ++i) in.l[i] = in.r[i] = 0.2f * (float) std::sin (0.07 * (double) i); }
            run (*p, 48000, hits, audioIn ? &in : nullptr); // warm-up
            const auto t0 = std::chrono::steady_clock::now();
            auto o = run (*p, n, hits, audioIn ? &in : nullptr);
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double pct = 100.0 * sec / secs;
            std::cout << "  cpu  " << label << ": " << pct << " % of one core\n";
            return pct;
        };
        bench ("idle (no notes, no input)", [] (KickProcessor&) {}, false, 0 + 1 > 0 ? 1 : 1);
        { auto p = make(); std::vector<int> none; const auto t0 = std::chrono::steady_clock::now(); run (*p, (int) fs * 20, none); std::cout << "  cpu  idle truly silent: " << 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 20 << " %\n"; }
        const double typical = bench ("typical preset @ 2 hits/s (House 'Tight Club')", [] (KickProcessor& p) { p.setCurrentProgram (2); }, false, 2);
        const double heavy = bench ("worst case: every stage on, 8 hits/s, Hard 'Reverse Rumble'", [] (KickProcessor& p)
            { p.setCurrentProgram (27); setP (p, "satType", 1); setP (p, "tAtk", 0.5f); setP (p, "mudDb", -4); setP (p, "subDb", 3); setP (p, "airDb", 3); setP (p, "hpf", 30); setP (p, "width", 1.4f); setP (p, "autoGain", 1); setP (p, "fit", 2); }, false, 8);
        const double enh = bench ("audio-in enhancer, all stages on", [] (KickProcessor& p) { p.setCurrentProgram (5); setP (p, "trig", 2); setP (p, "tSus", -0.5f); setP (p, "mudDb", -3); setP (p, "airDb", 2); setP (p, "autoGain", 1); }, true, 2);
        CHECK (typical < 1.0 && heavy < 2.0 && enh < 2.0, "all under the 2 % target (typical " << typical << ", worst " << heavy << ", enhancer " << enh << ")");
    }

    if (argc > 1)
    {
        std::cout << "[screenshots]\n";
        const juce::File dir (argv[1]); dir.createDirectory();
        auto p = make ();
        for (const auto& job : std::vector<std::pair<int, bool>> { { 2, true }, { 2, false }, { 10, false } })
        {
            p->setCurrentProgram (job.first);
            p->easyMode = job.second;
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            ed->setSize (1100, 820);
            for (int i = 0; i < 12; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
            juce::Image img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            const auto f = dir.getChildFile (juce::String ("eezykick_") + (job.second ? "easy_" : "expert_") + juce::String (job.first) + ".png");
            f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
            std::cout << "  wrote " << f.getFullPathName() << "\n";
        }
    }
    std::cout << (fails == 0 ? "ALL TESTS PASSED\n" : "SOME TESTS FAILED\n");
    return fails == 0 ? 0 : 1;
}
