#pragma once
// Shared engine for EEzy SAT (8-band saturator) and EEzy CLIP (8-band clipper).
// Define EEZY_KIND_SAT or EEZY_KIND_CLIP before including.
#include "EEzyDsp.h"
#include "EEzyUI.h"

#if ! defined (EEZY_KIND_SAT) && ! defined (EEZY_KIND_CLIP)
 #error "define EEZY_KIND_SAT or EEZY_KIND_CLIP"
#endif
#if defined (EEZY_KIND_CLIP)
 #define EEZY_IS_CLIP 1
#else
 #define EEZY_IS_CLIP 0
#endif

namespace bf
{
constexpr int kBands = 8;
constexpr int kXovers = kBands - 1;
enum class Mode { stereo = 0, midOnly, sideOnly };

inline const juce::StringArray& typeNames()
{
#if EEZY_IS_CLIP
    static const juce::StringArray s { "Soft", "Hard", "Smooth", "Cubic", "Sine", "Analog" };
#else
    static const juce::StringArray s { "Clean", "Warm", "Tape", "Tube", "Transistor", "Diode" };
#endif
    return s;
}
inline juce::StringArray overrideNames() { juce::StringArray s { "Per band" }; s.addArray (typeNames()); return s; }
inline const juce::StringArray& modeNames() { static const juce::StringArray s { "Stereo", "Mid only", "Side only" }; return s; }
inline const juce::StringArray& osNames() { static const juce::StringArray s { "Off", "2x", "4x" }; return s; }

namespace id
{
    inline constexpr const char* type = "type", *drive = "drive", *tilt = "tilt", *mode = "mode", *os = "oversampling", *mix = "mix",
                                 *width = "width", *monoBass = "monoBass", *ceiling = "ceiling", *inGain = "inGain", *outGain = "outGain",
                                 *autoGain = "autoGain", *delta = "delta";
}
inline juce::String bandId (int b, const char* n) { return "b" + juce::String (b) + "_" + n; }
inline juce::String xoverId (int k) { return "x" + juce::String (k); }
inline float defaultXover (int k) { static const float f[kXovers] { 60, 150, 350, 800, 1800, 4000, 9000 }; return f[k - 1]; }

#if EEZY_IS_CLIP
constexpr float kValMin = -36.0f, kValMax = 0.0f, kValDefault = -6.0f;
inline const char* valName() { return "Threshold"; }
#else
constexpr float kValMin = 0.0f, kValMax = 36.0f, kValDefault = 6.0f;
inline const char* valName() { return "Drive"; }
#endif

inline juce::NormalisableRange<float> freqRange()
{
    return { 20.0f, 20000.0f, [] (float a, float b, float v) { return a * std::pow (b / a, v); },
                              [] (float a, float b, float x) { return std::log (x / a) / std::log (b / a); },
                              [] (float a, float b, float x) { return juce::jlimit (a, b, x); } };
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto pid = [] (const String& s) { return ParameterID { s, 1 }; };
    const auto attr = [] (std::function<String (float)> f) { return AudioParameterFloatAttributes().withStringFromValueFunction ([f] (float v, int) { return f (v); }); };
    const auto db  = [] (float v) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    const auto pct = [] (float v) { return String (roundToInt (v)) + " %"; };
    const auto hz  = [] (float v) { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz"; };

    l.add (std::make_unique<AudioParameterChoice> (pid (id::type), "Type", overrideNames(), 0));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::drive), EEZY_IS_CLIP ? "Push" : "Drive", NormalisableRange<float> (-12.0f, 24.0f, 0.1f), 0.0f, attr (db)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::tilt), "Tilt", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                                                  attr ([] (float v) { return String (roundToInt (v)) + (v > 0 ? " % (highs)" : v < 0 ? " % (lows)" : " %"); })));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::mode), "Mode", modeNames(), 0));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::os), "Oversampling", osNames(), 1));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::mix), "Mix", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, attr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::width), "Width", NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f, attr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::monoBass), "Bass Mono", NormalisableRange<float> (0.0f, 300.0f, 1.0f), 0.0f,
                                                  attr ([] (float v) { return v < 20.0f ? String ("Off") : String (roundToInt (v)) + " Hz"; })));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::ceiling), "Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.1f), EEZY_IS_CLIP ? -0.3f : 0.0f,
                                                  attr ([] (float v) { return String (v, 1) + " dB"; })));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::inGain), "Input", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, attr (db)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::outGain), "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, attr (db)));
    l.add (std::make_unique<AudioParameterBool> (pid (id::autoGain), "Auto Gain", true));
    l.add (std::make_unique<AudioParameterBool> (pid (id::delta), "Delta", false));
    for (int k = 1; k <= kXovers; ++k)
        l.add (std::make_unique<AudioParameterFloat> (pid (xoverId (k)), "Crossover " + String (k), freqRange(), defaultXover (k), attr (hz)));
    for (int b = 1; b <= kBands; ++b)
    {
        const String p = "Band " + String (b) + " ";
        l.add (std::make_unique<AudioParameterBool> (pid (bandId (b, "on")), p + "On", true));
        l.add (std::make_unique<AudioParameterChoice> (pid (bandId (b, "type")), p + "Type", typeNames(), 0));
        l.add (std::make_unique<AudioParameterFloat> (pid (bandId (b, "val")), p + valName(), NormalisableRange<float> (kValMin, kValMax, 0.1f), kValDefault, attr (db)));
        l.add (std::make_unique<AudioParameterFloat> (pid (bandId (b, "mix")), p + "Mix", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, attr (pct)));
    }
    return l;
}

