// EEzy Synth by lelanga (EEzy Plugins): light-CPU wavetable/sample synth with preset import, smart macros, Easy and Expert modes.
#include "EEzyDsp.h"
#include "EEzyUI.h"
#include "UiQa.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "Import.h"
#include <mutex>

// ============================== Processor =========================================================================
class SynthProcessor : public juce::AudioProcessor
{
public:
    SynthProcessor()
        : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          apvts (*this, nullptr, "EEzySynth", sy::createLayout())
    {
        const auto F = [this] (const char* id, float* dst) { fl.push_back ({ apvts.getRawParameterValue (id), dst }); };
        const auto I = [this] (const char* id, int* dst) { in.push_back ({ apvts.getRawParameterValue (id), dst }); };
        auto& p = engine.p;
        I ("aSrc", &p.aSrc); I ("bOn", &p.bOn); I ("uni", &p.uni); I ("fType", &p.fType); I ("l1Shape", &p.lfoShape[0]); I ("l2Shape", &p.lfoShape[1]);
        I ("poly", &p.poly); I ("mono", &p.mono); I ("autoLvl", &p.autoLevel); I ("quality", &p.quality);
        I ("subWave", &p.subWave); I ("subOct", &p.subOct); I ("l1Sync", &p.lfoSync[0]); I ("l2Sync", &p.lfoSync[1]); I ("glideMode", &p.glideMode); I ("mpe", &p.mpe); I ("dlySync", &p.dlySync);
        F ("pEnv", &p.pEnv); F ("pEnvT", &p.pEnvT); F ("vibD", &p.vibD); F ("vibR", &p.vibR); F ("vibF", &p.vibF); F ("mpeBend", &p.mpeBend); F ("mpeP", &p.mpeP); F ("mpeS", &p.mpeS);
        F ("aPos", &p.aPos); F ("aLvl", &p.aLevel); F ("aTune", &p.aTune); F ("aFine", &p.aFine);
        F ("bPos", &p.bPos); F ("bLvl", &p.bLevel); F ("bTune", &p.bTune); F ("bFine", &p.bFine);
        F ("uniDet", &p.uniDetune); F ("uniSpr", &p.uniSpread); F ("sub", &p.sub); F ("noise", &p.noise);
        F ("cutoff", &p.cutoff); F ("res", &p.res); F ("fDrive", &p.drive); F ("fEnv", &p.fEnv); F ("keytrk", &p.keytrack);
        F ("aA", &p.aA); F ("aD", &p.aD); F ("aS", &p.aS); F ("aR", &p.aR); F ("eA", &p.eA); F ("eD", &p.eD); F ("eS", &p.eS); F ("eR", &p.eR);
        F ("l1Rate", &p.lfoRate[0]); F ("l2Rate", &p.lfoRate[1]);
        for (int s = 0; s < es::kSlots; ++s)
        {
            const auto n = juce::String (s + 1);
            msrcP[s] = apvts.getRawParameterValue ("m" + n + "Src"); mdstP[s] = apvts.getRawParameterValue ("m" + n + "Dst"); mamtP[s] = apvts.getRawParameterValue ("m" + n + "Amt");
        }
        for (int m = 0; m < es::kMacros; ++m) macP[m] = apvts.getRawParameterValue ("mac" + juce::String (m + 1));
        F ("glide", &p.glide); F ("bend", &p.bend); F ("mDrive", &p.drvMaster); F ("chorus", &p.chorus); F ("dly", &p.delayMix); F ("dlyT", &p.delayTime); F ("dlyFb", &p.delayFb);
        F ("rev", &p.revMix); F ("revSz", &p.revSize); F ("width", &p.width); F ("bassMono", &p.bassMono); F ("vol", &p.volDb);
        wtAP = apvts.getRawParameterValue ("aWt"); wtBP = apvts.getRawParameterValue ("bWt");
        for (int m = 0; m < es::kMacros; ++m) for (int t = 0; t < es::kMacroTargets; ++t) { mDst[m][t] = 0; mAmt[m][t] = 0.0f; }
        autoMapMacros();
    }
    ~SynthProcessor() override {}

    // ---- built-in tables (shared by every instance in the process) ----
    static std::array<std::shared_ptr<const es::Wavetable>, es::kBuiltinCount>& builtins()
    {
        static std::array<std::shared_ptr<const es::Wavetable>, es::kBuiltinCount> t; return t;
    }
    static void ensureBuiltins()
    {
        static std::mutex m; std::lock_guard<std::mutex> lk (m);
        for (int i = 0; i < es::kBuiltinCount; ++i) if (! builtins()[(size_t) i]) builtins()[(size_t) i] = es::makeBuiltin (i);
    }
    std::shared_ptr<const es::Wavetable> displayTable (bool b) const
    {
        const int i = juce::roundToInt ((b ? wtBP : wtAP)->load());
        if (i < es::kBuiltinCount) { ensureBuiltins(); return builtins()[(size_t) i]; }
        auto u = b ? userB : userA; return u ? u : builtins()[0];
    }

