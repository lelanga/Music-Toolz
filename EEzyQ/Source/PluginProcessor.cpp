#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace eq;

// ---- Analyzer FIFO (audio thread pushes mono sum, UI pulls) -------------------
void EEzyQProcessor::AnalyzerFifo::push (const float* l, const float* r, int n) noexcept
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite (n, s1, n1, s2, n2); // drops what doesn't fit; the UI catches up next frame
    const auto write = [&] (int dst, int count, int srcOffset)
    {
        for (int i = 0; i < count; ++i)
            data[(size_t) (dst + i)] = r != nullptr ? 0.5f * (l[srcOffset + i] + r[srcOffset + i]) : l[srcOffset + i];
    };
    write (s1, n1, 0);
    write (s2, n2, n1);
    fifo.finishedWrite (n1 + n2);
}

int EEzyQProcessor::AnalyzerFifo::pull (float* dest, int maxSamples) noexcept
{
    int s1, n1, s2, n2;
    fifo.prepareToRead (maxSamples, s1, n1, s2, n2);
    std::copy_n (data.begin() + s1, n1, dest);
    std::copy_n (data.begin() + s2, n2, dest + n1);
    fifo.finishedRead (n1 + n2);
    return n1 + n2;
}

// ---- Processor --------------------------------------------------------------
EEzyQProcessor::EEzyQProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EEzyQ", createLayout())
{
    const auto get = [this] (const juce::String& s)
    {
        auto* p = apvts.getRawParameterValue (s);
        jassert (p != nullptr);
        return p;
    };
    for (int b = 1; b <= kNumBands; ++b)
        bandParams[(size_t) b - 1] = { get (bandId (b, "on")), get (bandId (b, "type")), get (bandId (b, "freq")), get (bandId (b, "gain")),
                                       get (bandId (b, "q")), get (bandId (b, "slope")), get (bandId (b, "place")), get (bandId (b, "dynThr")),
                                       get (bandId (b, "dynRange")), get (bandId (b, "solo")) };
    pOutGain = get (id::outGain);
    pAutoGain = get (id::autoGain);
    pAnalyzer = get (id::analyzer);
    pWidth = get (id::width);
}

bool EEzyQProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && layouts.getMainInputChannelSet() == out;
}

void EEzyQProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    for (auto& b : bands) b.prepare (sr);
    for (auto& f : soloFilter) f.reset();
    outGain.reset (sr, 0.03);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutGain->load()));
    autoGain.reset (sr, 0.3);
    autoGain.setCurrentAndTargetValue (1.0f);
    inPower = outPower = 0.0;
}

void EEzyQProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = juce::jmin (buffer.getNumChannels(), getTotalNumInputChannels());
    if (n == 0 || numCh == 0) return;

    float* l = buffer.getWritePointer (0);
    float* r = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    const int analyzerMode = (int) pAnalyzer->load(); // 0 off, 1 pre, 2 post, 3 both
    const bool feedUi = editorOpen.load (std::memory_order_relaxed);
    if (feedUi && (analyzerMode == 1 || analyzerMode == 3)) preFifo.push (l, r, n);

    const auto peakOf = [&] (int c) { return c < numCh ? buffer.getMagnitude (c, 0, n) : 0.0f; };
    const float inPkL = peakOf (0), inPkR = r != nullptr ? peakOf (1) : inPkL;
    const bool useAutoGain = pAutoGain->load() > 0.5f;
    const auto blockPower = [&]
    {
        double sum = 0.0;
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i) sum += (double) buffer.getReadPointer (c)[i] * buffer.getReadPointer (c)[i];
        return sum / (double) (n * numCh);
    };
    const double avg = 1.0 - std::exp (-(double) n / (1.5 * sampleRate)); // ~1.5 s loudness window
    if (useAutoGain) inPower += avg * (blockPower() - inPower);

    // Solo: audition one band's region (band-pass at its frequency) instead of the EQ'd signal.
    int soloBand = -1;
    for (int b = 0; b < kNumBands && soloBand < 0; ++b)
        if (bandParams[(size_t) b].solo->load() > 0.5f && bandParams[(size_t) b].on->load() > 0.5f) soloBand = b;

    for (int b = 0; b < kNumBands; ++b)
    {
        const auto& p = bandParams[(size_t) b];
        BandTarget t;
        t.on = p.on->load() > 0.5f;
        t.s = { (Type) (int) p.type->load(), p.freq->load(), p.gain->load(), p.q->load(), (int) p.slope->load() };
        t.place = (Place) (int) p.place->load();
        t.dynThr = p.dynThr->load();
        t.dynRange = p.dynRange->load();
        bands[(size_t) b].setTarget (t);
    }

    if (soloBand >= 0)
    {
        const auto& p = bandParams[(size_t) soloBand];
        const BandSettings s { Type::bandPass, p.freq->load(), 0.0f, juce::jlimit (0.5f, 10.0f, p.q->load()), 0 };
        const auto d = design (s, sampleRate);
        for (int c = 0; c < numCh; ++c)
        {
            soloFilter[(size_t) c].c = d.s[0];
            auto* x = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i) x[i] = soloFilter[(size_t) c].process (x[i]);
        }
    }
    else
    {
        for (auto& band : bands) band.process (l, r, n); // disabled bands return immediately
    }

    if (r != nullptr && soloBand < 0 && std::abs (pWidth->load() - 100.0f) > 0.5f)
    {
        const float w = pWidth->load() * 0.01f;
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]) * w;
            l[i] = m + s; r[i] = m - s;
        }
    }

    if (useAutoGain && soloBand < 0)
    {
        outPower += avg * (blockPower() - outPower);
        if (inPower > 1.0e-9 && outPower > 1.0e-9)
            autoGain.setTargetValue ((float) juce::jlimit (0.25, 4.0, std::sqrt (inPower / outPower))); // +/-12 dB
    }
    else
    {
        autoGain.setTargetValue (1.0f);
    }
    autoGainDb = juce::Decibels::gainToDecibels (autoGain.getTargetValue());

    outGain.setTargetValue (juce::Decibels::decibelsToGain (pOutGain->load()));
    float blockPeak = 0.0f;
    if (outGain.isSmoothing() || autoGain.isSmoothing() || ! juce::exactlyEqual (outGain.getTargetValue() * autoGain.getTargetValue(), 1.0f))
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = outGain.getNextValue() * autoGain.getNextValue();
            l[i] *= g;
            if (r != nullptr) r[i] *= g;
        }
    }
    for (int c = 0; c < numCh; ++c)
        blockPeak = juce::jmax (blockPeak, buffer.getMagnitude (c, 0, n));
    for (int c = numCh; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, n);

    const auto keep = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
    keep (ioPeak[0], inPkL); keep (ioPeak[1], inPkR);
    keep (ioPeak[2], buffer.getMagnitude (0, 0, n)); keep (ioPeak[3], r != nullptr ? buffer.getMagnitude (1, 0, n) : buffer.getMagnitude (0, 0, n));
    if (blockPeak > peak.load (std::memory_order_relaxed)) peak.store (blockPeak, std::memory_order_relaxed);
    if (feedUi && analyzerMode >= 2) postFifo.push (l, r, n);
}

// ---- Programs ---------------------------------------------------------------
int EEzyQProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String EEzyQProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void EEzyQProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    const auto set = [this] (const juce::String& pid, float value)
    {
        if (auto* p = apvts.getParameter (pid)) p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
    for (int b = 1; b <= kNumBands; ++b)
    {
        const auto d = defaultsFor (b);
        set (bandId (b, "on"), 0.0f);      set (bandId (b, "type"), (float) d.type); set (bandId (b, "freq"), d.freq);
        set (bandId (b, "gain"), 0.0f);    set (bandId (b, "q"), 0.71f);            set (bandId (b, "slope"), 2.0f);
        set (bandId (b, "place"), 0.0f);   set (bandId (b, "dynThr"), -24.0f);      set (bandId (b, "dynRange"), 0.0f);
        set (bandId (b, "solo"), 0.0f);
    }
    set (id::width, 100.0f);
    for (const auto& pb : presets()[(size_t) index].bands)
    {
        const int b = pb.band;
        set (bandId (b, "on"), 1.0f);              set (bandId (b, "type"), (float) pb.type); set (bandId (b, "freq"), pb.freq);
        set (bandId (b, "gain"), pb.gain);         set (bandId (b, "q"), pb.q);              set (bandId (b, "slope"), (float) pb.slope);
        set (bandId (b, "place"), (float) pb.place); set (bandId (b, "dynThr"), pb.dynThr);  set (bandId (b, "dynRange"), pb.dynRange);
    }
    currentProgram = index;
}

// ---- State ------------------------------------------------------------------
void EEzyQProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    state.setProperty ("easy", easyMode.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void EEzyQProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    easyMode = (bool) tree.getProperty ("easy", true);
    apvts.replaceState (tree);
}

juce::AudioProcessorEditor* EEzyQProcessor::createEditor() { return new EEzyQEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EEzyQProcessor(); }
