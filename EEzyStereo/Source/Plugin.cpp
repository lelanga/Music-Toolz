// EEzy Stereo by lelanga (EEzy Plugins): 4-band stereo imager with Stereoize, Bass Mono, Mono Guard, scope and correlation.
#include "EEzyDsp.h"
#include "EEzyUI.h"

namespace st
{
constexpr int kBands = 4;
constexpr int kXovers = kBands - 1;

namespace id
{
inline const char* const width = "width";
inline const char* const stereoize = "stereoize";
inline const char* const mono = "monoBass";
inline const char* const guard = "guard";
inline const char* const mid = "midGain";
inline const char* const side = "sideGain";
inline const char* const in = "inGain";
inline const char* const out = "outGain";
inline const char* const autoGain = "autoGain";
} // namespace id

inline juce::String bandId (int b) { return "bw" + juce::String (b); }
inline juce::String xoverId (int k) { return "x" + juce::String (k); }
inline float defaultXover (int k) { constexpr float f[kXovers] { 150.0f, 1000.0f, 5000.0f }; return f[k - 1]; }
inline const char* bandName (int b) { constexpr const char* n[kBands] { "Low", "Low-Mid", "High-Mid", "High" }; return n[b]; }

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto pid = [] (const String& s) { return ParameterID { s, 1 }; };
    const auto attr = [] (std::function<String (float)> f) { return AudioParameterFloatAttributes().withStringFromValueFunction ([f] (float v, int) { return f (v); }); };
    const auto db  = [] (float v) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    const auto pct = [] (float v) { return String (roundToInt (v)) + " %"; };
    const auto hz  = [] (float v) { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz"; };
    const auto add = [&] (const char* i, const char* n, float lo, float hi, float step, float def, std::function<String (float)> f)
    { l.add (std::make_unique<AudioParameterFloat> (pid (i), n, NormalisableRange<float> (lo, hi, step), def, attr (f))); };

    add (id::width, "Width", 0.0f, 200.0f, 1.0f, 100.0f, pct);
    add (id::stereoize, "Stereoize", 0.0f, 100.0f, 1.0f, 0.0f, pct);
    add (id::mono, "Bass Mono", 0.0f, 300.0f, 1.0f, 0.0f, [] (float v) { return v < 20.0f ? String ("Off") : String (roundToInt (v)) + " Hz"; });
    add (id::guard, "Mono Guard", 0.0f, 100.0f, 1.0f, 0.0f, [] (float v) { return v < 1.0f ? String ("Off") : String (roundToInt (v)) + " %"; });
    add (id::mid, "Mid", -12.0f, 12.0f, 0.1f, 0.0f, db);
    add (id::side, "Side", -12.0f, 12.0f, 0.1f, 0.0f, db);
    add (id::in, "Input", -24.0f, 24.0f, 0.01f, 0.0f, db);
    add (id::out, "Output", -24.0f, 24.0f, 0.01f, 0.0f, db);
    l.add (std::make_unique<AudioParameterBool> (pid (id::autoGain), "Auto Gain", true));
    for (int k = 1; k <= kXovers; ++k)
    {
        NormalisableRange<float> r (40.0f, 16000.0f, 1.0f);
        r.setSkewForCentre (1000.0f);
        l.add (std::make_unique<AudioParameterFloat> (pid (xoverId (k)), "Crossover " + String (k), r, defaultXover (k), attr (hz)));
    }
    for (int b = 0; b < kBands; ++b)
        add (bandId (b + 1).toRawUTF8(), (String (bandName (b)) + " Width").toRawUTF8(), 0.0f, 200.0f, 1.0f, 100.0f, pct);
    return l;
}

struct Preset
{
    const char* name; const char* category;
    float width;
    std::array<float, kBands> bands;
    float stereoize, mono, guard, mid, side;
};

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "Init",                 "Mix Bus", 100, { 100, 100, 100, 100 },   0,   0,   0,  0,  0 },
        { "Subtle Glue Width",    "Mix Bus", 100, { 100, 105, 115, 125 },   0,  80,  30,  0,  0 },
        { "Wider Mix Bus",        "Mix Bus", 110, { 100, 110, 125, 140 },   0, 100,  50,  0,  0 },
        { "Tighten Low End",      "Mix Bus", 100, {  0,  70, 100, 100 },   0, 120,   0,  0,  0 },
        { "Mono-Safe Wide",       "Mix Bus", 120, { 100, 120, 130, 140 },   0, 100,  90,  0,  0 },
        { "Master Open Air",      "Mastering", 100, {  90, 100, 112, 135 }, 0,  90,  70,  0,  0 },
        { "Master Gentle Width",  "Mastering", 105, { 100, 105, 110, 115 }, 0,  70,  60,  0,  0 },
        { "Master Centre Focus",  "Mastering",  95, {  80,  95, 105, 115 }, 0, 100,  60,  1, -1 },
        { "Streaming Safe",       "Mastering", 100, { 100, 100, 105, 110 }, 0, 100, 100,  0,  0 },
        { "Vocal Air Widen",      "Vocals",  100, {   0,  70, 110, 150 },  20, 150,  70,  0,  0 },
        { "Vocal Stereoize",      "Vocals",  100, {   0,  60, 100, 120 },  45, 150,  80,  0,  0 },
        { "Narrow Lead Vocal",    "Vocals",   60, {   0,  60,  60,  60 },   0, 120,   0,  0,  0 },
        { "Wide Pad",             "Instruments", 130, {   0, 150, 180, 200 }, 0, 120, 70,  0,  0 },
        { "Synth Super Wide",     "Instruments", 150, {  60, 150, 190, 200 }, 25, 140, 70, -1, 2 },
        { "Guitar Spread",        "Instruments", 120, {  80, 120, 140, 160 }, 0, 100, 60,  0,  0 },
        { "Piano Open",           "Instruments", 115, { 100, 120, 130, 140 }, 0,  90, 50,  0,  0 },
        { "Strings Stage",        "Instruments", 125, {  70, 120, 150, 170 }, 15, 100, 70, 0,  0 },
        { "Drum Bus Punch",       "Instruments", 100, {   0,  90, 100, 110 }, 0, 140, 50,  1,  0 },
        { "Overheads Wide",       "Instruments", 130, {  50, 110, 150, 180 }, 0, 160, 70,  0,  0 },
        { "Log Drum Centre",      "Instruments",  90, {   0,  50, 100, 100 }, 0, 170, 0,   1, -1 },
        { "Amapiano Pad Widen",   "Instruments", 140, {   0, 140, 180, 200 }, 20, 130, 70, 0,  0 },
        { "Mono Compatible",      "Fix",      50, {  50,  50,  50,  50 },   0, 100,  100, 0,  0 },
        { "Make Mono",            "Fix",       0, { 100, 100, 100, 100 },   0,   0,    0, 0,  0 },
        { "Fix Phasey Stereo",    "Fix",     100, {   0, 100,  90,  80 },   0, 120,  100, 0,  0 },
        { "Stereoize Mono Source","Fix",     100, { 100, 100, 100, 100 },  80, 150,  80, 0,  0 },
        { "Side Boost",           "Creative", 100, { 100, 130, 160, 200 }, 0, 100,  60,  -2, 4 },
        { "Ultra Wide Shimmer",   "Creative", 170, {  80, 170, 200, 200 }, 60, 130,  70, -1, 2 },
    };
    return p;
}
} // namespace st