    void prepareToPlay (double sr, int bs) override
    {
        ensureBuiltins(); prepareBuffers (juce::jmax (bs, 16384)); engine.prepare (sr, bs); sampleRate = sr; engine.panic();
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto o = l.getMainOutputChannelSet(); return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
    }

    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals nd; const auto t0 = juce::Time::getHighResolutionTicks();
        const int n = buf.getNumSamples(); buf.clear();
        keyState.processNextMidiBuffer (midi, 0, n, true);
        if (loading.load (std::memory_order_acquire) > 0) return; // patch is being replaced on the message thread: stay silent, read nothing
        syncEngine();
        if (resetPending.exchange (false, std::memory_order_acq_rel)) engine.reset(); // new patch: start from clean voice + FX state
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) engine.bpm = juce::jlimit (20.0, 400.0, *b);
                engine.havePpq = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
                if (engine.havePpq) engine.ppq = *pos->getPpqPosition();
            }
        if (tmpL.size() < (size_t) n) { return; } // prepare() sized buffers; never allocate here
        int pos = 0;
        const auto renderTo = [&] (int upto)
        {
            const int c = upto - pos; if (c <= 0) return;
            engine.render (tmpL.data() + pos, tmpR.data() + pos, c); pos = upto;
        };
        for (const auto m : midi)
        {
            const auto msg = m.getMessage(); const int at = juce::jlimit (pos, n, m.samplePosition);
            renderTo (at);
            const int ch = msg.getChannel();
            if (msg.isNoteOn()) engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity(), ch);
            else if (msg.isNoteOff()) engine.noteOff (msg.getNoteNumber(), ch);
            else if (msg.isPitchWheel()) engine.setPitchBend (ch, (float) (msg.getPitchWheelValue() - 8192) / 8192.0f);
            else if (msg.isChannelPressure()) engine.setPressure (ch, (float) msg.getChannelPressureValue() / 127.0f);
            else if (msg.isController() && msg.getControllerNumber() == 74) engine.setSlide (ch, (float) msg.getControllerValue() / 127.0f);
            else if (msg.isControllerOfType (1)) engine.setModWheel ((float) msg.getControllerValue() / 127.0f);
            else if (msg.isControllerOfType (64)) engine.setSustain (msg.getControllerValue() >= 64);
            else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
        }
        renderTo (n);
        auto* l = buf.getWritePointer (0);
        std::memcpy (l, tmpL.data(), sizeof (float) * (size_t) n);
        if (buf.getNumChannels() > 1) std::memcpy (buf.getWritePointer (1), tmpR.data(), sizeof (float) * (size_t) n);
        else for (int i = 0; i < n; ++i) l[i] = 0.5f * (tmpL[(size_t) i] + tmpR[(size_t) i]);
        if (scopeOn.load (std::memory_order_relaxed))
        {
            int h = scopeHead.load (std::memory_order_relaxed);
            for (int i = 0; i < n; ++i) { scopeBuf[(size_t) (h & (kScope - 1))].store (0.5f * (tmpL[(size_t) i] + tmpR[(size_t) i]), std::memory_order_relaxed); ++h; }
            scopeHead.store (h, std::memory_order_release);
        }
        eezy::peakStore (meters.inL, engine.preL.exchange (0.0f)); eezy::peakStore (meters.inR, engine.preR.exchange (0.0f));
        eezy::peakStore (meters.outL, engine.outL.exchange (0.0f)); eezy::peakStore (meters.outR, engine.outR.exchange (0.0f));
        voices.store (engine.activeVoices(), std::memory_order_relaxed);
        const double dt = (double) (juce::Time::getHighResolutionTicks() - t0) / (double) juce::Time::getHighResolutionTicksPerSecond();
        const double load = dt / ((double) n / sampleRate) * 100.0;
        cpu.store ((float) (cpu.load() * 0.95 + load * 0.05), std::memory_order_relaxed);
    }
    void prepareBuffers (int maxBlock) { tmpL.assign ((size_t) maxBlock, 0.0f); tmpR.assign ((size_t) maxBlock, 0.0f); }
    bool bankLoaded() const { return curBank.load() != nullptr; }

    // ---- parameters -> engine (audio thread, lock-free) ----
    void syncEngine()
    {
        for (auto& b : fl) *b.dst = b.src->load (std::memory_order_relaxed);
        for (auto& b : in) *b.dst = juce::roundToInt (b.src->load (std::memory_order_relaxed));
        auto& p = engine.p;
        for (int s = 0; s < es::kSlots; ++s) { p.mSrc[s] = juce::roundToInt (msrcP[s]->load()); p.mDst[s] = juce::roundToInt (mdstP[s]->load()); p.mAmt[s] = mamtP[s]->load(); }
        for (int m = 0; m < es::kMacros; ++m)
        {
            engine.macro[m] = macP[m]->load();
            for (int t = 0; t < es::kMacroTargets; ++t) { engine.mmap[m].dst[t] = mDst[m][t].load (std::memory_order_relaxed); engine.mmap[m].amt[t] = mAmt[m][t].load (std::memory_order_relaxed); }
        }
        const int ia = juce::roundToInt (wtAP->load()), ib = juce::roundToInt (wtBP->load());
        const es::Wavetable* a = ia < es::kBuiltinCount ? builtins()[(size_t) ia].get() : curUserA.load();
        const es::Wavetable* b = ib < es::kBuiltinCount ? builtins()[(size_t) ib].get() : curUserB.load();
        if (! a) { a = builtins()[0].get(); }
        if (! b) { b = builtins()[1].get(); }
        engine.setTables (a, b); engine.setBank (curBank.load());
    }

    // ---- message-thread: set parameters by actual value ----
    void setParam (const juce::String& id, float v)
    {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
    float getParam (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    void resetToDefaults()
    {
        for (auto& d : sy::defs()) setParam (d.id, d.def);
    }
    void loadPresetValues (const char* values)
    {
        juce::StringArray tok; tok.addTokens (values, " ", "");
        for (auto& t : tok)
        {
            const int e = t.indexOfChar ('='); if (e <= 0) continue;
            auto id = t.substring (0, e);
            if (id.length() > 1 && id[0] == 's' && juce::CharacterFunctions::isDigit (id[1])) id = "m" + id.substring (1); // factory presets spell mod slots s1Src..
            setParam (id, t.substring (e + 1).getFloatValue());
        }
    }
    // Replacing a whole patch sets ~150 parameters one by one. While that runs the audio thread stays silent and does not
    // read half-written state; afterwards it resets voices + FX once, so nothing from the old patch can latch the new one.
    struct PatchLoad
    {
        explicit PatchLoad (SynthProcessor& p) : proc (p) { proc.loading.fetch_add (1, std::memory_order_acq_rel); }
        ~PatchLoad() { proc.resetPending.store (true, std::memory_order_release); proc.loading.fetch_sub (1, std::memory_order_acq_rel); }
        SynthProcessor& proc;
    };

    // Smart macro auto-mapping: every macro gets 3 targets chosen from the patch itself, with the sign pointing
    // toward the free headroom (a bright patch's Tone macro darkens, a wet patch's Space macro dries).
    void autoMapMacros()
    {
        const auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
        const auto set = [this] (int m, int t, int dst, float amt) { mDst[m][t] = dst; mAmt[m][t] = amt; };
        const float openness = std::log2 (juce::jmax (20.0f, g ("cutoff")) / 20.0f) / 10.0f; // 0..1
        set (0, 0, es::dCutoff, openness > 0.7f ? -0.5f : 0.55f);
        set (0, 1, es::dPosA, g ("aPos") > 0.6f ? -0.5f : 0.5f);
        set (0, 2, es::dDrive, 0.25f);
        set (1, 0, g ("uni") > 1.5f ? es::dDetune : es::dPosB, g ("uni") > 1.5f ? 0.8f : 0.5f);
        set (1, 1, g ("bOn") > 0.5f ? es::dPosB : es::dPosA, 0.4f);
        set (1, 2, es::dChorus, g ("chorus") > 0.5f ? -0.5f : 0.5f);
        set (2, 0, es::dReverb, g ("rev") > 0.5f ? -0.5f : 0.5f);
        set (2, 1, es::dDelay, g ("dly") > 0.5f ? -0.3f : 0.3f);
        set (2, 2, es::dChorus, 0.25f);
        set (3, 0, es::dRes, g ("res") > 0.55f ? -0.35f : 0.4f);
        set (3, 1, es::dDrive, 0.5f);
        set (3, 2, es::dCutoff, 0.15f);
    }
    static const char* macroName (int m) { static const char* n[4] = { "Tone", "Motion", "Space", "Edge" }; return n[m]; }

    void setUserTable (bool b, std::shared_ptr<es::Wavetable> t)
    {
        auto& u = b ? userB : userA; if (u) retired.push_back (u);
        while (retired.size() > 8) retired.erase (retired.begin());
        u = t; (b ? curUserB : curUserA).store (t.get());
        userState.removeChild (userState.getChildWithName (b ? "WTB" : "WTA"), nullptr);
        if (t)
        {
            juce::ValueTree v (b ? "WTB" : "WTA"); v.setProperty ("name", juce::String (t->name), nullptr); v.setProperty ("frames", t->frames, nullptr); v.setProperty ("data", pack (t->raw), nullptr);
            userState.appendChild (v, nullptr);
        }
    }
    void setBank (std::shared_ptr<es::SampleBank> bk)
    {
        if (bank) retiredBanks.push_back (bank);
        while (retiredBanks.size() > 4) retiredBanks.erase (retiredBanks.begin());
        bank = bk; curBank.store (bk.get());
        userState.removeChild (userState.getChildWithName ("BANK"), nullptr);
        if (! bk) return;
        juce::ValueTree v ("BANK"); v.setProperty ("name", juce::String (bk->name), nullptr);
        for (auto& r : bk->regions)
        {
            juce::ValueTree rv ("R");
            rv.setProperty ("rate", r.rate, nullptr); rv.setProperty ("root", r.rootKey, nullptr); rv.setProperty ("lo", r.loKey, nullptr); rv.setProperty ("hi", r.hiKey, nullptr);
            rv.setProperty ("lov", r.loVel, nullptr); rv.setProperty ("hiv", r.hiVel, nullptr); rv.setProperty ("loop", r.loopMode, nullptr);
            rv.setProperty ("ls", (juce::int64) r.loopStart, nullptr); rv.setProperty ("le", (juce::int64) r.loopEnd, nullptr);
            rv.setProperty ("tune", r.tuneCents, nullptr); rv.setProperty ("gain", r.gain, nullptr); rv.setProperty ("len", (int) r.l.size(), nullptr); rv.setProperty ("ch", r.r.empty() ? 1 : 2, nullptr);
            std::vector<float> all = r.l; all.insert (all.end(), r.r.begin(), r.r.end()); rv.setProperty ("data", pack (all), nullptr);
            v.appendChild (rv, nullptr);
        }
        userState.appendChild (v, nullptr);
    }

    void applyImport (imp::Result& r)
    {
        if (! r.ok) { lastReport = r.report; return; }
        PatchLoad load (*this);
        resetToDefaults();
        if (r.wtA) setUserTable (false, r.wtA);
        if (r.wtB) setUserTable (true, r.wtB);
        if (r.bank) setBank (r.bank);
        for (auto& kv : r.params) setParam (kv.first, kv.second);
        autoMapMacros();
        importedName = r.name; lastReport = r.report; currentProgram = -1;
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }

    // Smart Randomize: style-aware, bounded ranges (never silent/painful); amount<1 mutates the current patch instead.
    void randomise (int style, float amount)
    {
        juce::Random rnd;
        const auto rf = [&] (float lo, float hi) { return lo + (hi - lo) * rnd.nextFloat(); };
        const auto lg = [&] (float lo, float hi) { return std::exp (rf (std::log (lo), std::log (hi))); };
        const auto put = [&] (const char* id, float target)
        {
            auto* p = apvts.getParameter (id); const float cur = p->getValue(), t = p->convertTo0to1 (target);
            p->setValueNotifyingHost (cur + (t - cur) * amount);
        };
        struct S { float aLo, aHi, rLo, rHi, cLo, cHi; int uniMax; bool mono; float fEnv; };
        static const S st[6] = { { 0.002f, 1.2f, 0.1f, 2.0f, 400.0f, 12000.0f, 5, false, 0.4f }, { 0.002f, 0.01f, 0.08f, 0.25f, 150.0f, 1200.0f, 3, true, 0.5f },
                                 { 0.003f, 0.03f, 0.2f, 0.6f, 2500.0f, 14000.0f, 5, true, 0.25f }, { 0.4f, 1.6f, 0.9f, 3.0f, 1500.0f, 8000.0f, 7, false, 0.25f },
                                 { 0.001f, 0.004f, 0.15f, 0.5f, 1200.0f, 9000.0f, 3, false, 0.6f }, { 0.002f, 0.01f, 0.2f, 0.8f, 2500.0f, 9000.0f, 2, false, 0.4f } };
        const S& s = st[juce::jlimit (0, 5, style)];
        put ("aWt", (float) rnd.nextInt (es::kBuiltinCount)); put ("aSrc", 0.0f); put ("aPos", rf (0, 1)); put ("aLvl", 0.85f);
        const bool b = rnd.nextFloat() < 0.5f; put ("bOn", b ? 1.0f : 0.0f); put ("bWt", (float) rnd.nextInt (es::kBuiltinCount)); put ("bPos", rf (0, 1)); put ("bLvl", rf (0.3f, 0.7f));
        put ("bTune", rnd.nextFloat() < 0.5f ? 0.0f : (rnd.nextBool() ? 12.0f : -12.0f)); put ("bFine", rf (-12, 12));
        put ("uni", (float) (1 + rnd.nextInt (s.uniMax))); put ("uniDet", rf (6, 40)); put ("uniSpr", rf (0.3f, 0.9f));
        put ("sub", style == 1 ? rf (0.4f, 0.8f) : rf (0, 0.2f)); put ("noise", rnd.nextFloat() < 0.15f ? rf (0.05f, 0.25f) : 0.0f);
        put ("fType", rnd.nextFloat() < 0.8f ? (float) (rnd.nextBool() ? 1 : 5) : (float) rnd.nextInt (5)); put ("cutoff", lg (s.cLo, s.cHi)); put ("res", rf (0.05f, 0.5f));
        put ("fDrive", rf (0, 0.35f)); put ("fEnv", rf (-0.1f, s.fEnv)); put ("keytrk", rf (0, 0.6f));
        put ("aA", lg (s.aLo, s.aHi)); put ("aR", lg (s.rLo, s.rHi)); put ("aD", lg (0.1f, 1.5f)); put ("aS", style == 4 ? 0.0f : rf (0.5f, 1));
        put ("eA", lg (0.005f, 0.8f)); put ("eD", lg (0.1f, 1.5f)); put ("eS", rf (0, 0.5f)); put ("eR", lg (0.1f, 1.5f));
        put ("l1Rate", lg (0.1f, 8)); put ("l1Shape", (float) rnd.nextInt (5));
        put ("m1Src", 1.0f); put ("m1Dst", (float) (rnd.nextBool() ? es::dPosA : es::dCutoff)); put ("m1Amt", rf (-0.5f, 0.5f));
        put ("m2Src", 3.0f); put ("m2Dst", (float) es::dPosA); put ("m2Amt", rf (-0.5f, 0.5f));
        put ("mono", s.mono ? 1.0f : 0.0f); put ("poly", s.mono ? 1.0f : 8.0f);
        put ("chorus", rnd.nextBool() ? rf (0, 0.5f) : 0.0f); put ("dly", rnd.nextFloat() < 0.4f ? rf (0.1f, 0.35f) : 0.0f); put ("rev", rf (0, 0.4f));
        autoMapMacros(); currentProgram = -1; importedName = "Dice " + juce::String (juce::Random::getSystemRandom().nextInt (9999));
    }

    // A/B snapshots + morph
    std::vector<float> capture() const { std::vector<float> v; for (auto& d : sy::defs()) v.push_back (apvts.getParameter (d.id)->getValue()); return v; }
    void storeSnap (int i) { snap[(size_t) i] = capture(); }
    void morph (float t)
    {
        if (snap[0].empty() || snap[1].empty()) return;
        size_t i = 0;
        for (auto& d : sy::defs())
        {
            auto* p = apvts.getParameter (d.id); const float a = snap[0][i], b = snap[1][i]; ++i;
            if (d.kind == sy::kFloat) p->setValueNotifyingHost (a + (b - a) * t); else p->setValueNotifyingHost (t < 0.5f ? a : b);
        }
    }

    // ---- editor / programs / state ----
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return (int) sy::presets().size(); }
    int getCurrentProgram() override { return juce::jmax (0, currentProgram.load()); }
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, getNumPrograms()) ? juce::String (sy::presets()[(size_t) i].name) : juce::String(); }
    void changeProgramName (int, const juce::String&) override {}
    void setCurrentProgram (int i) override
    {
        if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
        PatchLoad load (*this);
        resetToDefaults(); setUserTable (false, nullptr); setUserTable (true, nullptr); setBank (nullptr);
        loadPresetValues (sy::presets()[(size_t) i].values); autoMapMacros(); currentProgram = i; importedName = {};
    }
    void getStateInformation (juce::MemoryBlock& dest) override
    {
        auto state = apvts.copyState();
        state.setProperty ("program", currentProgram.load(), nullptr); state.setProperty ("easy", easyMode.load(), nullptr); state.setProperty ("imported", importedName, nullptr);
        for (int m = 0; m < es::kMacros; ++m) for (int t = 0; t < es::kMacroTargets; ++t)
        { state.setProperty ("mmd" + juce::String (m * 3 + t), mDst[m][t].load(), nullptr); state.setProperty ("mma" + juce::String (m * 3 + t), mAmt[m][t].load(), nullptr); }
        for (auto c : userState) state.appendChild (c.createCopy(), nullptr);
        if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
    }
    void setStateInformation (const void* data, int size) override
    {
        auto xml = getXmlFromBinary (data, size);
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
        auto tree = juce::ValueTree::fromXml (*xml);
        PatchLoad load (*this);
        currentProgram = (int) tree.getProperty ("program", 0); easyMode = (bool) tree.getProperty ("easy", true); importedName = tree.getProperty ("imported").toString();
        for (int m = 0; m < es::kMacros; ++m) for (int t = 0; t < es::kMacroTargets; ++t)
        { mDst[m][t] = (int) tree.getProperty ("mmd" + juce::String (m * 3 + t), mDst[m][t].load()); mAmt[m][t] = (float) tree.getProperty ("mma" + juce::String (m * 3 + t), mAmt[m][t].load()); }
        for (const char* nm : { "WTA", "WTB" })
            if (auto v = tree.getChildWithName (nm); v.isValid())
            {
                auto raw = unpack (v["data"].toString()); const int fr = (int) v["frames"];
                if ((int) raw.size() >= fr * es::kN && fr > 0) setUserTable (juce::String (nm) == "WTB", es::Wavetable::make (raw, fr, v["name"].toString().toStdString()));
            }
        if (auto v = tree.getChildWithName ("BANK"); v.isValid())
        {
            auto bk = std::make_shared<es::SampleBank>(); bk->name = v["name"].toString().toStdString();
            for (auto rv : v)
            {
                es::Region r; const int len = rv["len"], ch = rv["ch"]; auto all = unpack (rv["data"].toString());
                if (len <= 0 || (int) all.size() < len * ch) continue;
                r.l.assign (all.begin(), all.begin() + len); if (ch == 2) r.r.assign (all.begin() + len, all.begin() + 2 * len);
                r.rate = rv["rate"]; r.rootKey = rv["root"]; r.loKey = rv["lo"]; r.hiKey = rv["hi"]; r.loVel = rv["lov"]; r.hiVel = rv["hiv"]; r.loopMode = rv["loop"];
                r.loopStart = (long) (juce::int64) rv["ls"]; r.loopEnd = (long) (juce::int64) rv["le"]; r.tuneCents = rv["tune"]; r.gain = rv["gain"];
                bk->regions.push_back (std::move (r));
            }
            if (! bk->regions.empty()) setBank (bk);
        }
        for (const char* nm : { "WTA", "WTB", "BANK" }) while (tree.getChildWithName (nm).isValid()) tree.removeChild (tree.getChildWithName (nm), nullptr);
        apvts.replaceState (tree);
    }

    static juce::String pack (const std::vector<float>& v)
    {
        std::vector<juce::int16> q (v.size()); for (size_t i = 0; i < v.size(); ++i) q[i] = (juce::int16) juce::jlimit (-32767.0f, 32767.0f, v[i] * 32767.0f);
        juce::MemoryOutputStream mo; { juce::GZIPCompressorOutputStream gz (mo, 6); gz.write (q.data(), q.size() * sizeof (juce::int16)); }
        return juce::Base64::toBase64 (mo.getData(), mo.getDataSize());
    }
    static std::vector<float> unpack (const juce::String& s)
    {
        juce::MemoryOutputStream raw; if (! juce::Base64::convertFromBase64 (raw, s)) return {};
        juce::MemoryInputStream in (raw.getData(), raw.getDataSize(), false); juce::GZIPDecompressorInputStream gz (&in, false);
        juce::MemoryOutputStream out; out.writeFromInputStream (gz, -1);
        std::vector<float> v (out.getDataSize() / sizeof (juce::int16)); const auto* q = (const juce::int16*) out.getData();
        for (size_t i = 0; i < v.size(); ++i) v[i] = (float) q[i] / 32767.0f;
        return v;
    }

    struct FB { std::atomic<float>* src; float* dst; }; struct IB { std::atomic<float>* src; int* dst; };
    static constexpr int kScope = 4096;
    std::array<std::atomic<float>, kScope> scopeBuf {}; std::atomic<int> scopeHead { 0 }; std::atomic<bool> scopeOn { false };
    es::Engine engine; ui::IOMeters::Source meters;
    std::atomic<int> currentProgram { 0 }, voices { 0 }, loading { 0 }; std::atomic<bool> resetPending { false }; std::atomic<float> cpu { 0 }; std::atomic<bool> easyMode { true };
    juce::AudioProcessorValueTreeState apvts; juce::MidiKeyboardState keyState;
    juce::String lastReport, importedName;
    std::atomic<int> mDst[es::kMacros][es::kMacroTargets]; std::atomic<float> mAmt[es::kMacros][es::kMacroTargets];
