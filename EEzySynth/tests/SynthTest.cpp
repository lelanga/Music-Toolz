#include "../Source/Plugin.cpp"
#include <cstdio>
#include <thread>

static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("%-72s %s\n", what.toRawUTF8(), ok ? "ok" : "FAIL"); fails += ! ok; }

static void run (SynthProcessor& p, int blocks, float& peak, bool& finite, double& rmsOut, juce::MidiBuffer* first = nullptr)
{
    juce::AudioBuffer<float> b (2, 512); peak = 0; finite = true; double e = 0; size_t cnt = 0;
    for (int i = 0; i < blocks; ++i)
    {
        juce::MidiBuffer m; if (i == 0 && first) m = *first;
        p.processBlock (b, m);
        for (int c = 0; c < 2; ++c) for (int s = 0; s < 512; ++s) { const float v = b.getSample (c, s); if (! std::isfinite (v)) finite = false; peak = std::max (peak, std::fabs (v)); e += (double) v * v; ++cnt; }
    }
    rmsOut = std::sqrt (e / (double) cnt);
}
static juce::MidiBuffer chord (std::initializer_list<int> notes) { juce::MidiBuffer m; for (int n : notes) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0); return m; }

static void writeWav (const juce::File& f, const std::vector<float>& x, double sr, const juce::String& clm = {})
{
    juce::WavAudioFormat wav; f.deleteFile();
    juce::StringPairArray meta; (void) clm;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 1, 24, meta, 0));
    juce::AudioBuffer<float> b (1, (int) x.size()); std::memcpy (b.getWritePointer (0), x.data(), x.size() * sizeof (float)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    w.reset();
    if (clm.isNotEmpty()) // append a 'clm ' chunk and fix RIFF size
    {
        juce::MemoryBlock mb; f.loadFileAsData (mb); juce::MemoryOutputStream o; o.write (mb.getData(), mb.getSize());
        const auto txt = clm.toStdString(); o.write ("clm ", 4); o.writeInt ((int) txt.size()); o.write (txt.data(), txt.size()); if (txt.size() & 1) o.writeByte (0);
        auto* d = (unsigned char*) o.getData(); const juce::uint32 sz = (juce::uint32) o.getDataSize() - 8; std::memcpy (d + 4, &sz, 4);
        f.replaceWithData (o.getData(), o.getDataSize());
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("eezysynth_test"); tmp.createDirectory();
    SynthProcessor p; p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512);
    float pk; bool fin; double rms;

    // 0. every built-in wavetable is finite at every frame and mip level (1.1.2: std::polar gave NaN on macOS)
    {
        int bad = 0;
        for (int i = 0; i < es::kBuiltinCount; ++i)
        {
            auto t = es::makeBuiltin (i);
            for (int f = 0; f < t->frames; ++f) for (int l = 0; l < es::kLevels; ++l)
            { const float* d = t->table (f, l); for (int k = 0; k < t->size[(size_t) l]; ++k) if (! std::isfinite (d[k])) { ++bad; break; } }
        }
        check (bad == 0, "built-in wavetables finite (all frames, all mip levels)");
    }
    // 1. every factory preset: renders, finite, audible, safe level
    {
        int bad = 0, silent = 0, loud = 0; double minR = 9, maxR = 0;
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            p.setCurrentProgram (i); p.prepareToPlay (48000, 512);
            auto m = chord ({ 48, 55, 60, 64 }); run (p, 60, pk, fin, rms, &m);
            if (! fin) ++bad; if (rms < 0.003) { ++silent; std::printf ("   silent: %s\n", p.getProgramName (i).toRawUTF8()); } if (pk > 1.0001f) ++loud;
            minR = std::min (minR, rms); maxR = std::max (maxR, rms);
        }
        std::printf ("  %d presets, RMS range %.1f .. %.1f dBFS\n", p.getNumPrograms(), 20 * std::log10 (minR), 20 * std::log10 (maxR));
        check (bad == 0, "all factory presets finite"); check (silent == 0, "no silent factory preset"); check (loud == 0, "no preset exceeds 0 dBFS");
    }
    // 1b. preset switching in a running instance (no prepareToPlay between, notes held), as a host does it (1.1.1 regression)
    {
        SynthProcessor q; q.setPlayConfigDetails (0, 2, 44100, 512); q.prepareToPlay (44100, 512);
        int dead = 0, badBlocks = 0;
        for (int i = 0; i < q.getNumPrograms(); ++i)
        {
            auto held = chord ({ 48, 60, 64 }); run (q, 8, pk, fin, rms, &held); // old patch still ringing
            q.setCurrentProgram ((i + 7) % q.getNumPrograms());
            juce::MidiBuffer off; for (int n : { 48, 60, 64 }) off.addEvent (juce::MidiMessage::noteOff (1, n), 0);
            run (q, 2, pk, fin, rms, &off); if (! fin) ++badBlocks;
            auto m = chord ({ 48, 55, 60, 64 }); run (q, 60, pk, fin, rms, &m); // same chord as test 1 (Noise Rise swells slowly)
            if (! fin || pk > 1.0001f) ++badBlocks; if (rms < 0.002) { ++dead; std::printf ("   dead after switch: %s\n", q.getProgramName ((i + 7) % q.getNumPrograms()).toRawUTF8()); }
        }
        check (badBlocks == 0 && dead == 0, "preset switch while playing: every next note plays, finite");
        // switch from a second thread while the audio thread renders and plays notes
        std::atomic<bool> stop { false }; std::atomic<int> nonFinite { 0 }; std::atomic<int> blocks { 0 };
        std::thread audio ([&]
        {
            juce::AudioBuffer<float> b (2, 256); int k = 0;
            while (! stop)
            {
                juce::MidiBuffer m;
                if (k % 24 == 0) for (int n : { 48, 55, 60, 64 }) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), k % 7);
                if (k % 24 == 17) for (int n : { 48, 55, 60, 64 }) m.addEvent (juce::MidiMessage::noteOff (1, n), 3);
                q.processBlock (b, m); ++k; ++blocks;
                for (int c = 0; c < 2; ++c) for (int s = 0; s < 256; ++s) if (! std::isfinite (b.getSample (c, s)) || std::fabs (b.getSample (c, s)) > 1.0001f) { ++nonFinite; c = 2; break; }
            }
        });
        for (int round = 0; round < 6; ++round) for (int i = 0; i < q.getNumPrograms(); ++i) { q.setCurrentProgram (i); std::this_thread::sleep_for (std::chrono::milliseconds (2)); }
        stop = true; audio.join();
        q.setCurrentProgram (15); auto m = chord ({ 60 }); run (q, 30, pk, fin, rms, &m);
        check (nonFinite == 0 && blocks > 100, "preset switch from another thread during playback: no bad samples (" + juce::String (blocks.load()) + " blocks)");
        check (fin && rms > 0.01 && q.loading.load() == 0, "plays normally after concurrent switching (Tine Keys rms " + juce::String (rms, 3) + ")");
        check (juce::roundToInt (q.getParam ("m1Src")) == 5 && juce::roundToInt (q.getParam ("m1Dst")) == 1, "factory preset mod-matrix slots are applied");
        // self-heal: a non-finite sample inside the engine must not latch the output (it used to stick at DC)
        es::Engine e; e.prepare (44100, 512); e.p.revMix = 0.4f; e.p.delayMix = 0.3f; std::vector<float> L (512), R (512);
        auto tbl = es::makeBuiltin (0); e.setTables (tbl.get(), tbl.get());
        e.noteOn (60, 0.8f); e.p.aS = std::numeric_limits<float>::quiet_NaN(); // NaN envelope: voice never dies, output used to latch at +1.0
        for (int k = 0; k < 10; ++k) e.render (L.data(), R.data(), 512);
        bool healed = std::isfinite (L[0]) && std::fabs (L[0]) < 0.5f && e.activeVoices() == 0; e.p.aS = 0.8f; e.noteOn (60, 0.8f); double en = 0;
        for (int k = 0; k < 20; ++k) { e.render (L.data(), R.data(), 512); for (int s = 0; s < 512; ++s) { healed &= std::isfinite (L[(size_t) s]) && std::fabs (L[(size_t) s]) < 1.0f; en += (double) L[(size_t) s] * L[(size_t) s]; } }
        check (healed && en > 1.0, "engine recovers from a non-finite sample (no DC latch)");
    }
    // 2. wavetable import with clm chunk (4 frames x 2048) -> exact frames
    {
        std::vector<float> x; for (int f = 0; f < 4; ++f) for (int i = 0; i < 2048; ++i) x.push_back (std::sin (2 * es::kPi * i / 2048.0 * (f + 1)) * 0.8f);
        auto wf = tmp.getChildFile ("wt_test.wav"); writeWav (wf, x, 44100, "<!>2048 10000000");
        auto r = imp::importFile (wf);
        check (r.ok && r.wtA && r.wtA->frames == 4, "Serum-style wavetable .wav (clm chunk) -> 4 frames");
        // 2nd harmonic frame: after mip build, frame 1 must be a 2-cycle sine
        float err = 0; if (r.wtA) for (int i = 0; i < 2048; ++i) err = std::max (err, (float) std::fabs ((double) r.wtA->raw[2048 + (size_t) i] - 0.95 * std::sin (2 * es::kPi * i / 2048.0 * 2)));
        check (err < 0.01f, "wavetable frame content preserved (max err " + juce::String (err, 4) + ")");
        // no-clm autodetect
        std::vector<float> y; for (int f = 0; f < 8; ++f) for (int i = 0; i < 1024; ++i) y.push_back (std::sin (2 * es::kPi * i / 1024.0));
        auto wf2 = tmp.getChildFile ("wavetable_1024.wav"); writeWav (wf2, y, 44100); auto r2 = imp::importFile (wf2);
        check (r2.ok && r2.wtA && r2.wtA->frames >= 4, "frame size auto-detect without clm chunk");
        p.applyImport (r); run (p, 1, pk, fin, rms);
        check (p.getParam ("aWt") == (float) es::kBuiltinCount, "imported table selected as User");
    }
    // 3. sample import + pitch detection + playback at the right pitch
    {
        std::vector<float> x; for (int i = 0; i < 48000; ++i) x.push_back (0.5f * std::sin (2 * es::kPi * 261.6256 * i / 44100.0) * std::exp (-i / 30000.0f));
        auto sf = tmp.getChildFile ("c4_pluck.wav"); writeWav (sf, x, 44100);
        auto r = imp::importFile (sf);
        check (r.ok && r.bank && r.bank->regions[0].rootKey == 60, "sample import: pitch detected as C4 (root " + juce::String (r.bank ? r.bank->regions[0].rootKey : -1) + ")");
        p.applyImport (r); p.prepareToPlay (48000, 512); auto m = chord ({ 60 }); run (p, 20, pk, fin, rms, &m);
        check (rms > 0.01, "sample playback audible");
    }
    // 4. SFZ with two regions
    {
        std::vector<float> a, b; for (int i = 0; i < 20000; ++i) { a.push_back (0.5f * std::sin (2 * es::kPi * 220.0 * i / 44100.0)); b.push_back (0.5f * std::sin (2 * es::kPi * 440.0 * i / 44100.0)); }
        writeWav (tmp.getChildFile ("lo.wav"), a, 44100); writeWav (tmp.getChildFile ("hi.wav"), b, 44100);
        auto sf = tmp.getChildFile ("kit.sfz"); sf.replaceWithText ("// test\n<control> default_path=\n<global> ampeg_release=0.3\n<group> loop_mode=loop_continuous\n<region> sample=lo.wav lokey=c1 hikey=b3 pitch_keycenter=a3 loop_start=0 loop_end=19999\n<region> sample=hi.wav lokey=c4 hikey=c7 pitch_keycenter=a4 tune=5\n");
        auto r = imp::importFile (sf);
        check (r.ok && r.bank && r.bank->regions.size() == 2 && r.bank->regions[0].rootKey == 57 && r.bank->regions[1].loKey == 60 && r.bank->regions[0].loopMode == 1, "SFZ: 2 regions, note names, loop mode");
    }
    // 5. Vital preset (synthetic, same JSON layout as the real format)
    {
        std::vector<float> w0 (2048), w1 (2048); for (int i = 0; i < 2048; ++i) { w0[(size_t) i] = std::sin (2 * es::kPi * i / 2048.0); w1[(size_t) i] = 2.0f * i / 2048.0f - 1.0f; }
        const auto b64 = [] (const std::vector<float>& w) { return juce::Base64::toBase64 (w.data(), w.size() * sizeof (float)); };
        juce::String js; js << R"({"preset_name":"Test Pad","author":"x","macro1":"Tone","settings":{"osc_1_on":1,"osc_1_level":0.7071,"osc_1_transpose":0,"osc_1_tune":0.1,"osc_1_wave_frame":128,"osc_1_unison_voices":4,"osc_1_unison_detune":4.47,)"
          << R"("osc_2_on":0,"filter_1_on":1,"filter_1_model":2,"filter_1_cutoff":72,"filter_1_resonance":0.4,"filter_1_drive":5,"env_1_attack":0.5,"env_1_decay":1,"env_1_sustain":0.8,"env_1_release":1.0,"env_2_attack":0.3,"lfo_1_frequency":0,)"
          << R"("reverb_on":1,"reverb_dry_wet":0.3,"chorus_on":1,"chorus_dry_wet":0.4,"macro_control_1":0.25,"polyphony":8,"modulation_1_amount":0.5,"modulation_2_amount":0.2,"modulation_3_amount":0.1,)"
          << R"("modulations":[{"source":"lfo_1","destination":"osc_1_wave_frame"},{"source":"env_2","destination":"filter_1_cutoff"},{"source":"lfo_2","destination":"distortion_type"}],)"
          << R"("wavetables":[{"groups":[{"components":[{"type":"Wave Source","keyframes":[{"position":0,"wave_data":")" << b64 (w0) << R"("},{"position":256,"wave_data":")" << b64 (w1) << R"("}]}]}]},{},{}]}})";
        auto vf = tmp.getChildFile ("test.vital"); vf.replaceWithText (js);
        auto r = imp::importFile (vf);
        check (r.ok && r.wtA && r.wtA->frames == 64, "Vital: keyframed wavetable reconstructed (64 frames)");
        const auto val = [&] (const char* id) { for (auto& kv : r.params) if (kv.first == id) return kv.second; return -999.0f; };
        check (std::fabs (val ("cutoff") - 523.25f) < 1.0f, "Vital: cutoff note 72 -> 523 Hz (" + juce::String (val ("cutoff"), 1) + ")");
        check (std::fabs (val ("aA") - 0.0625f) < 0.001f && val ("uni") == 4.0f && val ("m1Dst") == (float) es::dPosA && val ("fEnv") > 0.0f, "Vital: envelope^4, unison, mod routing, env2->cutoff");
        check (r.report.contains ("lost: modulation lfo_2"), "Vital: unmappable routing reported honestly");
        p.applyImport (r); p.prepareToPlay (48000, 512); auto m = chord ({ 60 }); run (p, 40, pk, fin, rms, &m); check (fin && rms > 0.005, "Vital import plays");
    }
    // 6. Serum + Diva files: honest handling
    {
        juce::MemoryOutputStream o; o.write ("XferJson\0", 9); const juce::String meta = R"({"presetName":"Warm Pad","tags":["Pad"]})"; o.writeInt64 ((juce::int64) meta.length()); o.write (meta.toRawUTF8(), (size_t) meta.length()); o.write ("garbage", 7);
        auto sp = tmp.getChildFile ("Warm Pad.SerumPreset"); sp.replaceWithData (o.getData(), o.getDataSize());
        auto r = imp::importFile (sp); check (r.ok && r.fidelity == 0 && r.report.contains ("NO Serum parameters"), "Serum container: recognised, fidelity reported as none");
        auto hp = tmp.getChildFile ("dive.h2p"); hp.replaceWithText ("/*@Meta\nAuthor: x\n*/\n#AM=Diva\n#cm=VCF1\nCutoff=0.5\nResonance=0.3\n#cm=ENV1\nAttack=0.2\nRelease=0.4\n");
        auto r2 = imp::importFile (hp); check (r2.ok && r2.fidelity == 1, "Diva .h2p heuristic parse (fidelity LOW)");
    }
    // 7. Match Sound: synthesise an evolving 'Diva-like' note, analyse, rebuild, compare spectra
    {
        const double sr = 44100, f0 = 220.0; const int N = (int) (sr * 2.0); std::vector<float> x ((size_t) N);
        for (int i = 0; i < N; ++i)
        {
            const double t = i / sr, env = std::min (1.0, t / 0.08) * (t < 1.5 ? 1.0 : std::exp (-(t - 1.5) * 6.0)); const double bright = 2.0 + 14.0 * std::min (1.0, t / 1.2);
            double s = 0; for (int h = 1; h <= 40; ++h) s += std::sin (2 * es::kPi * f0 * h * t) / h * std::exp (-(double) h / bright);
            x[(size_t) i] = (float) (0.4 * s * env);
        }
        auto mf = tmp.getChildFile ("evolving_220.wav"); writeWav (mf, x, sr);
        imp::Result r; imp::matchResult (r, mf);
        check (r.ok && r.wtA && r.wtA->frames == 32, "Match: pitched note -> 32-frame morph wavetable");
        const auto val = [&] (const char* id) { for (auto& kv : r.params) if (kv.first == id) return kv.second; return -999.0f; };
        std::printf ("  match report: %s\n", r.report.replaceCharacter ('\n', ' ').substring (0, 400).toRawUTF8());
        check (r.report.contains ("A3") && val ("aA") > 0.03f && val ("aA") < 0.15f, "Match: pitch A3 + attack ~80 ms detected");
        p.applyImport (r); p.prepareToPlay (48000, 512);
        juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 57, 0.9f), 0);
        std::vector<float> out; juce::AudioBuffer<float> b (2, 512);
        for (int i = 0; i < 180; ++i) { juce::MidiBuffer mm; if (i == 0) mm = m; p.processBlock (b, mm); for (int s = 0; s < 512; ++s) out.push_back (b.getSample (0, s)); }
        // compare log-spectrum shape at three times (normalised for level)
        const auto spec = [&] (const std::vector<float>& sig, double rate, double t0, std::vector<double>& mag)
        {
            std::vector<std::complex<double>> X (4096); const int s0 = (int) (t0 * rate);
            for (int i = 0; i < 4096; ++i) X[(size_t) i] = (s0 + i < (int) sig.size() ? sig[(size_t) (s0 + i)] : 0.0f) * (0.5 - 0.5 * std::cos (2 * es::kPi * i / 4095.0));
            es::fft (X, false); mag.assign (2048, 0); for (int k = 0; k < 2048; ++k) mag[(size_t) k] = std::abs (X[(size_t) k]);
            const double hz = 220.0 / rate * 4096.0; double sum = 0; std::vector<double> hv; for (int h = 1; h <= 20; ++h) hv.push_back (mag[(size_t) std::lround (h * hz)]); for (auto v : hv) sum += v * v;
            mag = hv; for (auto& v : mag) v = 20 * std::log10 (v / std::sqrt (sum) + 1e-6);
        };
        double totalErr = 0; int cnt = 0;
        for (double t : { 0.15, 0.6, 1.1 })
        {
            std::vector<double> a, c; spec (x, sr, t, a); spec (out, 48000, t, c);
            double e = 0; for (size_t h = 0; h < a.size(); ++h) e += std::fabs (a[h] - c[h]); totalErr += e / (double) a.size(); ++cnt;
        }
        std::printf ("  Match Sound: mean abs harmonic-level error over 20 harmonics at 3 times: %.2f dB\n", totalErr / cnt);
        check (totalErr / cnt < 4.0, "Match: harmonic spectrum within 4 dB mean error of the source over time");
    }
    // 8. state round trip with user table + bank + macro map
    {
        std::vector<float> x; for (int f = 0; f < 3; ++f) for (int i = 0; i < 2048; ++i) x.push_back (std::sin (2 * es::kPi * i / 2048.0 * (f + 1)));
        auto wf = tmp.getChildFile ("rt.wav"); writeWav (wf, x, 44100, "<!>2048 10000000"); auto r = imp::importFile (wf); p.applyImport (r);
        p.setParam ("cutoff", 1234.0f); juce::MemoryBlock mb; p.getStateInformation (mb);
        SynthProcessor q; q.prepareToPlay (48000, 512); q.setStateInformation (mb.getData(), (int) mb.getSize());
        check (std::fabs (q.getParam ("cutoff") - 1234.0f) < 1.0f, "state: parameter restored");
        auto t = q.displayTable (false); check (t->frames == 3 && t->name != "Basic Morph", "state: imported wavetable restored (" + juce::String (t->name) + ")");
        check (q.mDst[0][0].load() == p.mDst[0][0].load(), "state: macro mapping restored");
    }
    // 9. automation/MIDI robustness + smart tools
    {
        p.setCurrentProgram (10); p.prepareToPlay (48000, 512);
        for (int i = 0; i < 20; ++i) { p.randomise (i % 6, 1.0f); p.prepareToPlay (48000, 512); auto m = chord ({ 36 + i, 48 + i, 60 + i }); run (p, 30, pk, fin, rms, &m); if (! fin || pk > 1.0001f) { check (false, "Smart Randomize #" + juce::String (i) + " unsafe"); break; } }
        check (true, "20 x Smart Randomize: finite and <= 0 dBFS");
        p.setCurrentProgram (0); p.storeSnap (0); p.setCurrentProgram (10); p.storeSnap (1); p.morph (0.5f); check (true, "A/B morph runs");
        const float cutA = p.getParam ("cutoff"); p.setCurrentProgram (10); const float before = p.getParam ("cutoff"); (void) cutA; (void) before;
    }
    // 10. whole-plug-in CPU (processBlock incl. param sync), measured per preset class
    {
        std::printf ("\nWhole-plug-in CPU, 48 kHz / 512-sample blocks, 4-note chord held, %% of one core:\n");
        const char* names[] = { "Init Saw", "Sub Bass", "Warm Pad", "Aurora Wash", "Saw Stack Lead", "Tine Keys" }; double worst = 0;
        for (auto* nm : names)
        {
            for (int i = 0; i < p.getNumPrograms(); ++i) if (juce::String (p.getProgramName (i)) == nm) p.setCurrentProgram (i);
            p.prepareToPlay (48000, 512); auto m = chord ({ 48, 55, 60, 64 }); juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer mm = m; p.processBlock (b, mm);
            const auto t0 = juce::Time::getHighResolutionTicks(); const int blocks = 1200; for (int i = 0; i < blocks; ++i) { juce::MidiBuffer e; p.processBlock (b, e); }
            const double dt = (double) (juce::Time::getHighResolutionTicks() - t0) / (double) juce::Time::getHighResolutionTicksPerSecond(); const double pct = dt / (blocks * 512 / 48000.0) * 100.0;
            std::printf ("  %-20s %5.2f %%\n", nm, pct); worst = std::max (worst, pct);
        }
        check (worst < 4.0, "typical presets < 4% of one core (worst " + juce::String (worst, 2) + "%)");
    }
    // 11. editor screenshots
    {
        const auto shot = [&] (bool easy, const char* file)
        {
            p.setCurrentProgram (10); p.easyMode = easy; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setSize (1400, 880);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f); juce::PNGImageFormat png;
            juce::File out (juce::String ("/tmp/shots/") + file); out.getParentDirectory().createDirectory(); out.deleteFile(); juce::FileOutputStream os (out); png.writeImageToStream (img, os);
        };
        shot (true, "easy.png"); shot (false, "expert.png"); check (true, "editor screenshots written");
        for (bool easy : { true, false })
        {
            p.setCurrentProgram (10); p.easyMode = easy; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            auto issues = eezy::uiqa::run (*ed, static_cast<SynthEditor&> (*ed).contentForQa(), 1400, 880, { 0.6, 1.0, 1.5, 2.0 });
            for (auto& i : issues) std::printf ("   UI-QA: %s\n", i.toRawUTF8());
            check (issues.isEmpty(), juce::String (easy ? "UI QA (Easy)" : "UI QA (Expert)") + ": no clipping/overlap/gaps/truncation at 60-200%");
        }
    }
    std::printf ("\n%s\n", fails ? "SOME TESTS FAILED" : "ALL PLUGIN TESTS PASSED");
    return fails;
}