class StereoProcessor : public juce::AudioProcessor
{
public:
    StereoProcessor()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          apvts (*this, nullptr, "EEzyStereo", st::createLayout())
    {
        const auto get = [this] (const juce::String& s) { auto* p = apvts.getRawParameterValue (s); jassert (p != nullptr); return p; };
        pWidth = get (st::id::width); pStz = get (st::id::stereoize); pMono = get (st::id::mono); pGuard = get (st::id::guard);
        pMid = get (st::id::mid); pSide = get (st::id::side); pIn = get (st::id::in); pOut = get (st::id::out); pAuto = get (st::id::autoGain);
        for (int k = 1; k <= st::kXovers; ++k) pX[(size_t) k - 1] = get (st::xoverId (k));
        for (int b = 1; b <= st::kBands; ++b) pB[(size_t) b - 1] = get (st::bandId (b));
    }

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
    }

    float crossoverHz (int k) const noexcept
    {
        float f = pX[0]->load();
        for (int i = 1; i <= k; ++i) f = juce::jmax (f * 1.15f, pX[(size_t) i]->load());
        return juce::jmin (f, 20000.0f);
    }

    void prepareToPlay (double sr, int) override
    {
        sampleRate = sr;
        const auto init = [sr] (juce::SmoothedValue<float>& v, double secs, float value) { v.reset (sr, secs); v.setCurrentAndTargetValue (value); };
        init (inSm, 0.03, juce::Decibels::decibelsToGain (pIn->load()));
        init (outSm, 0.03, juce::Decibels::decibelsToGain (pOut->load()));
        init (midSm, 0.03, juce::Decibels::decibelsToGain (pMid->load()));
        init (sideSm, 0.03, juce::Decibels::decibelsToGain (pSide->load()));
        init (widthSm, 0.03, pWidth->load() * 0.01f);
        init (stzSm, 0.03, pStz->load() * 0.01f);
        init (autoSm, 0.3, 1.0f);
        for (int b = 0; b < st::kBands; ++b) init (bandSm[(size_t) b], 0.03, pB[(size_t) b]->load() * 0.01f);
        msSplit.reset(); ssSplit.reset();
        designed = {}; monoHz = 0.0f;
        sideHp1.reset(); sideHp2.reset(); stzHp.reset();
        for (auto& a : stzAp) a.reset();
        emS = {}; emM = {};
        inPower = outPower = 0.0;
        sumLL = sumRR = sumLR = sumMM = sumSS = 0.0;
        scopePos = 0;
        for (auto& a : scope) a.store (0.0f);
        redesign (true);
        const double fs[4] { 230.0, 640.0, 1700.0, 4300.0 };
        for (int i = 0; i < 4; ++i) stzAp[(size_t) i].allPass (fs[i], sr, 0.6);
        stzHp.highPass (250.0, sr);
    }
    void releaseResources() override {}

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        const int n = buffer.getNumSamples();
        if (buffer.getNumChannels() < 2 || n == 0) return;
        auto* l = buffer.getWritePointer (0);
        auto* r = buffer.getWritePointer (1);

        redesign (false);
        inSm.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
        outSm.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
        midSm.setTargetValue (juce::Decibels::decibelsToGain (pMid->load()));
        sideSm.setTargetValue (juce::Decibels::decibelsToGain (pSide->load()));
        widthSm.setTargetValue (pWidth->load() * 0.01f);
        stzSm.setTargetValue (pStz->load() * 0.01f);
        for (int b = 0; b < st::kBands; ++b) bandSm[(size_t) b].setTargetValue (pB[(size_t) b]->load() * 0.01f);
        const float mbHz = pMono->load();
        if (mbHz >= 20.0f && ! juce::exactlyEqual (mbHz, monoHz))
        {
            monoHz = mbHz; sideHp1.highPass (mbHz, sampleRate); sideHp2 = sideHp1; sideHp2.reset();
        }
        const bool useMono = mbHz >= 20.0f;
        const float guard = pGuard->load() * 0.01f;
        const float minCorr = guard * 0.5f;
        const float guardK = std::sqrt ((1.0f - minCorr) / (1.0f + minCorr));
        const bool autoOn = pAuto->load() > 0.5f;
        const float eAvg = 1.0f - std::exp (-1.0f / (0.05f * (float) sampleRate));
        const float mAvg = 1.0f - std::exp (-1.0f / (0.3f * (float) sampleRate));
        const double avg = 1.0 - std::exp (-(double) n / (1.5 * sampleRate));
        double inSum = 0.0, outSum = 0.0;
        float inPk[2] { 0, 0 }, outPk[2] { 0, 0 };

        for (int i = 0; i < n; ++i)
        {
            const float gIn = inSm.getNextValue();
            const float xl = l[i] * gIn, xr = r[i] * gIn;
            inPk[0] = juce::jmax (inPk[0], std::abs (l[i])); inPk[1] = juce::jmax (inPk[1], std::abs (r[i]));
            inSum += (double) xl * xl + (double) xr * xr;
            const float m = 0.5f * (xl + xr) * midSm.getNextValue();
            const float s = 0.5f * (xl - xr) * sideSm.getNextValue();
            float mb[st::kBands], sb[st::kBands];
            msSplit.split (m, mb); ssSplit.split (s, sb);
            const float gw = widthSm.getNextValue();
            float mo = 0.0f, so = 0.0f;
            for (int b = 0; b < st::kBands; ++b)
            {
                emM[(size_t) b] += eAvg * (mb[b] * mb[b] - emM[(size_t) b]);
                emS[(size_t) b] += eAvg * (sb[b] * sb[b] - emS[(size_t) b]);
                float w = bandSm[(size_t) b].getNextValue() * gw;
                if (guard > 0.0f && w > 1.0f)
                {
                    const float lim = guardK * std::sqrt (emM[(size_t) b] / (emS[(size_t) b] + 1.0e-12f));
                    w = juce::jmax (1.0f, juce::jmin (w, lim));
                }
                mo += mb[b];
                so += sb[b] * w;
            }
            const float stz = stzSm.getNextValue();
            if (stz > 0.0f)
            {
                float d = mo;
                for (auto& a : stzAp) d = a.process (d);
                so += stzHp.process (d) * stz * 0.7f;
            }
            if (useMono) so = sideHp2.process (sideHp1.process (so));
            float ol = mo + so, orr = mo - so;
            outSum += (double) ol * ol + (double) orr * orr;

            // meters: correlation / width of the output
            sumLL += mAvg * ((double) ol * ol - sumLL); sumRR += mAvg * ((double) orr * orr - sumRR);
            sumLR += mAvg * ((double) ol * orr - sumLR);
            sumMM += mAvg * ((double) mo * mo - sumMM); sumSS += mAvg * ((double) so * so - sumSS);
            if ((i & 1) == 0)
            {
                const int p = scopePos;
                scope[(size_t) p * 2].store (ol, std::memory_order_relaxed);
                scope[(size_t) p * 2 + 1].store (orr, std::memory_order_relaxed);
                scopePos = (p + 1) & (kScope - 1);
                scopeHead.store (scopePos, std::memory_order_relaxed);
            }
            const float g = outSm.getNextValue() * autoSm.getNextValue();
            ol *= g; orr *= g;
            l[i] = ol; r[i] = orr;
            outPk[0] = juce::jmax (outPk[0], std::abs (ol)); outPk[1] = juce::jmax (outPk[1], std::abs (orr));
        }

        if (autoOn)
        {
            inPower += avg * (inSum / (double) (n * 2) - inPower);
            outPower += avg * (outSum / (double) (n * 2) - outPower);
            if (inPower > 1.0e-9 && outPower > 1.0e-9)
                autoSm.setTargetValue ((float) juce::jlimit (0.5, 2.0, std::sqrt (inPower / outPower)));
        }
        else autoSm.setTargetValue (1.0f);
        autoGainDb = juce::Decibels::gainToDecibels (autoSm.getTargetValue());

        const double den = std::sqrt (sumLL * sumRR);
        correlation = den > 1.0e-12 ? (float) juce::jlimit (-1.0, 1.0, sumLR / den) : 1.0f;
        widthMeter = (sumMM + sumSS) > 1.0e-12 ? (float) std::sqrt (sumSS / (sumMM + sumSS)) : 0.0f;
        for (int b = 0; b < st::kBands; ++b)
            bandWidth[(size_t) b] = (emM[(size_t) b] + emS[(size_t) b]) > 1.0e-12f ? std::sqrt (emS[(size_t) b] / (emM[(size_t) b] + emS[(size_t) b])) : 0.0f;
        eezy::peakStore (meters.inL, inPk[0]); eezy::peakStore (meters.inR, inPk[1]);
        eezy::peakStore (meters.outL, outPk[0]); eezy::peakStore (meters.outR, outPk[1]);
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return (int) st::presets().size(); }
    int getCurrentProgram() override { return currentProgram.load(); }
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, getNumPrograms()) ? juce::String (st::presets()[(size_t) i].name) : juce::String(); }
    void changeProgramName (int, const juce::String&) override {}

    void setCurrentProgram (int index) override
    {
        if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
        const auto set = [this] (const juce::String& pid, float v) { if (auto* p = apvts.getParameter (pid)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        const auto& p = st::presets()[(size_t) index];
        set (st::id::width, p.width); set (st::id::stereoize, p.stereoize); set (st::id::mono, p.mono); set (st::id::guard, p.guard);
        set (st::id::mid, p.mid); set (st::id::side, p.side); set (st::id::in, 0.0f); set (st::id::out, 0.0f); set (st::id::autoGain, 1.0f);
        for (int k = 1; k <= st::kXovers; ++k) set (st::xoverId (k), st::defaultXover (k));
        for (int b = 1; b <= st::kBands; ++b) set (st::bandId (b), p.bands[(size_t) b - 1]);
        currentProgram = index;
    }

    void getStateInformation (juce::MemoryBlock& dest) override
    {
        auto state = apvts.copyState();
        state.setProperty ("program", currentProgram.load(), nullptr);
        state.setProperty ("easy", easyMode.load(), nullptr);
        if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
    }
    void setStateInformation (const void* data, int size) override
    {
        auto xml = getXmlFromBinary (data, size);
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
        auto tree = juce::ValueTree::fromXml (*xml);
        currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
        easyMode = (bool) tree.getProperty ("easy", true);
        apvts.replaceState (tree);
    }

    static constexpr int kScope = 512;
    ui::IOMeters::Source meters;
    std::array<std::atomic<float>, kScope * 2> scope {};
    std::atomic<float> correlation { 1.0f }, widthMeter { 0.0f }, autoGainDb { 0.0f };
    std::array<std::atomic<float>, st::kBands> bandWidth {};
    std::atomic<int> currentProgram { 0 }, scopeHead { 0 };
    std::atomic<bool> easyMode { true };
    juce::AudioProcessorValueTreeState apvts;

private:
    void redesign (bool force)
    {
        std::array<float, st::kXovers> f {};
        bool changed = force;
        for (int k = 0; k < st::kXovers; ++k) { f[(size_t) k] = crossoverHz (k); changed |= ! juce::exactlyEqual (f[(size_t) k], designed[(size_t) k]); }
        if (! changed) return;
        designed = f;
        msSplit.design (f, sampleRate);
        ssSplit.design (f, sampleRate);
    }

    std::array<std::atomic<float>*, st::kXovers> pX {};
    std::array<std::atomic<float>*, st::kBands> pB {};
    std::atomic<float> *pWidth, *pStz, *pMono, *pGuard, *pMid, *pSide, *pIn, *pOut, *pAuto;
    double sampleRate = 44100.0;
    eezy::MultiBand<st::kBands> msSplit, ssSplit;
    std::array<float, st::kXovers> designed {};
    eezy::Biquad sideHp1, sideHp2, stzHp;
    std::array<eezy::Biquad, 4> stzAp;
    float monoHz = 0.0f;
    std::array<float, st::kBands> emS {}, emM {};
    juce::SmoothedValue<float> inSm, outSm, midSm, sideSm, widthSm, stzSm, autoSm;
    std::array<juce::SmoothedValue<float>, st::kBands> bandSm;
    double inPower = 0.0, outPower = 0.0;
    double sumLL = 0, sumRR = 0, sumLR = 0, sumMM = 0, sumSS = 0;
    int scopePos = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StereoProcessor)
};

