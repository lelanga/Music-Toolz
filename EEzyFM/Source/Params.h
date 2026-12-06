#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace ez
{
constexpr int kNumOps = 4;
constexpr int kMaxVoices = 16;

// ---- Algorithms ----------------------------------------------------------
// Operators are numbered 1..4 (index 0..3). An operator may only modulate a
// lower-numbered one, so rendering top-down (4 -> 1) is always valid.
// Op 4 is the top of every algorithm and carries the feedback loop.
struct Algorithm
{
    std::array<uint8_t, kNumOps> modMask; // bit j set in modMask[i] => op j modulates op i
    uint8_t carrierMask;                  // bit i set => op i goes to the output
};

constexpr uint8_t bit (int opNumber) { return uint8_t (1u << (opNumber - 1)); }

inline const std::array<Algorithm, 8>& algorithms()
{
    static const std::array<Algorithm, 8> a {{
        { { bit(2), bit(3), bit(4), 0 },                 bit(1) },                 // 1: 4>3>2>1
        { { bit(2), bit(3) | bit(4), 0, 0 },             bit(1) },                 // 2: (4+3)>2>1
        { { bit(2) | bit(3), 0, bit(4), 0 },             bit(1) },                 // 3: 4>3>1, 2>1
        { { bit(2) | bit(3), bit(4), bit(4), 0 },        bit(1) },                 // 4: diamond
        { { 0, bit(3), bit(4), 0 },                      bit(1) | bit(2) },        // 5: 4>3>2 + 1
        { { bit(2), 0, bit(4), 0 },                      bit(1) | bit(3) },        // 6: two pairs
        { { bit(4), bit(4), bit(4), 0 },                 bit(1) | bit(2) | bit(3) },// 7: 4 > all
        { { 0, 0, 0, 0 },                                bit(1) | bit(2) | bit(3) | bit(4) } // 8: additive
    }};
    return a;
}

// ---- Parameter IDs -------------------------------------------------------
inline juce::String opId (int op, const char* name) { return "op" + juce::String (op) + "_" + name; }

namespace id
{
    inline constexpr const char* algorithm = "algorithm";
    inline constexpr const char* feedback  = "feedback";
    inline constexpr const char* voices    = "voices";
    inline constexpr const char* mode      = "mode";
    inline constexpr const char* glide     = "glide";
    inline constexpr const char* bendRange = "bendRange";
    inline constexpr const char* fltType   = "fltType";
    inline constexpr const char* cutoff    = "cutoff";
    inline constexpr const char* resonance = "resonance";
    inline constexpr const char* dlyTime   = "dlyTime";
    inline constexpr const char* dlyFb     = "dlyFeedback";
    inline constexpr const char* dlyMix    = "dlyMix";
    inline constexpr const char* revSize   = "revSize";
    inline constexpr const char* revDamp   = "revDamp";
    inline constexpr const char* revMix    = "revMix";
    inline constexpr const char* satDrive  = "satDrive";
    inline constexpr const char* satMix    = "satMix";
    inline constexpr const char* chRate    = "chorusRate";
    inline constexpr const char* chDepth   = "chorusDepth";
    inline constexpr const char* chMix     = "chorusMix";
    inline constexpr const char* mpeOn     = "mpeOn";
    inline constexpr const char* mpeBend   = "mpeBendRange";
    inline constexpr const char* mpePress  = "mpePressure";
    inline constexpr const char* mpeTimbre = "mpeTimbre";
    inline constexpr const char* gain      = "gain";
    inline constexpr const char* ceiling   = "ceiling";
    inline constexpr const char* width     = "width";
    inline constexpr const char* autoLevel = "autoLevel";
}

enum class VoiceMode { poly = 0, mono, legato };

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto pid = [] (const String& s) { return ParameterID { s, 1 }; };
    const auto fl = [&] (const String& s, const String& name, NormalisableRange<float> r, float def, const String& unit = {})
    {
        auto toText = [unit] (float v, int)
        {
            if (unit == "Hz") return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : (v < 10.0f ? String (v, 2) : String (roundToInt (v))) + " Hz";
            if (unit == "s")  return v < 1.0f ? (v < 0.01f ? String (v * 1000.0f, 1) : String (roundToInt (v * 1000.0f))) + " ms" : String (v, 2) + " s";
            return String (v, std::abs (v) >= 10.0f ? 1 : 2) + (unit.isEmpty() ? String() : " " + unit);
        };
        return std::make_unique<AudioParameterFloat> (pid (s), name, r, def,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (toText));
    };
    const auto skewed = [] (float lo, float hi, float centre, float step = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    };

    l.add (std::make_unique<AudioParameterChoice> (pid (id::algorithm), "Algorithm",
                                                   StringArray { "1", "2", "3", "4", "5", "6", "7", "8" }, 0));
    l.add (fl (id::feedback, "Feedback", { 0.0f, 1.0f }, 0.0f));

    for (int op = 1; op <= kNumOps; ++op)
    {
        const String p = "Op" + String (op) + " ";
        l.add (fl (opId (op, "ratio"),   p + "Ratio",   skewed (0.5f, 16.0f, 3.0f, 0.01f), 1.0f));
        l.add (fl (opId (op, "fine"),    p + "Fine",    { -50.0f, 50.0f, 0.1f }, 0.0f, "ct"));
        l.add (fl (opId (op, "level"),   p + "Level",   { 0.0f, 1.0f }, op == 1 ? 1.0f : 0.0f));
        l.add (fl (opId (op, "vel"),     p + "Velocity",{ 0.0f, 1.0f }, 0.5f));
        l.add (fl (opId (op, "attack"),  p + "Attack",  skewed (0.0005f, 8.0f, 0.15f), 0.002f, "s"));
        l.add (fl (opId (op, "decay"),   p + "Decay",   skewed (0.005f, 10.0f, 0.6f), 0.4f, "s"));
        l.add (fl (opId (op, "sustain"), p + "Sustain", { 0.0f, 1.0f }, 0.7f));
        l.add (fl (opId (op, "release"), p + "Release", skewed (0.005f, 10.0f, 0.6f), 0.3f, "s"));
    }

    l.add (std::make_unique<AudioParameterInt> (pid (id::voices), "Voices", 1, kMaxVoices, 8));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::mode), "Voice Mode", StringArray { "Poly", "Mono", "Legato" }, 0));
    l.add (fl (id::glide, "Glide", skewed (0.0f, 2.0f, 0.2f), 0.0f, "s"));
    l.add (std::make_unique<AudioParameterInt> (pid (id::bendRange), "Bend Range", 0, 24, 2));

    l.add (std::make_unique<AudioParameterChoice> (pid (id::fltType), "Filter Type", StringArray { "Low", "Band", "High" }, 0));
    l.add (fl (id::cutoff, "Cutoff", skewed (20.0f, 20000.0f, 1000.0f), 20000.0f, "Hz"));
    l.add (fl (id::resonance, "Resonance", { 0.0f, 1.0f }, 0.1f));

    l.add (fl (id::dlyTime, "Delay Time", skewed (0.01f, 1.5f, 0.35f), 0.33f, "s"));
    l.add (fl (id::dlyFb, "Delay Feedback", { 0.0f, 0.95f }, 0.35f));
    l.add (fl (id::dlyMix, "Delay Mix", { 0.0f, 1.0f }, 0.0f));

    l.add (fl (id::revSize, "Reverb Size", { 0.0f, 1.0f }, 0.5f));
    l.add (fl (id::revDamp, "Reverb Damping", { 0.0f, 1.0f }, 0.5f));
    l.add (fl (id::revMix, "Reverb Mix", { 0.0f, 1.0f }, 0.0f));

    l.add (std::make_unique<AudioParameterBool> (pid (id::mpeOn), "MPE", true));
    l.add (std::make_unique<AudioParameterInt> (pid (id::mpeBend), "MPE Bend Range", 1, 96, 48));
    l.add (fl (id::mpePress, "Pressure > FM", { 0.0f, 1.0f }, 0.5f));
    l.add (fl (id::mpeTimbre, "Timbre > FM", { 0.0f, 1.0f }, 0.5f));

    l.add (fl (id::satDrive, "Saturation Drive", { 0.0f, 24.0f, 0.1f }, 6.0f, "dB"));
    l.add (fl (id::satMix, "Saturation Mix", { 0.0f, 1.0f }, 0.0f));

    l.add (fl (id::chRate, "Chorus Rate", skewed (0.05f, 5.0f, 0.8f), 0.6f, "Hz"));
    l.add (fl (id::chDepth, "Chorus Depth", { 0.0f, 1.0f }, 0.4f));
    l.add (fl (id::chMix, "Chorus Mix", { 0.0f, 1.0f }, 0.0f));

    l.add (fl (id::gain, "Output Gain", { -36.0f, 12.0f, 0.1f }, -6.0f, "dB"));
    l.add (fl (id::ceiling, "Limiter Ceiling", { -12.0f, 0.0f, 0.1f }, -0.3f, "dB"));
    l.add (fl (id::width, "Stereo Width", { 0.0f, 2.0f }, 1.0f));
    l.add (std::make_unique<AudioParameterBool> (pid (id::autoLevel), "Auto Level", false));
    return l;
}
} // namespace ez