private:
    std::vector<FB> fl; std::vector<IB> in;
    std::atomic<float>*msrcP[es::kSlots] {}, *mdstP[es::kSlots] {}, *mamtP[es::kSlots] {}, *macP[es::kMacros] {}, *wtAP = nullptr, *wtBP = nullptr;
    std::shared_ptr<es::Wavetable> userA, userB; std::vector<std::shared_ptr<es::Wavetable>> retired;
    std::shared_ptr<es::SampleBank> bank; std::vector<std::shared_ptr<es::SampleBank>> retiredBanks;
    std::atomic<const es::Wavetable*> curUserA { nullptr }, curUserB { nullptr }; std::atomic<const es::SampleBank*> curBank { nullptr };
    juce::ValueTree userState { "USER" }; std::array<std::vector<float>, 2> snap;
    std::vector<float> tmpL, tmpR;
    double sampleRate = 44100.0;
public:
    double getSR() const { return sampleRate; }
};

// ============================== Editor ============================================================================
namespace syui
{
using namespace ui;
// Left: wavetable with ghost frames and the LIVE (modulated) frame position of the newest note, so it moves with LFOs, envelopes and MPE.
// Right: triggered oscilloscope of the real output, locked to the note's period so the picture stands still while it plays.
class WaveView : public juce::Component
{
public:
    explicit WaveView (SynthProcessor& p) : proc (p) {}
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (col::card); g.fillRoundedRectangle (b, 10.0f); g.setColour (col::cardEdge); g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        auto inner = b.reduced (12.0f, 10.0f);
        auto left = inner.removeFromLeft (inner.getWidth() * 0.56f); inner.removeFromLeft (10.0f);
        paintTable (g, left); paintScope (g, inner);
    }
    void tick() { repaint(); }
private:
    void header (juce::Graphics& g, juce::Rectangle<float>& r, const juce::String& title, juce::Colour dot, const juce::String& right = {})
    {
        auto head = r.removeFromTop (16.0f);
        g.setColour (dot); g.fillEllipse (head.removeFromLeft (7).withSizeKeepingCentre (7, 7)); head.removeFromLeft (7);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold)); g.setColour (col::text.withAlpha (0.9f)); g.drawText (title, head.removeFromLeft (head.getWidth() * 0.62f), juce::Justification::centredLeft);
        g.setColour (col::dim); g.setFont (juce::FontOptions (10.5f)); g.drawText (right, head, juce::Justification::centredRight);
    }
    void paintTable (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const bool bOn = proc.getParam ("bOn") > 0.5f; const bool samp = proc.getParam ("aSrc") > 0.5f && proc.bankLoaded();
        auto ta = proc.displayTable (false); auto tb = proc.displayTable (true);
        const bool live = proc.voices.load() > 0;
        header (g, r, samp ? juce::String ("OSC A  -  SAMPLE") : "OSC A  -  " + juce::String (ta->name).toUpperCase(), col::accent,
                proc.importedName.isNotEmpty() ? "Imported: " + proc.importedName : juce::String());
        g.setColour (col::well); g.fillRoundedRectangle (r, 6.0f);
        const auto draw = [&] (const es::Wavetable& t, float pos, juce::Colour c)
        {
            const int frames = t.frames, ghosts = juce::jmin (frames, 14); const float fpos = pos * (float) (frames - 1);
            for (int k = 0; k < ghosts; ++k) strokeFrame (g, t, frames == 1 ? 0.0f : (float) std::round ((double) k * (frames - 1) / juce::jmax (1, ghosts - 1)), r, c.withAlpha (0.10f), 1.0f);
            strokeFrame (g, t, fpos, r, c.withAlpha (0.25f), 5.0f); strokeFrame (g, t, fpos, r, c, 2.0f);
        };
        if (samp) { g.setColour (col::dim); g.drawText ("Playing the loaded sample / SFZ on Osc A", r, juce::Justification::centred); }
        else draw (*ta, live ? proc.engine.livePosA.load() : proc.getParam ("aPos"), col::accent);
        if (bOn) draw (*tb, live ? proc.engine.livePosB.load() : proc.getParam ("bPos"), col::band[3]);
    }
    void paintScope (juce::Graphics& g, juce::Rectangle<float> r)
    {
        header (g, r, "LIVE OUTPUT", col::band[1], proc.voices.load() > 0 ? "synced to note" : "waiting for notes");
        g.setColour (col::well); g.fillRoundedRectangle (r, 6.0f);
        g.setColour (col::cardEdge); g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + 4, r.getRight() - 4);
        constexpr int N = SynthProcessor::kScope;
        const int head = proc.scopeHead.load (std::memory_order_acquire); const double sr = juce::jmax (8000.0, proc.getSampleRate());
        const float hz = proc.engine.liveHz.load(); const bool live = proc.voices.load() > 0 && hz > 10.0f;
        const int len = live ? juce::jlimit (256, N - 600, (int) (3.0 * sr / hz)) : 1024;
        const int oldest = head - N + 16; int start = head - len - 8;
        const auto at = [&] (int i) { return proc.scopeBuf[(size_t) (i & (N - 1))].load (std::memory_order_relaxed); };
        if (live) for (int i = head - len - 8; i > oldest; --i) if (at (i - 1) <= 0.0f && at (i) > 0.0f) { start = i; break; } // latest rising zero crossing that fits
        float pk = 0.02f; for (int i = 0; i < len; i += 4) pk = juce::jmax (pk, std::fabs (at (start + i)));
        juce::Path p; const int pts = juce::jmax (8, (int) r.getWidth());
        for (int x = 0; x < pts; ++x)
        {
            const float v = at (start + x * len / pts) / pk;
            const float px = r.getX() + r.getWidth() * (float) x / (float) (pts - 1), py = r.getCentreY() - v * r.getHeight() * 0.42f;
            if (x == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        g.setColour (col::band[1].withAlpha (0.25f)); g.strokePath (p, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved));
        g.setColour (col::band[1]); g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
    }
    static void strokeFrame (juce::Graphics& g, const es::Wavetable& t, float fpos, juce::Rectangle<float> r, juce::Colour c, float w)
    {
        const int f0 = juce::jlimit (0, t.frames - 1, (int) fpos), f1 = juce::jmin (t.frames - 1, f0 + 1); const float m = fpos - (float) f0;
        juce::Path p; const int pts = 220;
        for (int i = 0; i <= pts; ++i)
        {
            const int sIdx = (i * es::kN / pts) % es::kN;
            const float v = t.raw[(size_t) f0 * es::kN + (size_t) sIdx] * (1 - m) + t.raw[(size_t) f1 * es::kN + (size_t) sIdx] * m;
            const float x = r.getX() + r.getWidth() * (float) i / (float) pts, y = r.getCentreY() - v * r.getHeight() * 0.44f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved));
    }
    SynthProcessor& proc;
};

