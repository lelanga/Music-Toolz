#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryPresets.h"

using namespace ff;

FourfoldProcessor::FourfoldProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FourfoldFM", createLayout())
{
    const auto get = [this] (const juce::String& s)
    {
        auto* p = apvts.getRawParameterValue (s);
        jassert (p != nullptr);
        return p;
    };

    for (int op = 1; op <= kNumOps; ++op)
        opParams[(size_t) op - 1] = { get (opId (op, "ratio")), get (opId (op, "fine")), get (opId (op, "level")), get (opId (op, "vel")),
                                      get (opId (op, "attack")), get (opId (op, "decay")), get (opId (op, "sustain")), get (opId (op, "release")) };

    pAlgo = get (id::algorithm);   pFeedback = get (id::feedback); pVoices = get (id::voices);  pMode = get (id::mode);
    pGlide = get (id::glide);      pBend = get (id::bendRange);    pFltType = get (id::fltType); pCutoff = get (id::cutoff);
    pRes = get (id::resonance);    pDlyTime = get (id::dlyTime);   pDlyFb = get (id::dlyFb);    pDlyMix = get (id::dlyMix);
    pRevSize = get (id::revSize);  pRevDamp = get (id::revDamp);   pRevMix = get (id::revMix);  pGain = get (id::gain);
    pCeiling = get (id::ceiling);

    monoNoteStack.ensureStorageAllocated (128);
    setCurrentProgram (0);
}

bool FourfoldProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void FourfoldProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    const auto maxBlock = juce::jmax (1, samplesPerBlock);
    monoBuffer.setSize (1, maxBlock, false, false, true);

    for (auto& v : voices) v.prepare (sr);
    sustainedByPedal.fill (false);
    monoNoteStack.clearQuick();

    const juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 2 };
    filter.prepare (spec);
    filter.reset();
    cutoff.reset (sr, 0.03);
    cutoff.setCurrentAndTargetValue (pCutoff->load());

    delay.prepare (sr, maxBlock);
    reverb.setSampleRate (sr);
    reverb.reset();

    outGain.prepare (spec);
    outGain.setRampDurationSeconds (0.03);
    limiter.prepare (spec);
    limiter.setRelease (80.0f);
}

void FourfoldProcessor::updateSnapshot()
{
    for (size_t i = 0; i < (size_t) kNumOps; ++i)
    {
        const auto& p = opParams[i];
        auto& o = patch.ops[i];
        o.ratio = p.ratio->load();
        o.fineMul = std::pow (2.0f, p.fine->load() / 1200.0f);
        o.level = p.level->load();
        o.velSens = p.vel->load();
        o.env = { p.attack->load(), p.decay->load(), p.sustain->load(), p.release->load() };
    }
    patch.algo = &algorithms()[(size_t) juce::jlimit (0, 7, (int) pAlgo->load())];
    patch.feedback = pFeedback->load();

    const auto newMode = (VoiceMode) juce::jlimit (0, 2, (int) pMode->load());
    if (newMode != mode) { mode = newMode; allVoicesOff(); }

    const int newCount = juce::jlimit (1, kMaxVoices, (int) pVoices->load());
    if (newCount < numVoices)
        for (int i = newCount; i < kMaxVoices; ++i) voices[(size_t) i].release();
    numVoices = newCount;

    bendRatio = std::pow (2.0f, bendNormalised * pBend->load() / 12.0f);
}

void FourfoldProcessor::allVoicesOff()
{
    for (auto& v : voices) v.release();
    sustainedByPedal.fill (false);
    monoNoteStack.clearQuick();
}

void FourfoldProcessor::noteOn (int note, float velocity)
{
    lastVelocity = velocity;

    if (mode != VoiceMode::poly)
    {
        monoNoteStack.removeFirstMatchingValue (note);
        monoNoteStack.add (note);
        auto& v = voices[0];
        const bool retrigger = mode == VoiceMode::mono || ! v.isHeld();
        v.start (note, velocity, retrigger, pGlide->load(), ++noteStamp);
        return;
    }

    // Poly: reuse a voice already on this note, else a free one, else steal (released first, then oldest).
    int chosen = -1;
    for (int i = 0; i < numVoices && chosen < 0; ++i)
        if (voices[(size_t) i].isActive() && voices[(size_t) i].getNote() == note) chosen = i;
    for (int i = 0; i < numVoices && chosen < 0; ++i)
        if (! voices[(size_t) i].isActive()) chosen = i;
    if (chosen < 0)
    {
        uint64_t oldest = UINT64_MAX;
        bool foundReleased = false;
        for (int i = 0; i < numVoices; ++i)
        {
            const auto& v = voices[(size_t) i];
            const bool released = ! v.isHeld();
            if ((released && ! foundReleased) || (released == foundReleased && v.getAge() < oldest))
            {
                chosen = i; oldest = v.getAge(); foundReleased = foundReleased || released;
            }
        }
    }
    sustainedByPedal[(size_t) chosen] = false;
    voices[(size_t) chosen].start (note, velocity, true, 0.0f, ++noteStamp);
}

