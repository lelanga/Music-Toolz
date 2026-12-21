#include "Plugin.h"
#include "Editor.h"

LogDrumProcessor::LogDrumProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", lp::layout())
{
    core.prepare (rate);
}

void LogDrumProcessor::prepareToPlay (double sr, int)
{
    rate = sr;
    core.prepare (sr);
    keyboard.reset();
    patCount = 0; patNote = -1; clockRunning = false; expectPpq = -1; quietBlocks = 0;
}

void LogDrumProcessor::setUser (std::unique_ptr<ld::Sample> s)
{
    user = s.get();
    retained.push_back (std::move (s));
    if (retained.size() > 12) retained.erase (retained.begin()); // the audio thread only ever sees the newest few
}

void LogDrumProcessor::clearSample()
{
    user = nullptr;
    if (auto* q = apvts.getParameter ("smpLvl")) q->setValueNotifyingHost (0.0f);
}

limp::Result LogDrumProcessor::importFile (const juce::File& f)
{
    auto r = limp::importFile (f);
    if (! r.ok) return r;
    lp::applyValues (apvts, r.base);
    for (auto& [id, v] : r.vals)
        if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v));
    if (r.sample != nullptr) setUser (std::move (r.sample));
    else user = nullptr;
    patch = r.name;
    return r;
}

bool LogDrumProcessor::savePreset (const juce::File& f, const juce::String& name)
{
    juce::XmlElement x ("EEzyLogDrum");
    x.setAttribute ("name", name);
   #ifdef JucePlugin_VersionString
    x.setAttribute ("version", JucePlugin_VersionString);
   #endif
    x.setAttribute ("values", lp::currentValues (apvts));
    patch = name;
    return x.writeTo (f);
}

void LogDrumProcessor::randomize (juce::Random& rnd)
{
    struct R { const char* id; float lo, hi; float chanceZero; };
    static const R table[] = {
        { "shape", 0, 0.6f, 0.3f }, { "sub", 0.2f, 0.8f, 0 }, { "fmAmt", 0.1f, 0.6f, 0 }, { "fmDec", 30, 250, 0 }, { "wood", 0, 0.5f, 0.3f },
        { "woodDec", 20, 120, 0 }, { "pDrop", 4, 16, 0 }, { "pTime", 10, 80, 0 }, { "bend", -3, 1, 0.7f }, { "bendTime", 150, 800, 0 },
        { "glide", 40, 200, 0 }, { "aA", 0.1f, 3, 0 }, { "aD", 200, 800, 0 }, { "knock", 0.1f, 0.55f, 0 }, { "knockHz", 800, 3500, 0 },
        { "knockDec", 3, 20, 0 }, { "cutoff", 2000, 14000, 0 }, { "res", 0, 0.4f, 0 }, { "fEnv", 0, 0.5f, 0.2f }, { "fDec", 40, 300, 0 },
        { "talk", 0.3f, 0.8f, 0.7f }, { "talkTime", 100, 400, 0 }, { "drive", 0, 0.5f, 0.2f },
    };
    for (const auto& t : table)
    {
        const auto* d = lp::find (t.id);
        float v = 0.0f;
        if (rnd.nextFloat() >= t.chanceZero)
            v = d->kind == lp::logr ? t.lo * std::pow (t.hi / t.lo, rnd.nextFloat()) : t.lo + (t.hi - t.lo) * rnd.nextFloat();
        else if (d->kind == lp::logr) v = t.lo;
        if (auto* q = apvts.getParameter (t.id)) q->setValueNotifyingHost (q->convertTo0to1 (v));
    }
    static const float ratios[] = { 1, 2, 2, 3, 4 };
    if (auto* q = apvts.getParameter ("fmRatio")) q->setValueNotifyingHost (q->convertTo0to1 (ratios[rnd.nextInt (5)]));
    if (auto* q = apvts.getParameter ("drvType")) q->setValueNotifyingHost (q->convertTo0to1 ((float) (rnd.nextFloat() < 0.6f ? 0 : rnd.nextInt (3))));
    patch = "Random " + juce::String (rnd.nextInt (900) + 100);
}