// ---- Editor ------------------------------------------------------------------
namespace stui
{
using namespace st;

class BandView : public juce::Component
{
public:
    explicit BandView (StereoProcessor& p) : proc (p) {}
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::card); g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
        g.setColour (col::cardEdge); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 10.0f, 1.0f);
        const auto a = plot();
        g.saveState(); g.reduceClipRegion (a.toNearestInt());
        float x0 = a.getX();
        for (int b = 0; b < kBands; ++b)
        {
            const float x1 = b < kXovers ? xFor (proc.crossoverHz (b)) : a.getRight();
            const auto c = col::band[(size_t) b];
            const float setting = proc.apvts.getRawParameterValue (bandId (b + 1))->load() * proc.apvts.getRawParameterValue (id::width)->load() * 0.01f;
            const float h = a.getHeight() * juce::jlimit (0.0f, 1.0f, setting / 400.0f);
            const float live = a.getHeight() * juce::jlimit (0.0f, 1.0f, proc.bandWidth[(size_t) b].load());
            g.setColour (c.withAlpha (0.10f)); g.fillRect (x0, a.getY(), x1 - x0, a.getHeight());
            g.setColour (c.withAlpha (0.55f)); g.fillRect (x0 + 3.0f, a.getBottom() - live, x1 - x0 - 6.0f, live);
            g.setColour (c); g.fillRect (x0 + 2.0f, a.getBottom() - h - 1.0f, x1 - x0 - 4.0f, 2.0f);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.setColour (col::text.withAlpha (0.9f));
            g.drawText (juce::String (bandName (b)) + "  " + juce::String (juce::roundToInt (setting)) + " %",
                        juce::Rectangle<float> (x0, a.getY() + 4.0f, x1 - x0, 18.0f), juce::Justification::centred);
            x0 = x1;
        }
        g.restoreState();
        for (int k = 0; k < kXovers; ++k)
        {
            const float x = xFor (proc.crossoverHz (k));
            g.setColour (col::text.withAlpha (k == hover || k == dragging ? 0.9f : 0.35f));
            g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
            g.setColour (col::dim.brighter (0.5f));
            g.fillRoundedRectangle (x - 4.0f, a.getCentreY() - 12.0f, 8.0f, 24.0f, 3.0f);
        }
        g.setFont (juce::FontOptions (10.0f)); g.setColour (col::dim);
        for (const float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            g.drawText (f >= 1000.0f ? juce::String (f / 1000.0f, 0) + "k" : juce::String ((int) f), juce::Rectangle<float> (xFor (f) - 20.0f, a.getBottom() + 1.0f, 40.0f, 12.0f), juce::Justification::centred);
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
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (40.0f, 16000.0f, f)));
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
    StereoProcessor& proc;
    int hover = -1, dragging = -1;
};