// Row of choice/choice/slider for one modulation slot.
struct ModRow : juce::Component
{
    ModRow (juce::AudioProcessorValueTreeState& s, int slot)
        : src (s, "m" + juce::String (slot) + "Src", ""), dst (s, "m" + juce::String (slot) + "Dst", ""),
          att (s, "m" + juce::String (slot) + "Amt", amt)
    {
        amt.setSliderStyle (juce::Slider::LinearHorizontal); amt.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 18);
        amt.setColour (juce::Slider::trackColourId, col::accent); amt.setColour (juce::Slider::thumbColourId, col::text); amt.setDoubleClickReturnValue (true, 0.0);
        addAndMakeVisible (src); addAndMakeVisible (dst); addAndMakeVisible (amt);
        src.label.setVisible (false); dst.label.setVisible (false);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        src.setBounds (r.removeFromLeft (r.getWidth() * 30 / 100).reduced (1, 0)); dst.setBounds (r.removeFromLeft (r.getWidth() * 50 / 100).reduced (1, 0)); amt.setBounds (r);
        for (auto* c : { &src, &dst }) c->box.setBounds (c->getLocalBounds().withSizeKeepingCentre (c->getWidth(), juce::jmin (24, c->getHeight())));
    }
    Choice src, dst; juce::Slider amt; juce::AudioProcessorValueTreeState::SliderAttachment att;
};
struct MatrixCard : Card
{
    MatrixCard (juce::AudioProcessorValueTreeState& s) : Card ("MOD MATRIX", col::band[2]) { for (int i = 1; i <= es::kSlots; ++i) rows.add (new ModRow (s, i)); for (auto* r : rows) addAndMakeVisible (r); }
    void resized() override
    {
        auto r = content(); const int h = r.getHeight() / 3, w = r.getWidth() / 2;
        for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (r.getX() + (i / 3) * w + 2, r.getY() + (i % 3) * h, w - 8, h);
    }
    juce::OwnedArray<ModRow> rows;
};
// Macro knob with the auto-mapped name beneath.
struct MacroKnob : Knob { using Knob::Knob; };
}