void FourfoldProcessor::noteOff (int note)
{
    if (mode != VoiceMode::poly)
    {
        monoNoteStack.removeFirstMatchingValue (note);
        auto& v = voices[0];
        if (v.getNote() != note || ! v.isHeld()) return;
        if (monoNoteStack.isEmpty()) v.release();
        else v.start (monoNoteStack.getLast(), lastVelocity, mode == VoiceMode::mono, pGlide->load(), ++noteStamp);
        return;
    }

    for (int i = 0; i < kMaxVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        if (v.isHeld() && v.getNote() == note)
        {
            if (sustainPedal) sustainedByPedal[(size_t) i] = true;
            else v.release();
        }
    }
}

void FourfoldProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())            noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())      noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
    {
        bendNormalised = juce::jlimit (-1.0f, 1.0f, (float) (m.getPitchWheelValue() - 8192) / 8192.0f);
        bendRatio = std::pow (2.0f, bendNormalised * pBend->load() / 12.0f);
    }
    else if (m.isSustainPedalOn())  sustainPedal = true;
    else if (m.isSustainPedalOff())
    {
        sustainPedal = false;
        for (int i = 0; i < kMaxVoices; ++i)
            if (std::exchange (sustainedByPedal[(size_t) i], false)) voices[(size_t) i].release();
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        allVoicesOff();
        if (m.isAllSoundOff()) for (auto& v : voices) v.reset();
    }
}

void FourfoldProcessor::renderVoices (float* out, int numSamples)
{
    for (auto& v : voices)
        if (v.isActive()) v.render (patch, bendRatio, out, numSamples);
}

void FourfoldProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2 || numSamples == 0) return;

    if (monoBuffer.getNumSamples() < numSamples) // host exceeded the announced block size
        monoBuffer.setSize (1, numSamples, false, false, true);
    monoBuffer.clear (0, 0, numSamples);
    auto* mono = monoBuffer.getWritePointer (0);

    updateSnapshot();

    // Sample-accurate MIDI: render up to each event, then apply it.
    int pos = 0;
    for (const auto meta : midi)
    {
        const int evPos = juce::jlimit (0, numSamples, meta.samplePosition);
        if (evPos > pos) { renderVoices (mono + pos, evPos - pos); pos = evPos; }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples) renderVoices (mono + pos, numSamples - pos);

    buffer.copyFrom (0, 0, mono, numSamples, 0.35f);
    buffer.copyFrom (1, 0, mono, numSamples, 0.35f);

    // Global filter (cutoff updated every 32 samples, smoothed).
    const int type = (int) pFltType->load();
    filter.setType (type == 0 ? juce::dsp::StateVariableTPTFilterType::lowpass
                  : type == 1 ? juce::dsp::StateVariableTPTFilterType::bandpass
                              : juce::dsp::StateVariableTPTFilterType::highpass);
    filter.setResonance (0.5f * std::pow (20.0f, pRes->load()));
    cutoff.setTargetValue (juce::jmin (pCutoff->load(), (float) sampleRate * 0.45f));
    for (int start = 0; start < numSamples; start += 32)
    {
        const int n = juce::jmin (32, numSamples - start);
        filter.setCutoffFrequency (cutoff.skip (n));
        juce::dsp::AudioBlock<float> block (buffer);
        auto sub = block.getSubBlock ((size_t) start, (size_t) n);
        filter.process (juce::dsp::ProcessContextReplacing<float> (sub));
    }

    delay.process (buffer, pDlyTime->load(), pDlyFb->load(), pDlyMix->load());

    const float revMix = pRevMix->load();
    juce::Reverb::Parameters rp;
    rp.roomSize = pRevSize->load();
    rp.damping = pRevDamp->load();
    rp.wetLevel = revMix;
    rp.dryLevel = 1.0f - 0.5f * revMix;
    rp.width = 1.0f;
    reverb.setParameters (rp);
    if (revMix > 0.0f)
        reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples);

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    outGain.setGainDecibels (pGain->load());
    outGain.process (ctx);
    const float ceilingDb = pCeiling->load();
    limiter.setThreshold (ceilingDb);
    limiter.process (ctx);
    // dsp::Limiter can overshoot its threshold on fast transients; enforce the ceiling exactly.
    const float ceilingGain = juce::Decibels::decibelsToGain (ceilingDb);
    for (int c = 0; c < 2; ++c)
        juce::FloatVectorOperations::clip (buffer.getWritePointer (c), buffer.getReadPointer (c), -ceilingGain, ceilingGain, numSamples);
}

// ---- Programs ---------------------------------------------------------------
int FourfoldProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String FourfoldProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void FourfoldProcessor::setCurrentProgram (int index)
{
    const auto& presets = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return;

    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    for (const auto& v : presets[(size_t) index].values)
    {
        auto* rp = apvts.getParameter (v.id);
        jassert (rp != nullptr); // preset refers to an unknown parameter
        if (rp != nullptr) rp->setValueNotifyingHost (rp->convertTo0to1 (v.value));
    }
    currentProgram = index;
}

// ---- State ------------------------------------------------------------------
void FourfoldProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void FourfoldProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    apvts.replaceState (tree);
}

juce::AudioProcessorEditor* FourfoldProcessor::createEditor() { return new FourfoldEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FourfoldProcessor(); }