void LogDrumProcessor::stepPattern (long k, const ld::Params& cp)
{
    const auto& pats = ld::patterns();
    if (patCount <= 0 || cp.pattern < 1 || cp.pattern > (int) pats.size()) return;
    const auto& st = pats[(size_t) cp.pattern - 1][(size_t) (k % 16)];
    if (! st.on) return;
    const int note = juce::jlimit (0, 127, patHeld[(size_t) patCount - 1] + st.semi);
    if (patNote >= 0) core.noteOff (patNote);
    core.noteOn (note, patVel * (st.accent ? 1.0f : 0.78f), st.slide);
    patNote = note;
}

void LogDrumProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    if (buf.getNumChannels() < 2) { buf.clear(); midi.clear(); return; }
    for (int c = 2; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    keyboard.processNextMidiBuffer (midi, 0, n, true);

    auto cp = lp::read (apvts);
    double bpm = 112.0, ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (30.0, 300.0, *b);
            if (auto q = pos->getPpqPosition()) { ppq = *q; playing = pos->getIsPlaying(); }
        }
    cp.bpm = (float) bpm;
    core.setSample (user.load());
    core.setParams (cp);

    const bool aud = audition.exchange (0) != 0;
    const bool patOn = cp.pattern > 0;
    if (! patOn && (patNote >= 0 || clockRunning)) { if (patNote >= 0) core.noteOff (patNote); patNote = -1; patCount = 0; clockRunning = false; }
    const int quietLimit = core.echoTail() ? (int) (3.0 * rate / juce::jmax (1, n)) + 1 : 2;
    if (! core.isActive() && midi.isEmpty() && ! aud && ! clockRunning && quietBlocks > quietLimit)
    {
        buf.clear();
        if (editorsOpen > 0) { meters.outL = 0.0f; meters.outR = 0.0f; }
        expectPpq = -1;
        return;
    }

    static const double rates[3] = { 0.25, 0.5, 1.0 / 6.0 };
    const double stepBeats = rates[juce::jlimit (0, 2, cp.patRate)];
    const double swingOff = cp.patRate == 2 ? 0.0 : cp.swing * 0.33 * stepBeats;
    const double spb = 60.0 / bpm * rate;
    const auto tOf = [stepBeats, swingOff] (long k) { return (double) k * stepBeats + ((k & 1) ? swingOff : 0.0); };
    const auto kFrom = [&tOf, stepBeats] (double q) { long k = (long) std::floor (q / stepBeats); while (tOf (k) < q - 1.0e-9) ++k; return k; };
    if (patOn && clockRunning && playing && std::abs (ppq - expectPpq) > 1.0e-3) { clockPpq = ppq; nextK = kFrom (ppq); } // host located/looped

    float* L = buf.getWritePointer (0);
    float* R = buf.getWritePointer (1);
    float pp = 0, ol = 0, orr = 0;
    int pos = 0;
    const auto render = [&] (int end)
    {
        if (end <= pos) return;
        float a, b, c;
        core.process (L + pos, R + pos, end - pos, a, b, c);
        pp = juce::jmax (pp, a); ol = juce::jmax (ol, b); orr = juce::jmax (orr, c);
        if (clockRunning) clockPpq += (end - pos) / spb;
        pos = end;
    };
    const auto runTo = [&] (int end)
    {
        while (clockRunning && pos < end)
        {
            const double tk = tOf (nextK), dt = (tk - clockPpq) * spb;
            if (dt >= end - pos) break;
            render (pos + juce::jmax (0, (int) std::ceil (dt - 1.0e-6)));
            clockPpq = tk;
            stepPattern (nextK++, cp);
        }
        render (end);
    };

    if (aud) { core.noteOn (45, 0.9f); core.noteOff (45); }
    for (const auto m : midi)
    {
        runTo (juce::jlimit (0, n, m.samplePosition));
        const auto msg = m.getMessage();
        if (msg.isNoteOn())
        {
            if (patOn)
            {
                if (patCount < (int) patHeld.size()) patHeld[(size_t) patCount++] = msg.getNoteNumber();
                patVel = msg.getFloatVelocity();
                if (! clockRunning)
                {
                    clockRunning = true;
                    if (playing) { clockPpq = ppq + pos / spb; nextK = kFrom (clockPpq); }
                    else { clockPpq = 0; nextK = 0; }
                }
            }
            else core.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
        }
        else if (msg.isNoteOff())
        {
            if (patOn)
            {
                int w = 0;
                for (int i = 0; i < patCount; ++i) if (patHeld[(size_t) i] != msg.getNoteNumber()) patHeld[(size_t) w++] = patHeld[(size_t) i];
                patCount = w;
                if (patCount == 0) { if (patNote >= 0) core.noteOff (patNote); patNote = -1; clockRunning = false; }
            }
            else core.noteOff (msg.getNoteNumber());
        }
        else if (msg.isPitchWheel()) core.setPitchBend ((float) (msg.getPitchWheelValue() - 8192) / 8192.0f);
        else if (msg.isControllerOfType (1)) core.setModWheel ((float) msg.getControllerValue() / 127.0f);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) { core.allNotesOff(); patCount = 0; patNote = -1; clockRunning = false; }
    }
    runTo (n);
    midi.clear();
    expectPpq = playing ? ppq + n / spb : -1;
    quietBlocks = (ol + orr < 1.0e-6f && ! core.isActive()) ? quietBlocks + 1 : 0;
    if (editorsOpen > 0)
    {
        eezy::peakStore (meters.inL, pp); eezy::peakStore (meters.inR, pp);
        eezy::peakStore (meters.outL, ol); eezy::peakStore (meters.outR, orr);
        lastPitch = core.pitchOfVoice0();
    }
}

void LogDrumProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
    program = i;
    lp::applyValues (apvts, lp::presets()[(size_t) i].values);
    patch = lp::presets()[(size_t) i].name;
}

void LogDrumProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", program, nullptr);
    state.setProperty ("easy", easyMode.load(), nullptr);
    state.setProperty ("patch", patch, nullptr);
    if (auto* u = user.load())
    {
        juce::MemoryBlock pcm (u->d.size() * 2);
        auto* o = static_cast<int16_t*> (pcm.getData());
        for (size_t i = 0; i < u->d.size(); ++i) o[i] = (int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, u->d[i]) * 32767.0f);
        state.setProperty ("usrName", u->name, nullptr);
        state.setProperty ("usrRate", u->rate, nullptr);
        state.setProperty ("usrRoot", u->rootHz, nullptr);
        state.setProperty ("usrPcm", pcm.toBase64Encoding(), nullptr);
    }
    else
        for (auto* k : { "usrName", "usrRate", "usrRoot", "usrPcm" }) state.removeProperty (k, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void LogDrumProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    program = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    easyMode = (bool) tree.getProperty ("easy", true);
    patch = tree.getProperty ("patch", lp::presets()[(size_t) program].name).toString();
    const auto b64 = tree.getProperty ("usrPcm").toString();
    juce::MemoryBlock pcm;
    if (b64.isNotEmpty() && pcm.fromBase64Encoding (b64) && pcm.getSize() >= 128)
    {
        auto s = std::make_unique<ld::Sample>();
        s->rate = juce::jlimit (8000.0, 192000.0, (double) tree.getProperty ("usrRate", 44100.0));
        s->rootHz = juce::jlimit (0.0f, 2000.0f, (float) (double) tree.getProperty ("usrRoot", 0.0));
        s->name = tree.getProperty ("usrName").toString();
        const auto* i16 = static_cast<const int16_t*> (pcm.getData());
        s->d.resize (juce::jmin ((size_t) (s->rate * 3.0), pcm.getSize() / 2));
        for (size_t k = 0; k < s->d.size(); ++k) s->d[k] = (float) i16[k] / 32768.0f;
        setUser (std::move (s));
    }
    else user = nullptr;
    apvts.replaceState (tree);
}

juce::AudioProcessorEditor* LogDrumProcessor::createEditor() { return new LogDrumEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LogDrumProcessor(); }
