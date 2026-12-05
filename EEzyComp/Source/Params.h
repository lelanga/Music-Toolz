#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace cp
{
enum class Style { clean = 0, punch, glue, fet, opto, tube, master };
enum class ChannelMode { stereo = 0, dual, midSide, midOnly, sideOnly };

inline const juce::StringArray& styleNames()   { static const juce::StringArray s { "Clean", "Punch", "Glue", "FET", "Opto", "Tube", "Master" }; return s; }
inline const juce::StringArray& channelNames() { static const juce::StringArray s { "Stereo", "Dual L/R", "Mid/Side", "Mid Only", "Side Only" }; return s; }
inline const juce::StringArray& lookaheadNames() { static const juce::StringArray s { "Off", "1 ms", "2 ms", "5 ms", "10 ms" }; return s; }
constexpr float lookaheadMs (int index) noexcept { constexpr float v[] { 0.0f, 1.0f, 2.0f, 5.0f, 10.0f }; return v[index]; }

// Per-style detector/ballistics/colour recipe (original voicings, not models of specific units).
struct StyleRecipe
{
    float rms;          // 0 = peak detector, 1 = RMS detector
    float feedback;     // 0 = feed-forward, 1 = detector reads the compressed output
    float kneeAdd;      // extra knee (dB) on top of the Knee control
    float attackScale, releaseScale;
    float slowRelease;  // slow release multiplier for the two-stage release
    float twoStage;     // fixed weight of the slow release stage (opto-like), used even without Smart Release
    float even, odd;    // saturation colour when Drive > 0
    float targetGr;     // dB of gain reduction Smart Set aims for
};

inline const StyleRecipe& recipe (Style s)
{
    static const StyleRecipe r[] {
        // rms  fb    knee  att   rel   slow  2st   even  odd   target
        { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 4.0f, 0.0f, 0.1f, 0.5f, 4.0f },  // Clean: transparent feed-forward peak
        { 0.4f, 0.0f, 0.0f, 1.0f, 1.0f, 3.0f, 0.0f, 0.2f, 0.6f, 4.0f },  // Punch: lets the front of hits through
        { 0.7f, 0.1f, 4.0f, 1.0f, 1.0f, 4.0f, 0.0f, 0.5f, 0.3f, 2.0f },  // Glue: bus, gentle, RMS-ish
        { 0.0f, 0.6f, 0.0f, 0.4f, 1.0f, 4.0f, 0.0f, 0.2f, 1.0f, 6.0f },  // FET: fast, feedback, odd harmonics
        { 1.0f, 0.5f, 8.0f, 2.5f, 1.0f, 10.0f, 0.5f, 0.7f, 0.2f, 4.0f }, // Opto: slow, two-stage release
        { 0.8f, 0.3f, 12.0f, 1.5f, 1.2f, 6.0f, 0.2f, 1.0f, 0.2f, 3.0f }, // Tube: very soft knee, even harmonics
        { 0.6f, 0.0f, 3.0f, 1.0f, 1.0f, 5.0f, 0.0f, 0.3f, 0.4f, 1.5f },  // Master: clean, smooth
    };
    return r[juce::jlimit (0, 6, (int) s)];
}

namespace id
{
    inline constexpr const char* style      = "style";
    inline constexpr const char* threshold  = "threshold";
    inline constexpr const char* ratio      = "ratio";
    inline constexpr const char* knee       = "knee";
    inline constexpr const char* attack     = "attack";
    inline constexpr const char* release    = "release";
    inline constexpr const char* smartRel   = "smartRelease";
    inline constexpr const char* range      = "range";
    inline constexpr const char* lookahead  = "lookahead";
    inline constexpr const char* punch      = "punch";
    inline constexpr const char* drive      = "drive";
    inline constexpr const char* chMode     = "channelMode";
    inline constexpr const char* link       = "stereoLink";
    inline constexpr const char* sideOffset = "sideOffset";
    inline constexpr const char* scHpf      = "scHpf";
    inline constexpr const char* scExt      = "scExternal";
    inline constexpr const char* scListen   = "scListen";
    inline constexpr const char* width      = "width";
    inline constexpr const char* monoBass   = "monoBass";
    inline constexpr const char* inGain     = "inGain";
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* outGain    = "outGain";
    inline constexpr const char* autoGain   = "autoGain";
    inline constexpr const char* safeClip   = "safeClip";
    inline constexpr const char* delta      = "delta";
}

inline juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi, [] (float a, float b, float v) { return a * std::pow (b / a, v); },
                     [] (float a, float b, float x) { return std::log (x / a) / std::log (b / a); },
                     [] (float a, float b, float x) { return juce::jlimit (a, b, x); } };
}