// Goniometer (M up, S sideways) with correlation and width read-outs.
class Scope : public juce::Component
{
public:
    explicit Scope (StereoProcessor& p) : proc (p) {}
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (col::card); g.fillRoundedRectangle (b, 10.0f);
        g.setColour (col::cardEdge); g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        auto r = b.reduced (10.0f);
        auto bottom = r.removeFromBottom (44.0f);
        const float side = juce::jmin (r.getWidth(), r.getHeight());
        const auto sq = r.withSizeKeepingCentre (side, side);
        g.setColour (col::well); g.fillRoundedRectangle (sq, 6.0f);
        const auto c = sq.getCentre(); const float k = side * 0.46f;
        g.setColour (col::track);
        g.drawLine (c.x - k, c.y, c.x + k, c.y); g.drawLine (c.x, c.y - k, c.x, c.y + k);
        g.drawLine (c.x - k, c.y + k, c.x + k, c.y - k, 0.6f); g.drawLine (c.x - k, c.y - k, c.x + k, c.y + k, 0.6f);
        g.setFont (juce::FontOptions (9.5f)); g.setColour (col::dim);
        g.drawText ("M", juce::Rectangle<float> (c.x - 10, sq.getY() + 1, 20, 12), juce::Justification::centred);
        g.drawText ("S", juce::Rectangle<float> (sq.getRight() - 14, c.y - 6, 12, 12), juce::Justification::centred);
        g.drawText ("L", juce::Rectangle<float> (sq.getX() + 2, sq.getY() + 2, 12, 12), juce::Justification::centred);
        g.drawText ("R", juce::Rectangle<float> (sq.getRight() - 14, sq.getY() + 2, 12, 12), juce::Justification::centred);
        g.saveState(); g.reduceClipRegion (sq.toNearestInt());
        const int start = (writePos + 0) & (StereoProcessor::kScope - 1);
        for (int j = 0; j < StereoProcessor::kScope; ++j)
        {
            const int i = (start + j) & (StereoProcessor::kScope - 1);
            const float l = snap[(size_t) i * 2], rr = snap[(size_t) i * 2 + 1];
            const float m = 0.5f * (l + rr), s = 0.5f * (l - rr);
            const float age = (float) j / (float) StereoProcessor::kScope;
            g.setColour (col::accent.withAlpha (0.08f + 0.5f * age));
            g.fillRect (c.x + s * k * 1.9f - 1.0f, c.y - m * k * 1.9f - 1.0f, 2.0f, 2.0f);
        }
        g.restoreState();
        // correlation bar
        auto cb = bottom.removeFromTop (14.0f).reduced (4.0f, 3.0f);
        g.setColour (col::well); g.fillRoundedRectangle (cb, 3.0f);
        const float cx = cb.getCentreX() + corr * cb.getWidth() * 0.5f;
        g.setColour (corr < 0.0f ? col::band[4] : col::accent);
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (cx, cb.getCentreX()), cb.getY(), std::abs (cx - cb.getCentreX()) + 1.0f, cb.getHeight()), 3.0f);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold)); g.setColour (col::text);
        g.drawText ("Correlation " + juce::String (corr, 2) + "     Width " + juce::String (juce::roundToInt (width * 100.0f)) + " %", bottom, juce::Justification::centred);
    }
    void tick()
    {
        for (size_t i = 0; i < snap.size(); ++i) snap[i] = proc.scope[i].load (std::memory_order_relaxed);
        writePos = proc.scopeHead.load (std::memory_order_relaxed);
        const auto sm = [] (float& v, float t) { v += 0.35f * (t - v); };
        sm (corr, proc.correlation.load()); sm (width, proc.widthMeter.load());
        repaint();
    }