// ---- per-band nonlinearity ----------------------------------------------------
inline float shape (int type, float u) noexcept
{
    using eezy::rtanh;
#if EEZY_IS_CLIP
    // Clipper: unity slope below the knee, bounded to +/-1.
    switch (type)
    {
        case 0:  return rtanh (u);
        case 1:  return juce::jlimit (-1.0f, 1.0f, u);
        case 2:  { const float a = std::abs (u); if (a <= 0.7f) return u; const float y = 0.7f + 0.3f * rtanh ((a - 0.7f) / 0.3f); return u < 0 ? -y : y; }
        case 3:  { const float v = juce::jlimit (-1.0f, 1.0f, u * (2.0f / 3.0f)); return 1.5f * (v - v * v * v / 3.0f); }
        case 4:  return std::abs (u) >= juce::MathConstants<float>::halfPi ? (u < 0 ? -1.0f : 1.0f) : std::sin (u);
        default: return u >= 0.0f ? rtanh (u) : rtanh (u * 1.15f) / 1.15f;
    }
#else
    switch (type)
    {
        case 0:  return rtanh (u);                                                    // Clean
        case 1:  return rtanh (u + 0.12f * u * std::abs (u));                         // Warm: adds 2nd harmonic
        case 2:  return rtanh (u + 0.05f) - 0.0499f;                                  // Tape: bias + soft knee
        case 3:  return u >= 0.0f ? rtanh (u) : rtanh (0.6f * u) / 0.6f;             // Tube: asymmetric
        case 4:  { const float v = juce::jlimit (-1.0f, 1.0f, u * (2.0f / 3.0f)); return 1.5f * (v - v * v * v / 3.0f); } // Transistor
        default: return u >= 0.0f ? 1.0f - std::exp (-u) : -(1.0f - std::exp (0.7f * juce::jmax (u, -20.0f))) / 0.7f;  // Diode
    }
#endif
}

struct Preset
{
    const char* name; const char* category;
    int type;                       // -1 = per band
    float drive, tilt, mix;
    std::array<float, kBands> val;  // per band
    float ceiling = 0.0f, width = 100.0f, monoBass = 0.0f;
    int mode = 0;
};
const std::vector<Preset>& presets();
} // namespace bf

class BandFxProcessor : public juce::AudioProcessor
{
public:
    BandFxProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    ui::IOMeters::Source meters;
    std::array<std::atomic<float>, bf::kBands> bandLevel {}; // dB: band output (SAT) or clip depth (CLIP)
    std::atomic<float> autoGainDb { 0.0f };
    std::atomic<int> editorsOpen { 0 };
    std::atomic<bool> easyMode { true };
    float crossoverHz (int k) const noexcept;
    juce::AudioProcessorValueTreeState apvts;

private:
    static constexpr int kMaxOs = 4;
    void updateOversampling();

    std::array<std::atomic<float>*, bf::kXovers> pX {};
    struct BandParams { std::atomic<float> *on, *type, *val, *mix; };
    std::array<BandParams, bf::kBands> pB {};
    std::atomic<float> *pType, *pDrive, *pTilt, *pMode, *pOs, *pMix, *pWidth, *pMono, *pCeil, *pIn, *pOut, *pAuto, *pDelta;

    double sampleRate = 44100.0;
    int maxBlock = 512, osIndex = -1, osFactor = 1, latency = 0;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 2> oversamplers;
    std::array<eezy::MultiBand<bf::kBands>, 2> split;
    std::array<float, bf::kXovers> designed {};
    double designedRate = 0;
    std::array<std::array<float, 2>, bf::kBands> dcX {}, dcY {};
    std::vector<float> dry; // delayed dry, 2 x ring
    int dryMask = 0, dryPos = 0;
    eezy::Biquad sideHp;
    float monoHz = 0.0f;
    juce::SmoothedValue<float> inSm, outSm, autoSm, widthSm, mixSm;
    double inPower = 0.0, outPower = 0.0;
    std::array<float, bf::kBands> bandAcc {};
    std::atomic<int> currentProgram { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandFxProcessor)
};