inline juce::String msText (float v)
{
    return v < 1.0f ? juce::String (v, 2) + " ms" : v < 10.0f ? juce::String (v, 1) + " ms"
         : v < 1000.0f ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000.0f, 2) + " s";
}

inline juce::String hzText (float v)
{
    return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto pid = [] (const String& s) { return ParameterID { s, 1 }; };
    const auto attr = [] (std::function<String (float)> f) { return AudioParameterFloatAttributes().withStringFromValueFunction ([f] (float v, int) { return f (v); }); };
    const auto db  = [] (float v) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    const auto pct = [] (float v) { return String (roundToInt (v)) + " %"; };

    NormalisableRange<float> ratio (1.0f, 20.0f, 0.01f);
    ratio.setSkewForCentre (4.0f);

    l.add (std::make_unique<AudioParameterChoice> (pid (id::style), "Style", styleNames(), 0));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::threshold), "Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -18.0f, attr (db)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::ratio), "Ratio", ratio, 3.0f,
                                                  attr ([] (float v) { return String (v, v < 10.0f ? 1 : 0) + ":1"; })));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::knee), "Knee", NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f, attr (db)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::attack), "Attack", logRange (0.05f, 250.0f), 10.0f, attr (msText)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::release), "Release", logRange (5.0f, 2500.0f), 150.0f, attr (msText)));
    l.add (std::make_unique<AudioParameterBool> (pid (id::smartRel), "Smart Release", true));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::range), "Range", NormalisableRange<float> (1.0f, 40.0f, 0.1f), 40.0f,
                                                  attr ([] (float v) { return v >= 40.0f ? String ("Full") : String (v, 1) + " dB"; })));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::lookahead), "Lookahead", lookaheadNames(), 0));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::punch), "Transient Guard", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, attr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::drive), "Drive", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, attr (pct)));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::chMode), "Channel Mode", channelNames(), 0));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::link), "Stereo Link", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, attr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::sideOffset), "Side Threshold Offset", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, attr (db)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::scHpf), "Sidechain HPF", logRange (20.0f, 10000.0f), 20.0f,
                                                  attr ([] (float v) { return v <= 20.5f ? String ("Off") : hzText (v); })));
    l.add (std::make_unique<AudioParameterBool> (pid (id::scExt), "External Sidechain", false));
    l.add (std::make_unique<AudioParameterBool> (pid (id::scListen), "Sidechain Listen", false));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::width), "Width", NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f, attr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::monoBass), "Mono Bass", NormalisableRange<float> (0.0f, 300.0f, 1.0f), 0.0f,
                                                  attr ([] (float v) { return v < 20.0f ? String ("Off") : String (roundToInt (v)) + " Hz"; })));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::inGain), "Input", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, attr (db)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::mix), "Mix", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, attr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::outGain), "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, attr (db)));
    l.add (std::make_unique<AudioParameterBool> (pid (id::autoGain), "Auto Gain", true));
    l.add (std::make_unique<AudioParameterBool> (pid (id::safeClip), "Safe Clip", true));
    l.add (std::make_unique<AudioParameterBool> (pid (id::delta), "Delta Listen", false));
    return l;
}
} // namespace cp