class SynthEditor : public juce::AudioProcessorEditor, private juce::Timer, public juce::FileDragAndDropTarget
{
public:
    explicit SynthEditor (SynthProcessor& p)
        : AudioProcessorEditor (p), proc (p), view (p), keys (p.keyState, juce::MidiKeyboardComponent::horizontalKeyboard),
          matrix (p.apvts),
          xSound ("SOUND", col::accent), xTone ("TONE", col::band[1]), xEnv ("ENVELOPE", col::band[5]), xMac ("MACROS", col::band[3]), xOut ("OUTPUT", col::band[7]),
          oscA ("OSC A", col::accent), oscB ("OSC B", col::band[3]), uni ("UNISON", col::band[2]), sub ("SUB LAYER", col::band[6]), pfx ("PITCH FX", col::band[5]), mpeCard ("MPE", col::band[3]),
          filt ("FILTER", col::band[1]), envA ("AMP ENV", col::band[5]), envF ("ENV 2", col::band[4]), lfo ("LFO", col::band[6]),
          mac ("MACROS", col::band[3]), fx ("EFFECTS", col::band[7]), voice ("VOICE", col::band[0]), outX ("OUTPUT", col::accent), smart ("SMART TOOLS", col::band[5])
    {
        auto& s = p.apvts; using namespace ui;
        const auto teal = col::accent, pink = col::band[3], violet = col::band[2], amber = col::band[5], blue = col::band[1], green = col::band[7], red = col::band[4];
        // ---- Easy ----
        xSound.add<Choice> (s, "aWt", "Wavetable"); xSound.add<Knob> (s, "aPos", "Position", teal); xSound.add<Knob> (s, "uni", "Voices", violet); xSound.add<Knob> (s, "uniDet", "Detune", violet);
        xTone.add<Choice> (s, "fType", "Filter"); xTone.add<Knob> (s, "cutoff", "Brightness", blue); xTone.add<Knob> (s, "res", "Resonance", blue);
        xEnv.add<Knob> (s, "aA", "Attack", amber); xEnv.add<Knob> (s, "aR", "Release", amber);
        addMacros (xMac, s);
        xOut.add<Knob> (s, "rev", "Reverb", green); xOut.add<Knob> (s, "width", "Width", green); xOut.add<Knob> (s, "vol", "Volume", col::text); xOut.add<Toggle> (s, "autoLvl", "Auto Lvl", teal);
        // ---- Expert ----
        oscA.add<Choice> (s, "aWt", "Wavetable"); oscA.add<Choice> (s, "aSrc", "Source"); oscA.add<Knob> (s, "aPos", "Position", teal); oscA.add<Knob> (s, "aLvl", "Level", teal);
        oscA.add<Knob> (s, "aTune", "Tune", teal); oscA.add<Knob> (s, "aFine", "Fine", teal);
        oscB.add<Toggle> (s, "bOn", "On", pink); oscB.add<Choice> (s, "bWt", "Wavetable"); oscB.add<Knob> (s, "bPos", "Position", pink); oscB.add<Knob> (s, "bLvl", "Level", pink);
        oscB.add<Knob> (s, "bTune", "Tune", pink); oscB.add<Knob> (s, "bFine", "Fine", pink);
        uni.add<Knob> (s, "uni", "Voices", violet); uni.add<Knob> (s, "uniDet", "Detune", violet); uni.add<Knob> (s, "uniSpr", "Spread", violet);
        sub.add<Knob> (s, "sub", "Level", col::band[6]); sub.add<Choice> (s, "subWave", "Wave"); sub.add<Choice> (s, "subOct", "Octave"); sub.add<Knob> (s, "noise", "Noise", col::band[6]);
        pfx.add<Knob> (s, "pEnv", "Env Amt", amber); pfx.add<Knob> (s, "pEnvT", "Env Time", amber); pfx.add<Knob> (s, "vibD", "Vib Depth", amber); pfx.add<Knob> (s, "vibR", "Vib Rate", amber); pfx.add<Knob> (s, "vibF", "Vib Fade", amber);
        mpeCard.add<Toggle> (s, "mpe", "MPE On", pink); mpeCard.add<Knob> (s, "mpeBend", "Range", pink); mpeCard.add<Knob> (s, "mpeP", "Pressure", pink); mpeCard.add<Knob> (s, "mpeS", "Slide", pink);
        filt.add<Choice> (s, "fType", "Type"); filt.add<Knob> (s, "cutoff", "Cutoff", blue); filt.add<Knob> (s, "res", "Resonance", blue); filt.add<Knob> (s, "fDrive", "Drive", blue);
        filt.add<Knob> (s, "fEnv", "Env Amt", blue); filt.add<Knob> (s, "keytrk", "Key Trk", blue);
        for (auto [c, a, d, su, r] : { std::tuple<Card*, const char*, const char*, const char*, const char*> { &envA, "aA", "aD", "aS", "aR" }, { &envF, "eA", "eD", "eS", "eR" } })
        { c->add<Knob> (s, a, "A", amber); c->add<Knob> (s, d, "D", amber); c->add<Knob> (s, su, "S", amber); c->add<Knob> (s, r, "R", amber); }
        lfo.add<Knob> (s, "l1Rate", "1 Rate", red); lfo.add<Choice> (s, "l1Shape", "1 Shape"); lfo.add<Choice> (s, "l1Sync", "1 Sync"); lfo.add<Knob> (s, "l2Rate", "2 Rate", red); lfo.add<Choice> (s, "l2Shape", "2 Shape"); lfo.add<Choice> (s, "l2Sync", "2 Sync");
        addMacros (mac, s);
        fx.add<Knob> (s, "mDrive", "Drive", green); fx.add<Knob> (s, "chorus", "Chorus", green); fx.add<Knob> (s, "dly", "Delay", green); fx.add<Knob> (s, "dlyT", "Time", green); fx.add<Choice> (s, "dlySync", "Sync");
        fx.add<Knob> (s, "dlyFb", "Feedback", green); fx.add<Knob> (s, "rev", "Reverb", green); fx.add<Knob> (s, "revSz", "Size", green);
        voice.add<Knob> (s, "poly", "Polyphony", teal); voice.add<Toggle> (s, "mono", "Mono", teal); voice.add<Knob> (s, "glide", "Glide", teal); voice.add<Choice> (s, "glideMode", "Glide Mode"); voice.add<Knob> (s, "bend", "Bend", teal);
        outX.add<Knob> (s, "width", "Width", green); outX.add<Knob> (s, "bassMono", "Bass Mono", green); outX.add<Knob> (s, "vol", "Volume", col::text); outX.add<Toggle> (s, "autoLvl", "Auto Lvl", teal); outX.add<Choice> (s, "quality", "Quality");
        // smart tools (hand laid out)
        styleBox.addItemList ({ "Any style", "Bass", "Lead", "Pad", "Pluck", "Keys" }, 1); styleBox.setSelectedId (1, juce::dontSendNotification);
        diceAmt.setSliderStyle (juce::Slider::LinearHorizontal); diceAmt.setRange (0.05, 1.0, 0.01); diceAmt.setValue (1.0); diceAmt.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 18);
        diceAmt.setTooltip ("Amount: 100% = new sound, low = gentle mutation of the current patch");
        morph.setSliderStyle (juce::Slider::LinearHorizontal); morph.setRange (0.0, 1.0, 0.001); morph.setValue (0.0); morph.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 18);
        for (auto* c : std::initializer_list<juce::Component*> { &styleBox, &diceBtn2, &diceAmt, &autoMapBtn, &snapA, &snapB, &morph, &morphLabel, &diceLabel }) smart.addAndMakeVisible (c);
        morphLabel.setText ("A <-> B morph", juce::dontSendNotification); diceLabel.setText ("Amount", juce::dontSendNotification);
        for (auto* l : { &morphLabel, &diceLabel }) { l->setColour (juce::Label::textColourId, col::dim); l->setFont (juce::FontOptions (10.5f)); }
        diceBtn2.onClick = [this] { proc.randomise (styleBox.getSelectedId() - 1, (float) diceAmt.getValue()); };
        autoMapBtn.onClick = [this] { proc.autoMapMacros(); };
        snapA.onClick = [this] { proc.storeSnap (0); snapA.setToggleState (true, juce::dontSendNotification); };
        snapB.onClick = [this] { proc.storeSnap (1); snapB.setToggleState (true, juce::dontSendNotification); };
        morph.onValueChange = [this] { proc.morph ((float) morph.getValue()); };

        addAndMakeVisible (content);
        juce::String lastCat;
        for (size_t i = 0; i < sy::presets().size(); ++i)
        {
            const auto& pr = sy::presets()[i];
            if (lastCat != pr.category) { presetBox.addSectionHeading (pr.category); lastCat = pr.category; }
            presetBox.addItem (pr.name, (int) i + 1);
        }
        presetBox.setTextWhenNothingSelected ("Imported / custom patch");
        if (proc.currentProgram.load() >= 0 && proc.importedName.isEmpty()) presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
        presetBox.onChange = [this]
        {
            const int idx = presetBox.getSelectedId() - 1;
            if (idx >= 0) { proc.setCurrentProgram (idx); proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true)); }
        };
        prevButton.onClick = [this] { step (-1); }; nextButton.onClick = [this] { step (1); };
        for (auto* b : { &easyButton, &expertButton }) { b->setColour (juce::TextButton::buttonOnColourId, col::accent); b->setClickingTogglesState (false); }
        easyButton.onClick = [this] { setEasy (true); }; expertButton.onClick = [this] { setEasy (false); };
        importBtn.onClick = [this] { chooseFile (false); }; matchBtn.onClick = [this] { chooseFile (true); }; diceBtn.onClick = [this] { proc.randomise (styleBox.getSelectedId() - 1, 1.0f); };
        importBtn.setTooltip ("Import wavetable/sample (.wav), .sfz, .vital, .h2p, or recognise Serum presets. You can also drop files on this window.");
        matchBtn.setTooltip ("Match Sound: pick a recording (e.g. a note bounced from Serum or Diva) and EEzy Synth builds a matching editable patch.");
        diceBtn.setTooltip ("Smart Randomize with the style chosen in Expert > Smart Tools");
        for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &easyButton, &expertButton, &importBtn, &matchBtn, &diceBtn, &view, &meters, &keys,
                                                                  &xSound, &xTone, &xEnv, &xMac, &xOut, &oscA, &oscB, &uni, &sub, &pfx, &mpeCard, &filt, &envA, &envF, &lfo, &mac, &matrix, &fx, &voice, &outX, &smart })
            content.addAndMakeVisible (c);
        keys.setAvailableRange (24, 108); keys.setScrollButtonsVisible (false); keys.setOctaveForMiddleC (4); keys.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::accent.withAlpha (0.6f));
        keys.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffe6e9ef)); keys.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff10131a));
        meters.showGr = false;
        setLookAndFeel (&lnf);
        setResizable (true, true); setResizeLimits (kW * 6 / 10, kH * 6 / 10, kW * 2, kH * 2); getConstrainer()->setFixedAspectRatio ((double) kW / kH);
        setSize (kW, kH); setEasy (proc.easyMode.load()); proc.scopeOn = true; startTimerHz (30);
    }
    ~SynthEditor() override { proc.scopeOn = false; stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) getHeight(), false)); g.fillAll();
        g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold)); g.setColour (col::text); g.drawText ("EEzy", 18, 12, 70, 32, juce::Justification::centredLeft);
        g.setGradientFill (juce::ColourGradient (col::accent, 84.0f, 0.0f, col::band[3], 190.0f, 0.0f, false)); g.drawText ("Synth", 82, 12, 110, 32, juce::Justification::centredLeft);
        g.setColour (col::dim); g.setFont (juce::FontOptions (11.0f)); g.drawText ("by lelanga", 168, 22, 90, 20, juce::Justification::centredLeft);
    }
    void resized() override
    {
        content.setBounds (0, 0, kW, kH); content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
        auto r = juce::Rectangle<int> (0, 0, kW, kH).reduced (12, 10);
        auto header = r.removeFromTop (40);
        expertButton.setBounds (header.removeFromRight (64).withSizeKeepingCentre (64, 30)); easyButton.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30));
        header.removeFromRight (12);
        diceBtn.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30)); header.removeFromRight (4);
        matchBtn.setBounds (header.removeFromRight (100).withSizeKeepingCentre (100, 30)); header.removeFromRight (4);
        importBtn.setBounds (header.removeFromRight (74).withSizeKeepingCentre (74, 30));
        auto pa = juce::Rectangle<int> (330, 5, 330, 30);
        prevButton.setBounds (pa.removeFromLeft (30)); nextButton.setBounds (pa.removeFromRight (30)); presetBox.setBounds (pa.reduced (6, 0));
        r.removeFromTop (6);
        { auto kb = r.removeFromBottom (easy ? 64 : 0); keys.setBounds (kb); keys.setKeyWidth (juce::jmax (4.0f, (float) kb.getWidth() / 50.0f)); } // C1..C8 = 50 white keys: always edge to edge
        if (easy) r.removeFromBottom (8);
        const int vizH = easy ? 200 : 150;
        auto viz = r.removeFromTop (vizH); r.removeFromTop (8);
        meters.setBounds (viz.removeFromRight (150)); viz.removeFromRight (8); view.setBounds (viz);
        if (easy) { auto top = r.removeFromTop ((r.getHeight() - 8) / 2); r.removeFromTop (8); row (top, { &xSound, &xTone, &xEnv }); row (r, { &xMac, &xOut }); }
        else
        {
            const int h = (r.getHeight() - 3 * 8) / 4;
            auto r1 = r.removeFromTop (h); r.removeFromTop (8); auto r2 = r.removeFromTop (h); r.removeFromTop (8); auto r3 = r.removeFromTop (h); r.removeFromTop (8);
            row (r1, { &oscA, &oscB, &uni, &sub }); row (r2, { &filt, &envA, &envF, &lfo }); row (r3, { &mac, &matrix, &fx }); row (r, { &voice, &pfx, &mpeCard, &outX, &smart });
            auto s = smart.content(); const int rh = s.getHeight() / 4;
            auto l1 = s.removeFromTop (rh); styleBox.setBounds (l1.removeFromLeft (l1.getWidth() / 2).reduced (2)); diceBtn2.setBounds (l1.reduced (2));
            auto l2 = s.removeFromTop (rh); diceLabel.setBounds (l2.removeFromLeft (46)); diceAmt.setBounds (l2.removeFromLeft (l2.getWidth() * 55 / 100)); autoMapBtn.setBounds (l2.reduced (2));
            auto l3 = s.removeFromTop (rh); snapA.setBounds (l3.removeFromLeft (l3.getWidth() / 2).reduced (2)); snapB.setBounds (l3.reduced (2));
            auto l4 = s.removeFromTop (rh); morphLabel.setBounds (l4.removeFromLeft (80)); morph.setBounds (l4);
        }
    }
    juce::Component& contentForQa() { return content; }
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override { if (files.size()) doImport (juce::File (files[0]), false); }

