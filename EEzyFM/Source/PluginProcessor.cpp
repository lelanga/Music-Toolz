#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryPresets.h"

using namespace ez;

EEzyProcessor::EEzyProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EEzyFM", createLayout())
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

    pAlgo = get (id::algorithm);   pFeedback = get (id::feedback); pVoices = get (id::voices);    pMode = get (id::mode);
    pGlide = get (id::glide);      pBend = get (id::bendRange);    pFltType = get (id::fltType);   pCutoff = get (id::cutoff);
    pRes = get (id::resonance);    pDlyTime = get (id::dlyTime);   pDlyFb = get (id::dlyFb);      pDlyMix = get (id::dlyMix);
    pRevSize = get (id::revSize);  pRevDamp = get (id::revDamp);   pRevMix = get (id::revMix);    pGain = get (id::gain);
    pWidth = get (id::width);      pAutoLevel = get (id::autoLevel);
    pCeiling = get (id::ceiling);  pSatDrive = get (id::satDrive); pSatMix = get (id::satMix);    pChRate = get (id::chRate);
    pChDepth = get (id::chDepth);  pChMix = get (id::chMix);       pMpeOn = get (id::mpeOn);      pMpeBend = get (id::mpeBend);
    pMpePress = get (id::mpePress); pMpeTimbre = get (id::mpeTimbre);

    monoNoteStack.ensureStorageAllocated (128);
    setCurrentProgram (0);
}

bool EEzyProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void EEzyProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    levelSm.reset (sr, 0.15); levelSm.setCurrentAndTargetValue (1.0f);
    widthSm.reset (sr, 0.03); widthSm.setCurrentAndTargetValue (pWidth->load());
    const auto maxBlock = juce::jmax (1, samplesPerBlock);
    monoBuffer.setSize (1, maxBlock, false, false, true);

    for (auto& v : voices) v.prepare (sr);
    sustainedByPedal.fill (false);
    monoNoteStack.clearQuick();
    resetChannels();
    lastNoteHz = 0.0f;

    const juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 2 };
    filter.prepare (spec);
    filter.reset();
    cutoff.reset (sr, 0.03);
    cutoff.setCurrentAndTargetValue (pCutoff->load());

    chorus.prepare (spec);
    chorus.setCentreDelay (8.0f);
    chorus.setFeedback (0.0f);

    delay.prepare (sr, maxBlock);
    reverb.setSampleRate (sr);
    reverb.reset();

    outGain.prepare (spec);
    outGain.setRampDurationSeconds (0.03);
    limiter.prepare (spec);
    limiter.setRelease (80.0f);
}

void EEzyProcessor::resetChannels()
{
    for (auto& c : channels) c = {};
}

