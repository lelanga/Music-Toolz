// Implementation of the shared band-FX engine (included by each plug-in's Plugin.cpp).
#include "BandFx.h"

using namespace bf;

BandFxProcessor::BandFxProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EEzyBandFx", createLayout())
{
    const auto get = [this] (const juce::String& s) { auto* p = apvts.getRawParameterValue (s); jassert (p != nullptr); return p; };
    pType = get (id::type); pDrive = get (id::drive); pTilt = get (id::tilt); pMode = get (id::mode); pOs = get (id::os); pMix = get (id::mix);
    pWidth = get (id::width); pMono = get (id::monoBass); pCeil = get (id::ceiling); pIn = get (id::inGain); pOut = get (id::outGain);
    pAuto = get (id::autoGain); pDelta = get (id::delta);
    for (int k = 1; k <= kXovers; ++k) pX[(size_t) k - 1] = get (xoverId (k));
    for (int b = 1; b <= kBands; ++b)
        pB[(size_t) b - 1] = { get (bandId (b, "on")), get (bandId (b, "type")), get (bandId (b, "val")), get (bandId (b, "mix")) };
    for (auto& a : bandLevel) a = -120.0f;
}

bool BandFxProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && l.getMainInputChannelSet() == out;
}

float BandFxProcessor::crossoverHz (int k) const noexcept
{
    // Always ascending with at least a 15 % gap, whatever order the parameters were set in.
    float f = pX[0]->load();
    for (int i = 1; i <= k; ++i) f = juce::jmax (f * 1.15f, pX[(size_t) i]->load());
    float lo = pX[0]->load();
    juce::ignoreUnused (lo);
    return juce::jmin (f, 20000.0f);
}

void BandFxProcessor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    maxBlock = juce::jmax (1, block);
    for (int i = 0; i < 2; ++i)
    {
        oversamplers[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> (2, (size_t) i + 1,
            juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, false, true);
        oversamplers[(size_t) i]->initProcessing ((size_t) maxBlock);
    }
    osIndex = -1;
    dry.assign (2 * 4096, 0.0f);
    dryMask = 4095; dryPos = 0;
    sideHp.reset(); monoHz = 0.0f;
    dcX = {}; dcY = {};
    const auto init = [sr] (juce::SmoothedValue<float>& v, double secs, float value) { v.reset (sr, secs); v.setCurrentAndTargetValue (value); };
    init (inSm, 0.03, juce::Decibels::decibelsToGain (pIn->load()));
    init (outSm, 0.03, juce::Decibels::decibelsToGain (pOut->load()));
    init (autoSm, 0.3, 1.0f);
    init (widthSm, 0.03, pWidth->load() * 0.01f);
    init (mixSm, 0.03, pMix->load() * 0.01f);
    inPower = outPower = 0.0;
    designedRate = 0.0;
    updateOversampling();
}

void BandFxProcessor::updateOversampling()
{
    const int idx = juce::jlimit (0, 2, (int) pOs->load());
    if (idx == osIndex) return;
    osIndex = idx;
    osFactor = 1 << idx;
    latency = idx == 0 ? 0 : (int) std::lround (oversamplers[(size_t) idx - 1]->getLatencyInSamples());
    for (auto& s : split) s.reset();
    designedRate = 0.0;
    setLatencySamples (latency);
}

void BandFxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    const int numCh = juce::jmin (buffer.getNumChannels(), getMainBusNumInputChannels(), 2);
    if (total == 0 || numCh == 0) return;
    const bool stereo = numCh == 2;

    static thread_local std::vector<float> bufA, bufB;
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - start);
        float* l = buffer.getWritePointer (0, start);
        float* r = stereo ? buffer.getWritePointer (1, start) : nullptr;
        updateOversampling();
        if ((int) bufA.size() < maxBlock) { bufA.assign ((size_t) maxBlock, 0.0f); bufB.assign ((size_t) maxBlock, 0.0f); }

        float inPk[2] = { 0, 0 };
        const auto mode = stereo ? (Mode) (int) pMode->load() : Mode::stereo;
        const bool ms = mode != Mode::stereo;
        inSm.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
        double inSum = 0.0;
        for (int i = 0; i < n; ++i)
        {
            inPk[0] = juce::jmax (inPk[0], std::abs (l[i])); if (stereo) inPk[1] = juce::jmax (inPk[1], std::abs (r[i]));
            const float g = inSm.getNextValue();
            const float xl = l[i] * g, xr = stereo ? r[i] * g : xl;
            inSum += (double) xl * xl + (stereo ? (double) xr * xr : 0.0);
            // dry ring (post input gain), read back `latency` samples later
            dry[(size_t) (dryPos * 2)] = xl; dry[(size_t) (dryPos * 2 + 1)] = xr;
            dryPos = (dryPos + 1) & dryMask;
            if (ms) { bufA[(size_t) i] = 0.5f * (xl + xr); bufB[(size_t) i] = 0.5f * (xl - xr); }
            else    { bufA[(size_t) i] = xl; bufB[(size_t) i] = xr; }
        }

        // ---- design crossovers at the processing rate when needed ----
        const double rate = sampleRate * osFactor;
        std::array<float, kXovers> freqs {};
        for (int k = 0; k < kXovers; ++k) freqs[(size_t) k] = crossoverHz (k);
        bool redesign = ! juce::exactlyEqual (rate, designedRate);
        for (int k = 0; k < kXovers && ! redesign; ++k) redesign = ! juce::exactlyEqual (freqs[(size_t) k], designed[(size_t) k]);
        if (redesign) { for (auto& s : split) s.design (freqs, rate); designed = freqs; designedRate = rate; }

        // ---- per band settings ----
        struct Eff { bool on; int type; float val, g, thr, mix; };
        std::array<Eff, kBands> eff {};
        const int typeOv = (int) pType->load();
        const float gDrive = pDrive->load(), tilt = pTilt->load() * 0.01f;
        for (int b = 0; b < kBands; ++b)
        {
            const auto& p = pB[(size_t) b];
            const float pos = ((float) b - 3.5f) / 3.5f;
            Eff e {};
            e.on = p.on->load() > 0.5f;
            e.type = typeOv > 0 ? typeOv - 1 : (int) p.type->load();
            e.mix = p.mix->load() * 0.01f;
#if EEZY_IS_CLIP
            e.val = juce::jlimit (kValMin, kValMax, p.val->load() - gDrive - tilt * 12.0f * pos);
            e.thr = eezy::fromDb (e.val);
            e.g = 1.0f / e.thr;
#else
            e.val = juce::jlimit (kValMin, kValMax, p.val->load() + gDrive + tilt * 12.0f * pos);
            e.g = eezy::fromDb (e.val);
            e.thr = 1.0f / std::pow (e.g, 0.6f);
#endif
            eff[(size_t) b] = e;
        }
        const bool procFlag[2] = { mode != Mode::sideOnly, mode != Mode::midOnly };
        const float dcR = (float) std::exp (-juce::MathConstants<double>::twoPi * 10.0 / rate);
        std::array<float, kBands> pkIn {}, pkOut {};

        const auto runChannel = [&] (int c, float* x, int count)
        {
            float bands[kBands];
            for (int i = 0; i < count; ++i)
            {
                split[(size_t) c].split (x[i], bands);
                float sum = 0.0f;
                for (int b = 0; b < kBands; ++b)
                {
                    const auto& e = eff[(size_t) b];
                    float v = bands[b];
                    if (procFlag[c] && e.on && e.mix > 0.0f)
                    {
#if EEZY_IS_CLIP
                        const float y = e.thr * shape (e.type, v * e.g);
#else
                        const float y = shape (e.type, v * e.g) * e.thr;
#endif
                        float d = y - v;
                        auto& dx = dcX[(size_t) b][(size_t) c]; auto& dy = dcY[(size_t) b][(size_t) c];
                        const float dd = d - dx + dcR * dy; dx = d; dy = dd; d = dd;
                        const float o = v + e.mix * d;
                        pkIn[(size_t) b] = juce::jmax (pkIn[(size_t) b], std::abs (v));
                        pkOut[(size_t) b] = juce::jmax (pkOut[(size_t) b], std::abs (o));
                        v = o;
                    }
                    sum += v;
                }
                x[i] = sum;
            }
        };

        float* chans[2] = { bufA.data(), bufB.data() };
        juce::dsp::AudioBlock<float> block (chans, stereo ? 2u : 1u, (size_t) n);
        if (osIndex > 0)
        {
            auto& os = *oversamplers[(size_t) osIndex - 1];
            auto up = os.processSamplesUp (block);
            const int un = (int) up.getNumSamples();
            for (int c = 0; c < (stereo ? 2 : 1); ++c) runChannel (c, up.getChannelPointer ((size_t) c), un);
            os.processSamplesDown (block);
        }
        else
            for (int c = 0; c < (stereo ? 2 : 1); ++c) runChannel (c, chans[c], n);

        // ---- decode, width, bass mono, ceiling, mix, auto gain ----
        widthSm.setTargetValue (pWidth->load() * 0.01f);
        mixSm.setTargetValue (pMix->load() * 0.01f);
        outSm.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
        const float mbHz = pMono->load();
        if (stereo && mbHz >= 20.0f && ! juce::exactlyEqual (mbHz, monoHz)) { monoHz = mbHz; sideHp.highPass (mbHz, sampleRate); }
        const float ceil = juce::Decibels::decibelsToGain (pCeil->load());
        const bool autoOn = pAuto->load() > 0.5f, deltaOn = pDelta->load() > 0.5f;
        const double avg = 1.0 - std::exp (-(double) n / (1.5 * sampleRate));
        if (autoOn) inPower += avg * (inSum / (double) (n * numCh) - inPower);
        double outSum = 0.0;
        float outPk[2] = { 0, 0 };
        for (int i = 0; i < n; ++i)
        {
            float wl, wr;
            if (ms) { wl = bufA[(size_t) i] + bufB[(size_t) i]; wr = bufA[(size_t) i] - bufB[(size_t) i]; }
            else    { wl = bufA[(size_t) i]; wr = stereo ? bufB[(size_t) i] : wl; }
            const float wd = widthSm.getNextValue();
            if (stereo && (mbHz >= 20.0f || ! juce::exactlyEqual (wd, 1.0f) || widthSm.isSmoothing()))
            {
                const float m = 0.5f * (wl + wr);
                float s = 0.5f * (wl - wr) * wd;
                if (mbHz >= 20.0f) s = sideHp.process (s);
                wl = m + s; wr = m - s;
            }
            if (ceil < 0.9999f)
            {
                wl = ceil * shape (EEZY_IS_CLIP ? 2 : 0, wl / ceil); wr = ceil * shape (EEZY_IS_CLIP ? 2 : 0, wr / ceil);
                wl = juce::jlimit (-ceil, ceil, wl); wr = juce::jlimit (-ceil, ceil, wr);
            }
            const int rd = ((dryPos - n + i - latency) & dryMask) * 2;
            const float dl = dry[(size_t) rd], dr = dry[(size_t) rd + 1];
            const float mx = mixSm.getNextValue();
            float ol = dl + mx * (wl - dl), orr = dr + mx * (wr - dr);
            if (deltaOn) { ol = wl - dl; orr = wr - dr; }
            outSum += (double) ol * ol + (stereo ? (double) orr * orr : 0.0);
            const float g = outSm.getNextValue() * autoSm.getNextValue();
            ol *= g; orr *= g;
            l[i] = ol; if (stereo) r[i] = orr;
            outPk[0] = juce::jmax (outPk[0], std::abs (ol)); if (stereo) outPk[1] = juce::jmax (outPk[1], std::abs (orr));
        }
        if (autoOn && ! deltaOn)
        {
            outPower += avg * (outSum / (double) (n * numCh) - outPower);
            if (inPower > 1.0e-9 && outPower > 1.0e-9)
                autoSm.setTargetValue ((float) juce::jlimit (0.125, 8.0, std::sqrt (inPower / outPower)));
        }
        else autoSm.setTargetValue (1.0f);
        autoGainDb = juce::Decibels::gainToDecibels (autoSm.getTargetValue());

        float gr = 0.0f;
        for (int b = 0; b < kBands; ++b)
        {
#if EEZY_IS_CLIP
            const float depth = pkIn[(size_t) b] > 1.0e-5f ? eezy::toDb (pkIn[(size_t) b]) - eezy::toDb (juce::jmax (pkOut[(size_t) b], 1.0e-6f)) : 0.0f;
            const float v = juce::jmax (0.0f, depth);
            gr = juce::jmax (gr, v);
#else
            const float v = eezy::toDb (pkOut[(size_t) b]);
#endif
            auto& a = bandLevel[(size_t) b];
            a.store (juce::jmax (v, a.load() - 1.5f));
        }
        eezy::peakStore (meters.inL, inPk[0]); eezy::peakStore (meters.inR, stereo ? inPk[1] : inPk[0]);
        eezy::peakStore (meters.outL, outPk[0]); eezy::peakStore (meters.outR, stereo ? outPk[1] : outPk[0]);
        eezy::peakStore (meters.gr, gr);
    }
    for (int c = numCh; c < getTotalNumOutputChannels() && c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, total);
}

