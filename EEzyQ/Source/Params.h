#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace eq
{
constexpr int kNumBands = 8;

enum class Type  { bell = 0, lowShelf, highShelf, lowCut, highCut, notch, bandPass };
enum class Place { stereo = 0, left, right, mid, side };

inline const juce::StringArray& typeNames()  { static const juce::StringArray s { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" }; return s; }
inline const juce::StringArray& slopeNames() { static const juce::StringArray s { "6 dB/oct", "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct" }; return s; }
inline const juce::StringArray& placeNames() { static const juce::StringArray s { "Stereo", "Left", "Right", "Mid", "Side" }; return s; }
constexpr int slopeDbPerOct (int index) noexcept { constexpr int v[] { 6, 12, 24, 36, 48, 72, 96 }; return v[index]; }

inline bool hasGain (Type t) noexcept { return t == Type::bell || t == Type::lowShelf || t == Type::highShelf; }
inline bool hasSlope (Type t) noexcept { return t == Type::lowCut || t == Type::highCut; }

inline juce::String bandId (int band, const char* name) { return "b" + juce::String (band) + "_" + name; }

namespace id
{
    inline constexpr const char* outGain  = "outGain";
    inline constexpr const char* autoGain = "autoGain";
    inline constexpr const char* analyzer = "analyzer";
    inline constexpr const char* width    = "width";
}

struct BandDefaults { bool on; Type type; float freq; };
inline BandDefaults defaultsFor (int band)
{
    static const BandDefaults d[kNumBands] {
        { false, Type::lowCut, 30.0f },   { false, Type::lowShelf, 90.0f }, { false, Type::bell, 220.0f }, { false, Type::bell, 600.0f },
        { false, Type::bell, 1500.0f },   { false, Type::bell, 4000.0f },   { false, Type::highShelf, 9000.0f }, { false, Type::highCut, 18000.0f } };
    return d[band - 1];
}

inline juce::NormalisableRange<float> freqRange()
{
    return { 10.0f, 30000.0f, [] (float lo, float hi, float v) { return lo * std::pow (hi / lo, v); },
                              [] (float lo, float hi, float f) { return std::log (f / lo) / std::log (hi / lo); },
                              [] (float lo, float hi, float f) { return juce::jlimit (lo, hi, f); } };
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto pid = [] (const String& s) { return ParameterID { s, 1 }; };
    const auto dbText  = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    const auto hzText  = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : (v < 100.0f ? String (v, 1) : String (juce::roundToInt (v))) + " Hz"; };
    const auto qText   = [] (float v, int) { return String (v, v < 10.0f ? 2 : 1); };

    for (int b = 1; b <= kNumBands; ++b)
    {
        const auto d = defaultsFor (b);
        const String p = "Band " + String (b) + " ";
        NormalisableRange<float> qRange (0.1f, 18.0f);
        qRange.setSkewForCentre (1.0f);

        l.add (std::make_unique<AudioParameterBool>  (pid (bandId (b, "on")), p + "On", d.on));
        l.add (std::make_unique<AudioParameterChoice> (pid (bandId (b, "type")), p + "Type", typeNames(), (int) d.type));
        l.add (std::make_unique<AudioParameterFloat> (pid (bandId (b, "freq")), p + "Freq", freqRange(), d.freq,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (hzText)));
        l.add (std::make_unique<AudioParameterFloat> (pid (bandId (b, "gain")), p + "Gain", NormalisableRange<float> (-30.0f, 30.0f, 0.01f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
        l.add (std::make_unique<AudioParameterFloat> (pid (bandId (b, "q")), p + "Q", qRange, 0.71f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (qText)));
        l.add (std::make_unique<AudioParameterChoice> (pid (bandId (b, "slope")), p + "Slope", slopeNames(), 2));
        l.add (std::make_unique<AudioParameterChoice> (pid (bandId (b, "place")), p + "Placement", placeNames(), 0));
        l.add (std::make_unique<AudioParameterFloat> (pid (bandId (b, "dynThr")), p + "Dyn Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -24.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
        l.add (std::make_unique<AudioParameterFloat> (pid (bandId (b, "dynRange")), p + "Dyn Range", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([dbText] (float v, int n) { return juce::exactlyEqual (v, 0.0f) ? String ("Off") : dbText (v, n); })));
        l.add (std::make_unique<AudioParameterBool>  (pid (bandId (b, "solo")), p + "Solo", false));
    }

    l.add (std::make_unique<AudioParameterFloat> (pid (id::outGain), "Output Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (dbText)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::width), "Width", NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));
    l.add (std::make_unique<AudioParameterBool> (pid (id::autoGain), "Auto Gain", false));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::analyzer), "Analyzer", StringArray { "Off", "Pre", "Post", "Pre + Post" }, 3));
    return l;
}
} // namespace eq