void EEzyProcessor::updateSnapshot()
{
    for (size_t i = 0; i < (size_t) kNumOps; ++i)
    {
        const auto& p = opParams[i];
        auto& o = patch.ops[i];
        o.ratio = p.ratio->load();
        o.fineMul = std::exp2 (p.fine->load() / 1200.0f);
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

    const bool newMpe = pMpeOn->load() > 0.5f;
    if (newMpe != mpeEnabled) { mpeEnabled = newMpe; resetChannels(); }
    globalBendRange = pBend->load();
    mpeBendRange = pMpeBend->load();
    pressureAmt = pMpePress->load();
    timbreAmt = pMpeTimbre->load();
}

NoteExpression EEzyProcessor::expressionFor (int channel) const noexcept
{
    // Channel 1 is the MPE master (zone-wide) channel; with MPE off every channel acts globally.
    const auto& master = channels[1];
    float semis = master.bendSemis * globalBendRange;
    float pressure = master.pressure, timbre = master.timbre;
    if (isMemberChannel (channel))
    {
        const auto& c = channels[(size_t) channel];
        semis += c.bendSemis * mpeBendRange;
        pressure = juce::jmax (pressure, c.pressure);
        timbre = c.timbre;
    }
    else if (! mpeEnabled)
    {
        const auto& c = channels[(size_t) channel];
        semis = c.bendSemis * globalBendRange;
        pressure = c.pressure;
        timbre = c.timbre;
    }

    NoteExpression ex;
    ex.pitchRatio = semis == 0.0f ? 1.0f : std::exp2 (semis / 12.0f);
    ex.brightness = juce::jmax (0.0f, 1.0f + pressureAmt * pressure + timbreAmt * (timbre - 0.5f) * 2.0f);
    return ex;
}

void EEzyProcessor::allVoicesOff()
{
    for (auto& v : voices) v.release();
    sustainedByPedal.fill (false);
    monoNoteStack.clearQuick();
}

void EEzyProcessor::noteOn (int note, int channel, float velocity)
{
    lastVelocity = velocity;
    lastChannel = channel;
    const float glide = pGlide->load();

    if (mode != VoiceMode::poly)
    {
        monoNoteStack.removeFirstMatchingValue (note);
        monoNoteStack.add (note);
        auto& v = voices[0];
        const bool retrigger = mode == VoiceMode::mono || ! v.isHeld();
        v.start (note, channel, velocity, retrigger, glide, lastNoteHz, ++noteStamp);
        lastNoteHz = 440.0f * std::exp2 ((float) (note - 69) / 12.0f);
        return;
    }

    // Poly: reuse a voice already on this note+channel, else a free one, else steal (released first, then oldest).
    int chosen = -1;
    for (int i = 0; i < numVoices && chosen < 0; ++i)
        if (voices[(size_t) i].isActive() && voices[(size_t) i].getNote() == note && voices[(size_t) i].getChannel() == channel) chosen = i;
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
    voices[(size_t) chosen].start (note, channel, velocity, true, glide, lastNoteHz, ++noteStamp); // poly portamento
    lastNoteHz = 440.0f * std::exp2 ((float) (note - 69) / 12.0f);
}

void EEzyProcessor::noteOff (int note, int channel)
{
    if (mode != VoiceMode::poly)
    {
        monoNoteStack.removeFirstMatchingValue (note);
        auto& v = voices[0];
        if (v.getNote() != note || ! v.isHeld()) return;
        if (monoNoteStack.isEmpty()) v.release();
        else v.start (monoNoteStack.getLast(), lastChannel, lastVelocity, mode == VoiceMode::mono, pGlide->load(), 0.0f, ++noteStamp);
        return;
    }

    for (int i = 0; i < kMaxVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        if (v.isHeld() && v.getNote() == note && (! mpeEnabled || v.getChannel() == channel))
        {
            if (sustainPedal) sustainedByPedal[(size_t) i] = true;
            else v.release();
        }
    }
}

void EEzyProcessor::handleMidi (const juce::MidiMessage& m)
{
    const int ch = juce::jlimit (1, 16, m.getChannel());
    auto& cs = channels[(size_t) ch];

    if (m.isNoteOn())            noteOn (m.getNoteNumber(), ch, m.getFloatVelocity());
    else if (m.isNoteOff())      noteOff (m.getNoteNumber(), ch);
    else if (m.isPitchWheel())   cs.bendSemis = juce::jlimit (-1.0f, 1.0f, (float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure()) cs.pressure = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())   cs.pressure = (float) m.getAfterTouchValue() / 127.0f;
    else if (m.isController() && m.getControllerNumber() == 74) cs.timbre = (float) m.getControllerValue() / 127.0f;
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

void EEzyProcessor::renderVoices (float* out, int numSamples)
{
    for (auto& v : voices)
        if (v.isActive()) v.render (patch, expressionFor (v.getChannel()), out, numSamples);
}

void EEzyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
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

    int count = 0;
    for (const auto& v : voices) count += v.isActive() ? 1 : 0;
    activeVoices = count;

    buffer.copyFrom (0, 0, mono, numSamples, 0.35f);
    buffer.copyFrom (1, 0, mono, numSamples, 0.35f);

    saturator.process (buffer, pSatDrive->load(), pSatMix->load());

    // Global filter (cutoff updated every 32 samples, smoothed). Skipped when fully open low-pass.
    const int type = (int) pFltType->load();
    const float target = juce::jmin (pCutoff->load(), (float) sampleRate * 0.45f);
    cutoff.setTargetValue (target);
    const bool filterOpen = type == 0 && target >= juce::jmin (19900.0f, (float) sampleRate * 0.449f) && ! cutoff.isSmoothing();
    if (! filterOpen)
    {
        filter.setType (type == 0 ? juce::dsp::StateVariableTPTFilterType::lowpass
                      : type == 1 ? juce::dsp::StateVariableTPTFilterType::bandpass
                                  : juce::dsp::StateVariableTPTFilterType::highpass);
        filter.setResonance (0.5f * std::pow (20.0f, pRes->load()));
        juce::dsp::AudioBlock<float> block (buffer);
        for (int start = 0; start < numSamples; start += 32)
        {
            const int n = juce::jmin (32, numSamples - start);
            filter.setCutoffFrequency (cutoff.skip (n));
            auto sub = block.getSubBlock ((size_t) start, (size_t) n);
            filter.process (juce::dsp::ProcessContextReplacing<float> (sub));
        }
    }
    else
    {
        cutoff.skip (numSamples);
    }

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    if (const float chMix = pChMix->load(); chMix > 0.0f)
    {
        chorus.setRate (pChRate->load());
        chorus.setDepth (pChDepth->load());
        chorus.setMix (chMix * 0.5f); // dsp::Chorus mix 0.5 = equal dry/wet
        chorus.process (ctx);
    }

    delay.process (buffer, pDlyTime->load(), pDlyFb->load(), pDlyMix->load());

    const float revMix = pRevMix->load();
    if (revMix > 0.0f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = pRevSize->load();
        rp.damping = pRevDamp->load();
        rp.wetLevel = revMix;
        rp.dryLevel = 1.0f - 0.5f * revMix;
        rp.width = 1.0f;
        reverb.setParameters (rp);
        reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples);
    }

    // Stereo width (M/S) and Auto Level (compensates the level rise of stacked voices).
    {
        widthSm.setTargetValue (pWidth->load());
        levelSm.setTargetValue (pAutoLevel->load() > 0.5f ? 1.0f / std::sqrt ((float) juce::jmax (1, count)) : 1.0f);
        auto* bl = buffer.getWritePointer (0);
        auto* br = buffer.getWritePointer (1);
        const bool wide = widthSm.isSmoothing() || std::abs (widthSm.getTargetValue() - 1.0f) > 0.001f;
        const bool lev = levelSm.isSmoothing() || levelSm.getTargetValue() < 0.9999f;
        if (wide || lev)
            for (int i = 0; i < numSamples; ++i)
            {
                const float w = widthSm.getNextValue(), g = levelSm.getNextValue();
                const float m = 0.5f * (bl[i] + br[i]), s = 0.5f * (bl[i] - br[i]) * w;
                bl[i] = (m + s) * g; br[i] = (m - s) * g;
            }
    }

    outGain.setGainDecibels (pGain->load());
    outGain.process (ctx);
    const float ceilingDb = pCeiling->load();
    limiter.setThreshold (ceilingDb);
    limiter.process (ctx);
    // dsp::Limiter can overshoot its threshold on fast transients; enforce the ceiling exactly.
    const float ceilingGain = juce::Decibels::decibelsToGain (ceilingDb);
    for (int c = 0; c < 2; ++c)
        juce::FloatVectorOperations::clip (buffer.getWritePointer (c), buffer.getReadPointer (c), -ceilingGain, ceilingGain, numSamples);

    // UI feeds (decimated scope: every 2nd sample).
    const auto* l = buffer.getReadPointer (0);
    float blockPeak = 0.0f;
    int w = scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        blockPeak = juce::jmax (blockPeak, std::abs (l[i]));
        if ((i & 1) == 0) { scope[(size_t) w].store (l[i], std::memory_order_relaxed); w = (w + 1) % kScopeSize; }
    }
    scopeWrite.store (w, std::memory_order_release);
    if (blockPeak > peak.load (std::memory_order_relaxed)) peak.store (blockPeak, std::memory_order_relaxed);
}

void EEzyProcessor::copyScope (std::array<float, kScopeSize>& dest) const noexcept
{
    const int w = scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < kScopeSize; ++i)
        dest[(size_t) i] = scope[(size_t) ((w + i) % kScopeSize)].load (std::memory_order_relaxed);
}

// ---- Programs ---------------------------------------------------------------
int EEzyProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String EEzyProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void EEzyProcessor::setCurrentProgram (int index)
{
    const auto& presets = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return;

    // Performance settings (MPE) are not part of a sound, so presets leave them alone.
    static const juce::StringArray keep { id::mpeOn, id::mpeBend, id::mpePress, id::mpeTimbre };
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && ! keep.contains (rp->getParameterID()))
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
void EEzyProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    state.setProperty ("easy", easyMode.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void EEzyProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    easyMode = (bool) tree.getProperty ("easy", true);
    apvts.replaceState (tree);
}

juce::AudioProcessorEditor* EEzyProcessor::createEditor() { return new EEzyEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EEzyProcessor(); }