// ---- Programs / state -------------------------------------------------------
int BandFxProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String BandFxProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, getNumPrograms()) ? juce::String (presets()[(size_t) i].name) : juce::String(); }

void BandFxProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    const auto set = [this] (const juce::String& pid, float v) { if (auto* p = apvts.getParameter (pid)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    const auto& p = presets()[(size_t) index];
    set (id::type, (float) (p.type + 1)); set (id::drive, p.drive); set (id::tilt, p.tilt); set (id::mix, p.mix);
    set (id::ceiling, p.ceiling); set (id::width, p.width); set (id::monoBass, p.monoBass); set (id::mode, (float) p.mode);
    set (id::inGain, 0.0f); set (id::outGain, 0.0f); set (id::autoGain, 1.0f); set (id::delta, 0.0f);
    for (int k = 1; k <= kXovers; ++k) set (xoverId (k), defaultXover (k));
    for (int b = 1; b <= kBands; ++b)
    {
#if EEZY_IS_CLIP
        constexpr int defType[kBands] { 0, 0, 0, 0, 0, 0, 0, 0 };
#else
        constexpr int defType[kBands] { 3, 3, 2, 2, 1, 1, 0, 0 };
#endif
        set (bandId (b, "on"), 1.0f); set (bandId (b, "type"), (float) defType[b - 1]);
        set (bandId (b, "val"), p.val[(size_t) b - 1]); set (bandId (b, "mix"), 100.0f);
    }
    currentProgram = index;
}

void BandFxProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    state.setProperty ("easy", easyMode.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void BandFxProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    easyMode = (bool) tree.getProperty ("easy", true);
    apvts.replaceState (tree);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BandFxProcessor(); }

// ---- Presets ----------------------------------------------------------------
const std::vector<Preset>& bf::presets()
{
    static const std::vector<Preset> p = []
    {
        std::vector<Preset> v;
        const auto all = [] (float x) { std::array<float, kBands> a; a.fill (x); return a; };
#if EEZY_IS_CLIP
        // val = threshold (dB) per band; push/tilt shift them all.
        v.push_back ({ "Default", "Start", 0, 0, 0, 100, all (-6.0f), -0.3f });
        v.push_back ({ "Gentle Peak Shave", "Start", 0, 0, 0, 100, all (-3.0f), -0.3f });
        v.push_back ({ "Drum Bus Tamer", "Drums", 2, 0, 0, 100, { -8, -6, -6, -5, -5, -6, -8, -10 }, -0.5f });
        v.push_back ({ "Kick Clipper", "Drums", 1, 0, -40, 100, { -3, -3, -6, -9, -12, -14, -16, -18 }, -0.5f });
        v.push_back ({ "Snare Crack Clip", "Drums", 3, 0, 40, 100, { -18, -14, -8, -6, -5, -5, -7, -9 }, -0.5f });
        v.push_back ({ "Hi-Hat Smoother", "Drums", 0, 0, 0, 100, { -30, -30, -24, -18, -12, -8, -6, -6 }, -1.0f });
        v.push_back ({ "Log Drum Knock", "Drums", 4, 0, -30, 100, { -4, -4, -6, -8, -10, -12, -14, -16 }, -0.5f });
        v.push_back ({ "808 Sub Control", "Bass", 4, 0, -60, 100, { -4, -4, -8, -12, -16, -20, -24, -30 }, -0.5f, 100, 120 });
        v.push_back ({ "Bass Guitar Even", "Bass", 0, 0, -30, 100, { -8, -6, -6, -8, -10, -14, -18, -24 }, -0.5f });
        v.push_back ({ "Vocal De-Harsh Clip", "Vocals", 0, 0, 30, 100, { -30, -24, -18, -14, -10, -8, -9, -12 }, -1.0f });
        v.push_back ({ "Rap Vocal Loud", "Vocals", 2, 0, 20, 100, { -24, -18, -12, -9, -7, -6, -7, -9 }, -0.5f });
        v.push_back ({ "Mix Bus Peak Shave", "Mix Bus", 2, 0, 0, 100, all (-3.0f), -0.5f });
        v.push_back ({ "Mix Bus Multiband Clip", "Mix Bus", 0, 0, 0, 100, { -6, -5, -4, -4, -4, -4, -5, -6 }, -0.5f });
        v.push_back ({ "Master Clip + Ceiling", "Mastering", 2, 0, 0, 100, all (-2.0f), -0.3f });
        v.push_back ({ "Master Loud Clip", "Mastering", 5, 3, 0, 100, all (-3.0f), -0.3f, 100, 100 });
        v.push_back ({ "Mid Only Punch", "Mastering", 2, 0, 0, 100, all (-4.0f), -0.3f, 100, 0, 1 });
        v.push_back ({ "Side Tamer", "Mastering", 0, 0, 0, 100, all (-8.0f), -0.3f, 100, 0, 2 });
        v.push_back ({ "Synth Lead Bite", "Instruments", 5, 0, 20, 100, { -20, -14, -9, -6, -5, -5, -6, -8 }, -0.5f });
        v.push_back ({ "Hard Crush", "Creative", 1, 6, 0, 100, all (-12.0f), -0.3f });
        v.push_back ({ "Sine Fold Glow", "Creative", 4, 6, 0, 70, all (-9.0f), -0.3f });
#else
        // val = drive (dB) per band; push/tilt shift them all.
        v.push_back ({ "Default", "Start", -1, 0, 0, 100, { 6, 6, 6, 6, 6, 6, 6, 6 } });
        v.push_back ({ "Subtle Glue", "Start", 2, 0, 0, 100, all (3.0f) });
        v.push_back ({ "Tape Warmth", "Mix Bus", 2, 0, -20, 60, all (7.0f) });
        v.push_back ({ "Console Glue", "Mix Bus", 1, 0, 0, 70, all (5.0f) });
        v.push_back ({ "Tube Glow Bus", "Mix Bus", 3, 0, 20, 60, all (6.0f) });
        v.push_back ({ "Amapiano Warmth", "Mix Bus", -1, 0, -10, 60, { 9, 8, 6, 5, 4, 4, 3, 3 }, 0.0f, 108, 100 });
        v.push_back ({ "Kick Weight", "Drums", 3, 0, -60, 100, { 12, 12, 6, 3, 2, 2, 0, 0 } });
        v.push_back ({ "Snare Presence", "Drums", 4, 0, 40, 100, { 0, 2, 6, 9, 10, 8, 5, 3 } });
        v.push_back ({ "Drum Bus Crunch", "Drums", 5, 0, 0, 55, all (9.0f) });
        v.push_back ({ "Room Mic Grit", "Drums", 4, 0, 20, 60, { 0, 2, 6, 10, 12, 12, 10, 8 } });
        v.push_back ({ "Log Drum Harmonics", "Drums", 3, 0, -20, 100, { 4, 12, 14, 10, 6, 4, 2, 0 } });
        v.push_back ({ "808 Harmonics", "Bass", 3, 0, -40, 100, { 3, 12, 14, 8, 4, 2, 0, 0 }, 0.0f, 100, 100 });
        v.push_back ({ "Bass Guitar Tube", "Bass", 3, 0, -30, 100, { 2, 8, 10, 8, 4, 2, 0, 0 } });
        v.push_back ({ "Vocal Warmth", "Vocals", 3, 0, 10, 55, { 0, 0, 5, 7, 6, 4, 3, 2 } });
        v.push_back ({ "Vocal Presence Tape", "Vocals", 2, 0, 30, 60, { 0, 0, 2, 4, 7, 8, 6, 4 } });
        v.push_back ({ "Rap Vocal Grit", "Vocals", 5, 0, 20, 45, { 0, 2, 6, 9, 9, 7, 5, 3 } });
        v.push_back ({ "Synth Pad Tube", "Instruments", 3, 0, 0, 50, all (6.0f), 0.0f, 120 });
        v.push_back ({ "Guitar Bus Warm", "Instruments", 1, 0, 0, 60, all (7.0f) });
        v.push_back ({ "Piano Tape", "Instruments", 2, 0, 0, 50, all (5.0f) });
        v.push_back ({ "Master Tape Touch", "Mastering", 2, 0, 0, 40, all (4.0f) });
        v.push_back ({ "Master Mid Warmth", "Mastering", 3, 0, 0, 50, all (6.0f), 0.0f, 100, 0, 1 });
        v.push_back ({ "Master Side Sparkle", "Mastering", 0, 0, 30, 40, all (8.0f), 0.0f, 100, 0, 2 });
        v.push_back ({ "Transistor Bite", "Creative", 4, 6, 0, 60, all (12.0f) });
        v.push_back ({ "Diode Fuzz", "Creative", 5, 8, 0, 50, all (14.0f) });
        v.push_back ({ "Warm Everything", "Creative", 1, 10, 0, 40, all (10.0f) });
#endif
        return v;
    }();
    return p;
}

// ---- Editor -------------------------------------------------------------------
namespace bfui
{
using namespace ui;

// Log-frequency band display: 8 colour regions, live per-band activity, draggable crossovers.
class BandView : public juce::Component
{
public:
    explicit BandView (BandFxProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (col::well);
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (col::cardEdge);
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        const auto area = plot();
        std::array<float, kXovers> xo {};
        for (int k = 0; k < kXovers; ++k) xo[(size_t) k] = proc.crossoverHz (k);

        g.setFont (juce::FontOptions (10.0f));
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = xFor (f);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
            g.setColour (col::dim.withAlpha (0.8f));
            g.drawText (f >= 1000.0f ? juce::String (f / 1000.0f, 0) + "k" : juce::String ((int) f), juce::Rectangle<float> (x - 18.0f, area.getBottom() + 2.0f, 36.0f, 12.0f), juce::Justification::centred);
        }
        for (int i = 0; i < kBands; ++i)
        {
            const float lo = i == 0 ? 20.0f : xo[(size_t) i - 1], hi = i == kBands - 1 ? 20000.0f : xo[(size_t) i];
            auto r = juce::Rectangle<float> (xFor (lo), area.getY(), xFor (hi) - xFor (lo), area.getHeight());
            const auto c = col::band[(size_t) i];
            const bool on = proc.apvts.getRawParameterValue (bandId (i + 1, "on"))->load() > 0.5f;
            g.setColour (c.withAlpha (on ? 0.10f : 0.03f));
            g.fillRect (r);
            const float lv = proc.bandLevel[(size_t) i].load();
#if EEZY_IS_CLIP
            const float h = juce::jlimit (0.0f, 1.0f, lv / 18.0f) * r.getHeight();
            g.setColour (c.withAlpha (0.55f));
            g.fillRect (r.withHeight (h));                       // clip depth hangs from the top
#else
            const float h = juce::jlimit (0.0f, 1.0f, (lv + 48.0f) / 48.0f) * r.getHeight();
            g.setColour (c.withAlpha (0.55f));
            g.fillRect (r.withTop (r.getBottom() - h));          // band level rises from the bottom
#endif
            g.setColour (c.withAlpha (on ? 0.9f : 0.35f));
            g.fillRect (r.withHeight (3.0f));
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.setColour (col::text.withAlpha (on ? 0.9f : 0.4f));
            const float val = proc.apvts.getRawParameterValue (bandId (i + 1, "val"))->load();
            g.drawText (juce::String (i + 1) + "  " + juce::String (val, 0) + " dB", r.withTrimmedTop (6.0f).withHeight (16.0f), juce::Justification::centred);
        }
        for (int k = 0; k < kXovers; ++k)
        {
            const float x = xFor (xo[(size_t) k]);
            const bool hot = k == hover || k == dragging;
            g.setColour (col::text.withAlpha (hot ? 0.95f : 0.45f));
            g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
            g.fillRoundedRectangle (x - 4.0f, area.getCentreY() - 10.0f, 8.0f, 20.0f, 3.0f);
            if (hot)
                g.drawText (xo[(size_t) k] >= 1000.0f ? juce::String (xo[(size_t) k] / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (xo[(size_t) k])) + " Hz", juce::Rectangle<float> (x - 40.0f, area.getBottom() - 18.0f, 80.0f, 14.0f), juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { const int h = nearest (e.position.x); if (h != hover) { hover = h; repaint(); } }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = nearest (e.position.x);
        if (dragging >= 0) if (auto* p = proc.apvts.getParameter (xoverId (dragging + 1))) p->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0) return;
        if (auto* p = proc.apvts.getParameter (xoverId (dragging + 1)))
        {
            float f = freqFor (e.position.x);
            if (dragging > 0) f = juce::jmax (f, proc.crossoverHz (dragging - 1) * 1.15f);
            if (dragging < kXovers - 1) f = juce::jmin (f, proc.crossoverHz (dragging + 1) / 1.15f);
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (20.0f, 20000.0f, f)));
        }
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging >= 0) if (auto* p = proc.apvts.getParameter (xoverId (dragging + 1))) p->endChangeGesture();
        dragging = -1; repaint();
    }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void tick() { repaint(); }

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (10.0f, 8.0f).withTrimmedBottom (14.0f); }
    float xFor (float f) const { const auto a = plot(); return a.getX() + a.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); }
    float freqFor (float x) const { const auto a = plot(); return 20.0f * std::pow (1000.0f, (x - a.getX()) / a.getWidth()); }
    int nearest (float x) const
    {
        int best = -1; float bd = 10.0f;
        for (int k = 0; k < kXovers; ++k) { const float d = std::abs (x - xFor (proc.crossoverHz (k))); if (d < bd) { bd = d; best = k; } }
        return best;
    }
    BandFxProcessor& proc;
    int hover = -1, dragging = -1;
};