private:
    static constexpr int kW = 1400, kH = 880;
    bool easy = true;
    void row (juce::Rectangle<int> area, std::initializer_list<ui::Card*> cards)
    {
        const auto weight = [] (ui::Card* c)
        {
            if (auto* m = dynamic_cast<syui::MatrixCard*> (c)) { (void) m; return 9.5f; }
            if (c->title == "SMART TOOLS") return 5.0f;
            float w = 0.5f; for (auto* it : c->items) w += dynamic_cast<ui::Choice*> (it) ? 1.6f : 1.0f; return w;
        };
        float total = 0; for (auto* c : cards) total += weight (c);
        const float unit = (float) (area.getWidth() - 8 * ((int) cards.size() - 1)) / total; int k = 0;
        for (auto* c : cards) { const bool last = ++k == (int) cards.size(); auto a = last ? area : area.removeFromLeft (juce::roundToInt (unit * weight (c))); c->setBounds (a); if (! last) area.removeFromLeft (8); }
    }
    void addMacros (ui::Card& c, juce::AudioProcessorValueTreeState& s)
    {
        static const juce::Colour cc[4] = { col::band[1], col::band[2], col::band[7], col::band[4] };
        for (int i = 0; i < 4; ++i) c.add<ui::Knob> (s, "mac" + juce::String (i + 1), SynthProcessor::macroName (i), cc[i]);
    }
    void step (int d) { const int n = proc.getNumPrograms(); presetBox.setSelectedId ((proc.getCurrentProgram() + d + n) % n + 1, juce::sendNotificationSync); }
    void setEasy (bool e)
    {
        easy = e; proc.easyMode = e; easyButton.setToggleState (e, juce::dontSendNotification); expertButton.setToggleState (! e, juce::dontSendNotification);
        for (auto* c : { &xSound, &xTone, &xEnv, &xMac, &xOut }) c->setVisible (e);
        for (auto* c : { &oscA, &oscB, &uni, &sub, &pfx, &mpeCard, &filt, &envA, &envF, &lfo, &mac, &fx, &voice, &outX, &smart }) c->setVisible (! e);
        matrix.setVisible (! e); keys.setVisible (e); resized(); repaint();
    }
    void chooseFile (bool match)
    {
        chooser = std::make_unique<juce::FileChooser> (match ? "Pick a recording to match (WAV/AIFF/FLAC)" : "Import wavetable / sample / preset", juce::File(),
                                                       match ? "*.wav;*.aif;*.aiff;*.flac;*.ogg" : "*.wav;*.aif;*.aiff;*.flac;*.sfz;*.vital;*.h2p;*.fxp;*.fxb;*.SerumPreset");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, match] (const juce::FileChooser& fc)
        { if (fc.getResult().existsAsFile()) doImport (fc.getResult(), match); });
    }
    void doImport (const juce::File& f, bool match)
    {
        auto r = match ? [&f] { imp::Result x; imp::matchResult (x, f); return x; }() : imp::importFile (f);
        proc.applyImport (r);
        presetBox.setSelectedId (0, juce::dontSendNotification);
        juce::AlertWindow::showMessageBoxAsync (r.ok ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon,
                                                 (match ? "Match Sound: " : "Import: ") + f.getFileName() + (r.ok ? juce::String (" - fidelity ") + juce::String (juce::StringArray { "none", "low", "medium", "high" }[r.fidelity]) : juce::String()), r.report);
    }
    void timerCallback() override
    {
        view.tick();
        meters.update (proc.meters, juce::String (proc.voices.load()) + " voices | " + juce::String (proc.cpu.load(), 1) + "% CPU");
        const int cur = proc.importedName.isEmpty() ? proc.getCurrentProgram() + 1 : 0;
        if (presetBox.getSelectedId() != cur) presetBox.setSelectedId (cur, juce::dontSendNotification);
    }
    SynthProcessor& proc; ui::LookAndFeel lnf; juce::Component content; juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, easyButton { "Easy" }, expertButton { "Expert" }, importBtn { "Import..." }, matchBtn { "Match Sound..." }, diceBtn { "Dice" };
    syui::WaveView view; ui::IOMeters meters; juce::MidiKeyboardComponent keys; syui::MatrixCard matrix;
    ui::Card xSound, xTone, xEnv, xMac, xOut, oscA, oscB, uni, sub, pfx, mpeCard, filt, envA, envF, lfo, mac, fx, voice, outX, smart;
    juce::ComboBox styleBox; juce::TextButton diceBtn2 { "Smart Randomize" }, autoMapBtn { "Map Macros" }, snapA { "Store A" }, snapB { "Store B" };
    juce::Slider diceAmt, morph; juce::Label morphLabel, diceLabel; std::unique_ptr<juce::FileChooser> chooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthEditor)
};

juce::AudioProcessorEditor* SynthProcessor::createEditor() { ensureBuiltins(); return new SynthEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { auto* p = new SynthProcessor(); p->prepareBuffers (16384); return p; }
