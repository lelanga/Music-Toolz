#include "Plugin.h"
#include "Editor.h"

static const std::vector<kick::Sample>& builtins()
{
    static const std::vector<kick::Sample> v = []
    {
        std::vector<kick::Sample> out;
        juce::MemoryInputStream mi (kickbank::kData, kickbank::kSize, false);
        juce::GZIPDecompressorInputStream gz (&mi, false, juce::GZIPDecompressorInputStream::gzipFormat);
        juce::MemoryBlock raw;
        gz.readIntoMemoryBlock (raw);
        const auto* d = static_cast<const uint8_t*> (raw.getData());
        const auto u16 = [&] (size_t o) { return (uint16_t) (d[o] | (d[o + 1] << 8)); };
        const int n = u16 (0);
        size_t off = 2 + 2 * (size_t) n;
        for (int i = 0; i < n; ++i)
        {
            kick::Sample s;
            s.rate = kickbank::kRate; s.name = kickbank::kNames[i];
            const size_t len = u16 (2 + 2 * (size_t) i);
            uint16_t acc = 0;
            s.l.resize (len);
            for (size_t k = 0; k < len; ++k, off += 2) { acc = (uint16_t) (acc + u16 (off)); s.l[k] = (float) (int16_t) acc / 32768.0f; }
            s.f0 = kick::Core::detectF0 (s.l, s.rate);
            out.push_back (std::move (s));
        }
        return out;
    }();
    return v;
}

KickProcessor::KickProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", kp::layout())
{
    for (auto* id : { "smpSel", "sEnd", "sStart", "drop", "smpTune", "smpFollow", "align", "keyMode", "keyRoot", "keyScale", "smpStart" })
        apvts.addParameterListener (id, this);
    updateCurrent();
    startTimerHz (8);
}

KickProcessor::~KickProcessor()
{
    stopTimer();
    for (auto* id : { "smpSel", "sEnd", "sStart", "drop", "smpTune", "smpFollow", "align", "keyMode", "keyRoot", "keyScale", "smpStart" })
        apvts.removeParameterListener (id, this);
}

bool KickProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (l.getMainInputChannelSet().isDisabled() || l.getMainInputChannelSet() == juce::AudioChannelSet::stereo());
}

void KickProcessor::parameterChanged (const juce::String& id, float)
{
    if (id == "smpSel") updateCurrent();
    alignDirty = true;
}

void KickProcessor::timerCallback()
{
    if (! alignDirty.exchange (false)) return;
    if (apvts.getRawParameterValue ("align")->load() < 0.5f) { alignPol = 1.0f; alignMs = 0.0f; return; }
    const auto r = kick::Core::computeAlign (kp::read (apvts), cur.load());
    alignPol = r.first; alignMs = r.second;
}

void KickProcessor::updateCurrent()
{
    const int sel = (int) apvts.getRawParameterValue ("smpSel")->load();
    const auto& b = builtins();
    cur = sel <= 0 ? nullptr : sel == 1 ? user.load() : (sel - 2 < (int) b.size() ? &b[(size_t) sel - 2] : nullptr);
}

void KickProcessor::setUser (std::unique_ptr<kick::Sample> s, juce::MemoryBlock pcm)
{
    user = s.get();
    retained.push_back (std::move (s));
    if (retained.size() > 12) retained.erase (retained.begin());
    userPcm = std::move (pcm);
    updateCurrent();
    alignDirty = true;
}

bool KickProcessor::loadUserFile (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr || rd->lengthInSamples < 64) return false;
    const int n = (int) std::min ((int64_t) rd->lengthInSamples, (int64_t) (rd->sampleRate * 3.0));
    juce::AudioBuffer<float> b ((int) juce::jmax (1u, rd->numChannels), n);
    rd->read (&b, 0, n, 0, true, true);
    auto s = std::make_unique<kick::Sample>();
    s->rate = rd->sampleRate;
    s->name = f.getFileNameWithoutExtension();
    s->l.resize ((size_t) n);
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        float v = 0.0f;
        for (int c = 0; c < b.getNumChannels(); ++c) v += b.getSample (c, i);
        v /= (float) b.getNumChannels();
        s->l[(size_t) i] = v; peak = juce::jmax (peak, std::abs (v));
    }
    if (peak < 1.0e-4f) return false;
    size_t start = 0;
    while (start + 1 < s->l.size() && std::abs (s->l[start]) < 0.02f * peak) ++start;
    start = start > 8 ? start - 8 : 0;
    s->l.erase (s->l.begin(), s->l.begin() + (long) start);
    const size_t keep = (size_t) (s->rate * 1.5);
    if (s->l.size() > keep) s->l.resize (keep);
    const size_t fade = (size_t) std::min<size_t> (s->l.size() / 4, (size_t) (s->rate * 0.01));
    for (size_t i = 0; i < fade; ++i) s->l[s->l.size() - 1 - i] *= (float) i / (float) fade;
    const float g = 0.9f / peak;
    juce::MemoryBlock pcm (s->l.size() * 2);
    auto* o = static_cast<int16_t*> (pcm.getData());
    for (size_t i = 0; i < s->l.size(); ++i) { s->l[i] *= g; o[i] = (int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, s->l[i]) * 32767.0f); }
    s->f0 = kick::Core::detectF0 (s->l, s->rate);
    setUser (std::move (s), std::move (pcm));
    return true;
}

void KickProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    if (buf.getNumChannels() < 2) { buf.clear(); midi.clear(); return; }
    const bool hasIn = getTotalNumInputChannels() > 0;
    float* L = buf.getWritePointer (0);
    float* R = buf.getWritePointer (1);

    auto cp = kp::read (apvts);
    const auto al = alignment();
    cp.subPol = al.first;
    cp.subDelayMs = juce::jmax (0.0f, al.second);
    cp.smpDelayMs = juce::jmax (0.0f, -al.second);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) cp.beatMs = (float) juce::jlimit (150.0, 3000.0, 60000.0 / *bpm);
    core.setSample (cur.load());
    core.setParams (cp);

    const bool wantMidi = cp.trig != 1;
    const bool aud = audition.exchange (0) != 0;
    if (! hasIn && ! core.isActive() && midi.isEmpty() && ! aud && quietBlocks > 2)
    {
        buf.clear();
        if (editorsOpen > 0) { meters.outL = 0.0f; meters.outR = 0.0f; }
        return;
    }
    if (aud) core.trigger (1.0f, 36);

    float pl = 0, pr = 0, ol = 0, orr = 0;
    int pos = 0;
    const auto run = [&] (int end)
    {
        if (end <= pos) return;
        float a, b, c, d;
        core.process (hasIn ? L + pos : nullptr, hasIn ? R + pos : nullptr, L + pos, R + pos, end - pos, a, c, b, d);
        pl = juce::jmax (pl, a); pr = juce::jmax (pr, b); ol = juce::jmax (ol, c); orr = juce::jmax (orr, d);
        pos = end;
    };
    for (const auto m : midi)
    {
        run (juce::jlimit (0, n, m.samplePosition));
        const auto msg = m.getMessage();
        if (msg.isNoteOn() && wantMidi) core.trigger (msg.getFloatVelocity(), msg.getNoteNumber());
    }
    run (n);
    midi.clear();
    quietBlocks = (ol + orr < 1.0e-6f && ! core.isActive()) ? quietBlocks + 1 : 0;
    if (editorsOpen > 0)
    {
        eezy::peakStore (meters.inL, pl); eezy::peakStore (meters.inR, pr);
        eezy::peakStore (meters.outL, ol); eezy::peakStore (meters.outR, orr);
    }
}

void KickProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
    program = i;
    kp::applyPreset (apvts, kickpresets::kList[i].values);
    updateCurrent();
    alignDirty = true;
}

void KickProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", program, nullptr);
    state.setProperty ("easy", easyMode.load(), nullptr);
    if (auto* u = user.load())
    {
        state.setProperty ("usrName", u->name, nullptr);
        state.setProperty ("usrRate", u->rate, nullptr);
        state.setProperty ("usrPcm", userPcm.toBase64Encoding(), nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void KickProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    program = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    easyMode = (bool) tree.getProperty ("easy", true);
    const auto b64 = tree.getProperty ("usrPcm").toString();
    juce::MemoryBlock pcm;
    if (b64.isNotEmpty() && pcm.fromBase64Encoding (b64) && pcm.getSize() >= 128)
    {
        auto s = std::make_unique<kick::Sample>();
        s->rate = juce::jlimit (8000.0, 192000.0, (double) tree.getProperty ("usrRate", 44100.0));
        s->name = tree.getProperty ("usrName").toString();
        const auto* i16 = static_cast<const int16_t*> (pcm.getData());
        s->l.resize (pcm.getSize() / 2);
        for (size_t k = 0; k < s->l.size(); ++k) s->l[k] = (float) i16[k] / 32768.0f;
        s->f0 = kick::Core::detectF0 (s->l, s->rate);
        setUser (std::move (s), std::move (pcm));
    }
    apvts.replaceState (tree);
    updateCurrent();
    alignDirty = true;
}

juce::AudioProcessorEditor* KickProcessor::createEditor() { return new KickEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KickProcessor(); }