// One column per band: on, type, value and mix.
struct BandStrip : juce::Component
{
    BandStrip (APVTS& s, int band)
        : onT (s, bandId (band, "on"), "Band " + juce::String (band), col::band[(size_t) band - 1]),
          typeC (s, bandId (band, "type"), "Type"),
          val (s, bandId (band, "val"), valName(), col::band[(size_t) band - 1]),
          mix (s, bandId (band, "mix"), "Mix", col::dim)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &onT, &typeC, &val, &mix }) addAndMakeVisible (c);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::card);
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f);
        g.setColour (col::cardEdge);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 8.0f, 1.0f);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (4, 4);
        onT.setBounds (r.removeFromTop (44));
        typeC.setBounds (r.removeFromTop (44));
        const int h = r.getHeight() / 2;
        val.setBounds (r.removeFromTop (h));
        mix.setBounds (r);
    }
    Toggle onT; Choice typeC; Knob val, mix;
};
} // namespace bfui

class BandFxEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BandFxEditor (BandFxProcessor& p)
        : AudioProcessorEditor (p), proc (p), view (p),
          easyTone ("TONE", col::band[4]), easyStereo ("STEREO", col::band[2]), easyOut ("OUTPUT", col::accent),
          exTone ("TONE", col::band[4]), exStereo ("STEREO / MID-SIDE", col::band[2]), exOut ("OUTPUT", col::accent)
    {
        auto& s = p.apvts;
        using namespace ui;
        const auto red = col::band[4], amber = col::band[5], violet = col::band[2], teal = col::accent;
        const char* driveName = EEZY_IS_CLIP ? "Push" : "Drive";
        easyTone.add<Choice> (s, id::type, "Type");
        easyTone.add<Knob> (s, id::drive, driveName, red);
        easyTone.add<Knob> (s, id::tilt, "Tilt", amber);
        easyStereo.add<Choice> (s, id::mode, "Mode");
        easyStereo.add<Knob> (s, id::width, "Width", violet);
        easyStereo.add<Knob> (s, id::monoBass, "Bass Mono", violet);
        easyOut.add<Knob> (s, id::mix, "Mix", teal);
        easyOut.add<Knob> (s, id::outGain, "Output", col::text);
        easyOut.add<Toggle> (s, id::autoGain, "Auto Gain", teal);

        exTone.add<Choice> (s, id::type, "Type");
        exTone.add<Knob> (s, id::drive, driveName, red);
        exTone.add<Knob> (s, id::tilt, "Tilt", amber);
        exTone.add<Choice> (s, id::os, "Oversampling");
        exStereo.add<Choice> (s, id::mode, "Mode");
        exStereo.add<Knob> (s, id::width, "Width", violet);
        exStereo.add<Knob> (s, id::monoBass, "Bass Mono", violet);
        exOut.add<Knob> (s, id::inGain, "Input", col::text);
        exOut.add<Knob> (s, id::mix, "Mix", teal);
        exOut.add<Knob> (s, id::ceiling, "Ceiling", red);
        exOut.add<Knob> (s, id::outGain, "Output", col::text);
        exOut.add<Toggle> (s, id::autoGain, "Auto", teal);
        exOut.add<Toggle> (s, id::delta, "Delta", amber);
        for (int b = 1; b <= kBands; ++b) strips.add (new bfui::BandStrip (s, b));

        addAndMakeVisible (content);
        juce::String lastCat;
        for (size_t i = 0; i < presets().size(); ++i)
        {
            const auto& pr = presets()[i];
            if (lastCat != pr.category) { presetBox.addSectionHeading (pr.category); lastCat = pr.category; }
            presetBox.addItem (pr.name, (int) i + 1);
        }
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
        presetBox.onChange = [this]
        {
            const int idx = presetBox.getSelectedId() - 1;
            if (idx >= 0 && idx != proc.getCurrentProgram())
            {
                proc.setCurrentProgram (idx);
                proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
            }
        };
        prevButton.onClick = [this] { stepPreset (-1); };
        nextButton.onClick = [this] { stepPreset (1); };
        for (auto* b : { &easyButton, &expertButton }) { b->setColour (juce::TextButton::buttonOnColourId, col::accent); b->setClickingTogglesState (false); }
        easyButton.onClick = [this] { setEasy (true); };
        expertButton.onClick = [this] { setEasy (false); };
        meters.grLabel = EEZY_IS_CLIP ? "CLIP" : "";

        for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &easyButton, &expertButton, &view, &meters,
                                                                  &easyTone, &easyStereo, &easyOut, &exTone, &exStereo, &exOut })
            content.addAndMakeVisible (c);
        for (auto* st : strips) content.addAndMakeVisible (st);

        setLookAndFeel (&lnf);
        setResizable (true, true);
        setResizeLimits (kBaseW * 6 / 10, kBaseH * 6 / 10, kBaseW * 2, kBaseH * 2);
        getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
        setSize (kBaseW, kBaseH);
        setEasy (proc.easyMode.load());
        ++proc.editorsOpen;
        startTimerHz (30);
    }
    ~BandFxEditor() override { --proc.editorsOpen; stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) getHeight(), false));
        g.fillAll();
        g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.setColour (col::text);
        g.drawText ("EEzy", 18, 12, 70, 32, juce::Justification::centredLeft);
        g.setGradientFill (juce::ColourGradient (col::band[EEZY_IS_CLIP ? 5 : 3], 84.0f, 0.0f, col::band[EEZY_IS_CLIP ? 4 : 2], 150.0f, 0.0f, false));
        g.drawText (EEZY_IS_CLIP ? "CLIP" : "SAT", 82, 12, 80, 32, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("by lelanga", EEZY_IS_CLIP ? 150 : 140, 22, 90, 20, juce::Justification::centredLeft);
    }

    void resized() override
    {
        content.setBounds (0, 0, kBaseW, kBaseH);
        content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));
        auto r = juce::Rectangle<int> (0, 0, kBaseW, kBaseH).reduced (12, 10);
        auto header = r.removeFromTop (40);
        auto pa = header.withSizeKeepingCentre (340, 30);
        prevButton.setBounds (pa.removeFromLeft (30));
        nextButton.setBounds (pa.removeFromRight (30));
        presetBox.setBounds (pa.reduced (6, 0));
        expertButton.setBounds (header.removeFromRight (64).withSizeKeepingCentre (64, 30));
        easyButton.setBounds (header.removeFromRight (56).withSizeKeepingCentre (56, 30));
        r.removeFromTop (8);
        const bool easy = proc.easyMode.load();
        meters.setBounds (r.removeFromRight (140).withTrimmedBottom (easy ? 178 : 0).withHeight (easy ? r.getHeight() - 178 : 200));
        r.removeFromRight (8);
        if (easy)
        {
            auto bottom = r.removeFromBottom (170);
            r.removeFromBottom (8);
            view.setBounds (r);
            const int total = 3 + 3 + 3 + 1;
            const int unit = (bottom.getWidth() - 16) / total;
            easyTone.setBounds (bottom.removeFromLeft (unit * 3 + unit / 2)); bottom.removeFromLeft (8);
            easyStereo.setBounds (bottom.removeFromLeft (unit * 3 + unit / 2)); bottom.removeFromLeft (8);
            easyOut.setBounds (bottom);
        }
        else
        {
            view.setBounds (r.removeFromTop (150));
            r.removeFromTop (8);
            auto cards = r.removeFromBottom (130);
            r.removeFromBottom (8);
            auto sr = r;
            sr.setWidth (r.getWidth() + 148);
            const int w = sr.getWidth() / kBands;
            for (auto* st : strips) st->setBounds (sr.removeFromLeft (w));
            const int unit = (cards.getWidth() + 148 - 16) / 14;
            auto full = cards.withWidth (cards.getWidth() + 148);
            exTone.setBounds (full.removeFromLeft (unit * 5 + unit / 2)); full.removeFromLeft (8);
            exStereo.setBounds (full.removeFromLeft (unit * 4)); full.removeFromLeft (8);
            exOut.setBounds (full);
            meters.setBounds (meters.getBounds().withHeight (150));
        }
    }