private:
    StereoProcessor& proc;
    std::array<float, StereoProcessor::kScope * 2> snap {};
    int writePos = 0;
    float corr = 1.0f, width = 0.0f;
};
} // namespace stui

class StereoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StereoEditor (StereoProcessor& p)
        : AudioProcessorEditor (p), proc (p), view (p), scope (p),
          easyStereo ("STEREO", col::band[2]), easyOut ("OUTPUT", col::accent),
          exBands ("BAND WIDTH", col::band[1]), exStereo ("STEREO", col::band[2]), exTone ("MID / SIDE", col::band[5]), exOut ("OUTPUT", col::accent)
    {
        auto& s = p.apvts;
        using namespace ui;
        const auto violet = col::band[2], pink = col::band[3], amber = col::band[5], teal = col::accent;
        easyStereo.add<Knob> (s, st::id::width, "Width", violet);
        easyStereo.add<Knob> (s, st::id::stereoize, "Stereoize", pink);
        easyStereo.add<Knob> (s, st::id::mono, "Bass Mono", violet);
        easyStereo.add<Knob> (s, st::id::guard, "Mono Guard", amber);
        easyOut.add<Knob> (s, st::id::out, "Output", col::text);
        easyOut.add<Toggle> (s, st::id::autoGain, "Auto Gain", teal);

        const juce::Colour bc[4] { col::band[0], col::band[1], col::band[2], col::band[3] };
        for (int b = 0; b < st::kBands; ++b) exBands.add<Knob> (s, st::bandId (b + 1), st::bandName (b), bc[b]);
        exStereo.add<Knob> (s, st::id::width, "Width", violet);
        exStereo.add<Knob> (s, st::id::stereoize, "Stereoize", pink);
        exStereo.add<Knob> (s, st::id::mono, "Bass Mono", violet);
        exStereo.add<Knob> (s, st::id::guard, "Mono Guard", amber);
        exTone.add<Knob> (s, st::id::mid, "Mid", col::text);
        exTone.add<Knob> (s, st::id::side, "Side", col::text);
        exOut.add<Knob> (s, st::id::in, "Input", col::text);
        exOut.add<Knob> (s, st::id::out, "Output", col::text);
        exOut.add<Toggle> (s, st::id::autoGain, "Auto", teal);

        addAndMakeVisible (content);
        juce::String lastCat;
        for (size_t i = 0; i < st::presets().size(); ++i)
        {
            const auto& pr = st::presets()[i];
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
        meters.showGr = false;

        for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevButton, &nextButton, &easyButton, &expertButton, &view, &scope, &meters,
                                                                  &easyStereo, &easyOut, &exBands, &exStereo, &exTone, &exOut })
            content.addAndMakeVisible (c);

        setLookAndFeel (&lnf);
        setResizable (true, true);
        setResizeLimits (kBaseW * 6 / 10, kBaseH * 6 / 10, kBaseW * 2, kBaseH * 2);
        getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
        setSize (kBaseW, kBaseH);
        setEasy (proc.easyMode.load());
        startTimerHz (30);
    }
    ~StereoEditor() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) getHeight(), false));
        g.fillAll();
        g.addTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kBaseW));
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.setColour (col::text);
        g.drawText ("EEzy", 18, 12, 70, 32, juce::Justification::centredLeft);
        g.setGradientFill (juce::ColourGradient (col::band[1], 84.0f, 0.0f, col::band[2], 190.0f, 0.0f, false));
        g.drawText ("Stereo", 82, 12, 110, 32, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("by lelanga", 178, 22, 90, 20, juce::Justification::centredLeft);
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
        auto bottom = r.removeFromBottom (170);
        r.removeFromBottom (8);
        meters.setBounds (r.removeFromRight (140));
        r.removeFromRight (8);
        scope.setBounds (r.removeFromRight (300));
        r.removeFromRight (8);
        view.setBounds (r);
        const bool easy = proc.easyMode.load();
        const int total = easy ? 6 : 13;
        const int unit = (bottom.getWidth() - 8 * (easy ? 1 : 3)) / total;
        const auto take = [&] (juce::Component& c, int units, bool last = false)
        { c.setBounds (last ? bottom : bottom.removeFromLeft (unit * units)); if (! last) bottom.removeFromLeft (8); };
        if (easy) { take (easyStereo, 4); take (easyOut, 2, true); }
        else { take (exBands, 4); take (exStereo, 4); take (exTone, 2); take (exOut, 3, true); }
    }

private:
    static constexpr int kBaseW = 1100, kBaseH = 560;
    void timerCallback() override
    {
        view.tick(); scope.tick();
        const bool autoOn = proc.apvts.getRawParameterValue (st::id::autoGain)->load() > 0.5f;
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
        for (auto* c : { &easyStereo, &easyOut }) c->setVisible (easy);
        for (auto* c : { &exBands, &exStereo, &exTone, &exOut }) c->setVisible (! easy);
        resized();
    }

    StereoProcessor& proc;
    ui::LookAndFeel lnf;
    juce::Component content;
    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, easyButton { "Easy" }, expertButton { "Expert" };
    stui::BandView view;
    stui::Scope scope;
    ui::IOMeters meters;
    ui::Card easyStereo, easyOut, exBands, exStereo, exTone, exOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StereoEditor)
};

juce::AudioProcessorEditor* StereoProcessor::createEditor() { return new StereoEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StereoProcessor(); }
