#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace lm
{
enum class Style { clean = 0, punch, loud, safe, bus, modern };
enum class ClipType { hard = 0, soft, smooth, cubic, sine, analog };
enum class SatType { tape = 0, tube, warm, transformer, transistor, console, exciter };
enum class Mode { stereo = 0, midSide };

inline const juce::StringArray& styleNames() { static const juce::StringArray s { "Clean", "Punch", "Loud", "Safe", "Bus", "Modern" }; return s; }
inline const juce::StringArray& clipNames()  { static const juce::StringArray s { "Hard", "Soft", "Smooth", "Cubic", "Sine", "Analog" }; return s; }
inline const juce::StringArray& satNames()   { static const juce::StringArray s { "Tape", "Tube", "Warm", "Transformer", "Transistor", "Console", "Exciter" }; return s; }
inline const juce::StringArray& modeNames()  { static const juce::StringArray s { "Stereo", "Mid/Side" }; return s; }
inline const juce::StringArray& osNames()    { static const juce::StringArray s { "Off", "2x", "4x", "8x" }; return s; }
inline const juce::StringArray& ditherNames() { static const juce::StringArray s { "Off", "24-bit", "16-bit", "16-bit shaped" }; return s; }

// Loudness targets (integrated LUFS) and the true-peak ceiling each platform recommends.
struct Target { const char* name; float lufs; float ceiling; };
inline const std::vector<Target>& targets()
{
    static const std::vector<Target> t {
        { "Off", 0.0f, -1.0f },            { "Custom", -14.0f, -1.0f },
        { "Spotify -14", -14.0f, -1.0f },  { "Apple Music -16", -16.0f, -1.0f }, { "YouTube -14", -14.0f, -1.0f },
        { "Amazon -14", -14.0f, -2.0f },   { "Tidal -14", -14.0f, -1.0f },       { "Deezer -15", -15.0f, -1.0f },
        { "SoundCloud -10", -10.0f, -1.0f }, { "Club / DJ -8", -8.0f, -0.3f },   { "CD Loud -9", -9.0f, -0.3f },
        { "Podcast -16", -16.0f, -1.0f },  { "EBU R128 -23", -23.0f, -1.0f },    { "ATSC A/85 -24", -24.0f, -2.0f } };
    return t;
}
inline juce::StringArray targetNames()
{
    juce::StringArray s;
    for (const auto& t : targets()) s.add (t.name);
    return s;
}

// Limiter voicings (original): lookahead scale, release scale, hold, auto-release fast/slow factors.
struct StyleRecipe { float attackScale, releaseScale, holdMs, fast, slow; };
inline const StyleRecipe& recipe (Style s)
{
    static const StyleRecipe r[] {
        { 1.0f, 1.0f, 3.0f,  0.30f, 2.5f },  // Clean: transparent, low distortion
        { 0.6f, 0.8f, 1.0f,  0.20f, 2.0f },  // Punch: shorter attack keeps snap
        { 0.5f, 0.5f, 0.0f,  0.15f, 1.5f },  // Loud: fast and dense
        { 1.4f, 1.6f, 10.0f, 0.50f, 3.0f },  // Safe: longest attack + hold, near-zero distortion
        { 1.0f, 1.2f, 0.0f,  0.60f, 1.2f },  // Bus: even release, gentle glue
        { 0.8f, 0.7f, 2.0f,  0.20f, 2.5f },  // Modern: loud yet clean
    };
    return r[juce::jlimit (0, 5, (int) s)];
}

namespace id
{
    inline constexpr const char* style      = "style";
    inline constexpr const char* gain       = "gain";
    inline constexpr const char* ceiling    = "ceiling";
    inline constexpr const char* truePeak   = "truePeak";
    inline constexpr const char* attack     = "attack";
    inline constexpr const char* autoAttack = "autoAttack";
    inline constexpr const char* release    = "release";
    inline constexpr const char* autoRelease = "autoRelease";
    inline constexpr const char* link       = "link";
    inline constexpr const char* mode       = "mode";
    inline constexpr const char* side       = "sideLimit";
    inline constexpr const char* clipAmt    = "clip";
    inline constexpr const char* clipType   = "clipType";
    inline constexpr const char* oversample = "oversampling";
    inline constexpr const char* satType    = "satType";
    inline constexpr const char* satAmt     = "saturation";
    inline constexpr const char* air        = "air";
    inline constexpr const char* low        = "low";
    inline constexpr const char* width      = "width";
    inline constexpr const char* monoBass   = "monoBass";
    inline constexpr const char* target     = "target";
    inline constexpr const char* custom     = "customTarget";
    inline constexpr const char* ride       = "autoRide";
    inline constexpr const char* dither     = "dither";
    inline constexpr const char* dcFilter   = "dcFilter";
    inline constexpr const char* match      = "levelMatch";
    inline constexpr const char* delta      = "delta";
}

inline juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi, [] (float a, float b, float v) { return a * std::pow (b / a, v); },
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
    const auto ms  = [] (float v) { return v < 10.0f ? String (v, 2) + " ms" : v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; };
    const auto pctOff = [] (float v) { return v < 0.5f ? String ("Off") : String (roundToInt (v)) + " %"; };

    l.add (std::make_unique<AudioParameterChoice> (pid (id::style), "Style", styleNames(), 0));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::gain), "Gain", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 0.0f, attr (db)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::ceiling), "Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.01f), -1.0f,
                                                  attr ([] (float v) { return String (v, 2) + " dB"; })));
    l.add (std::make_unique<AudioParameterBool> (pid (id::truePeak), "True Peak", true));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::attack), "Attack", logRange (0.1f, 5.0f), 2.0f, attr (ms)));
    l.add (std::make_unique<AudioParameterBool> (pid (id::autoAttack), "Auto Attack", true));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::release), "Release", logRange (1.0f, 1000.0f), 80.0f, attr (ms)));
    l.add (std::make_unique<AudioParameterBool> (pid (id::autoRelease), "Auto Release", true));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::link), "Stereo Link", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, attr (pct)));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::mode), "Mode", modeNames(), 0));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::side), "Side Limit", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                                                  attr ([] (float v) { return v > 0.5f ? "+" + String (roundToInt (v)) + " %" : String (roundToInt (v)) + " %"; })));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::clipAmt), "Clip", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, attr (pctOff)));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::clipType), "Clip Type", clipNames(), 1));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::oversample), "Oversampling", osNames(), 2));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::satType), "Saturation Type", satNames(), 0));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::satAmt), "Saturation", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, attr (pctOff)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::air), "Air", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, attr (pctOff)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::low), "Low", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, attr (pctOff)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::width), "Width", NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f, attr (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::monoBass), "Mono Bass", NormalisableRange<float> (0.0f, 300.0f, 1.0f), 0.0f,
                                                  attr ([] (float v) { return v < 20.0f ? String ("Off") : String (roundToInt (v)) + " Hz"; })));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::target), "Loudness Target", targetNames(), 2));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::custom), "Custom Target", NormalisableRange<float> (-30.0f, -5.0f, 0.1f), -14.0f,
                                                  attr ([] (float v) { return String (v, 1) + " LUFS"; })));
    l.add (std::make_unique<AudioParameterBool> (pid (id::ride), "Auto Loudness", false));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::dither), "Dither", ditherNames(), 0));
    l.add (std::make_unique<AudioParameterBool> (pid (id::dcFilter), "DC Filter", true));
    l.add (std::make_unique<AudioParameterBool> (pid (id::match), "Level Match", false));
    l.add (std::make_unique<AudioParameterBool> (pid (id::delta), "Delta", false));
    return l;
}
} // namespace lm