private:
    static constexpr int kBaseW = 1100, kBaseH = 720;
    void timerCallback() override
    {
        view.tick();
        const bool autoOn = proc.apvts.getRawParameterValue (id::autoGain)->load() > 0.5f;
        meters.update (proc.meters, autoOn ? "Auto gain " + juce::String (proc.autoGainDb.load(), 1) + " dB" : juce::String ("Auto gain off"));
        if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
            presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    }
    void stepPreset (int d) { const int n = proc.getNumPrograms(); presetBox.setSelectedId ((proc.getCurrentProgram() + d + n) % n + 1, juce::sendNotificationSync); }
    void setEasy (bool easy)
    {
        proc.easyMode = easy;
        easyButton.setToggleState (easy, juce::dontSendNotification);
        expertButton.setToggleState (! easy, juce::dontSendNotification);
        for (auto* c : { &easyTone, &easyStereo, &easyOut }) c->setVisible (easy);
        for (auto* c : { &exTone, &exStereo, &exOut }) c->setVisible (! easy);
        for (auto* st : strips) st->setVisible (! easy);
        resized();
    }

    BandFxProcessor& proc;
    ui::LookAndFeel lnf;
    juce::Component content;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, easyButton { "Easy" }, expertButton { "Expert" };
    bfui::BandView view;
    ui::IOMeters meters;
    ui::Card easyTone, easyStereo, easyOut, exTone, exStereo, exOut;
    juce::OwnedArray<bfui::BandStrip> strips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandFxEditor)
};

juce::AudioProcessorEditor* BandFxProcessor::createEditor() { return new BandFxEditor (*this); }
