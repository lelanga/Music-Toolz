#pragma once
#include "KickCore.h"
#include "KickBank.h"
#include "KickPresets.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace kp
{
enum Kind { lin, logr, pct, flag, choice };
struct Def { const char* id; const char* name; float lo, hi, def; Kind kind; const char* unit; };

// One table drives the parameter layout, the presets and the editor labels.
inline const std::vector<Def>& defs()
{
    static const std::vector<Def> d = {
        { "subLvl", "Sub", 0, 1, 0.8f, pct, "" },           { "subHarm", "Warmth", 0, 1, 0.15f, pct, "" },
        { "sEnd", "Sub Pitch", 25, 120, 50, logr, " Hz" },  { "sStart", "Punch Pitch", 40, 1200, 160, logr, " Hz" },
        { "drop", "Drop", 4, 400, 45, logr, " ms" },        { "decay", "Decay", 30, 2000, 350, logr, " ms" },
        { "curve", "Curve", 0, 1, 0.5f, pct, "" },
        { "clickLvl", "Click", 0, 1, 0.35f, pct, "" },      { "clickHz", "Click Tone", 800, 12000, 3500, logr, " Hz" },
        { "clickDec", "Click Decay", 0.5f, 30, 5, logr, " ms" },
        { "bodyLvl", "Body", 0, 1, 0.2f, pct, "" },         { "bodyNoise", "Noise", 0, 1, 0.3f, pct, "" },
        { "smpSel", "Sample", 0, 0, 0, choice, "" },
        { "smpLvl", "Sample Level", 0, 1, 0.6f, pct, "" },  { "smpTune", "Sample Tune", -12, 12, 0, lin, " st" },
        { "smpStart", "Sample Start", 0, 40, 0, lin, " ms" }, { "smpSplit", "Sub Swap", 0, 250, 0, lin, " Hz" },
        { "smpFollow", "Auto-Tune Sample", 0, 1, 1, flag, "" }, { "align", "Phase Align", 0, 1, 1, flag, "" },
        { "drive", "Drive", 0, 1, 0.3f, pct, "" },          { "satType", "Saturation", 0, 0, 0, choice, "Warm|Tube|Tape" },
        { "clip", "Clip", 0, 1, 0, pct, "" },               { "tAtk", "Attack", -1, 1, 0, pct, "" },
        { "tSus", "Sustain", -1, 1, 0, pct, "" },
        { "hpf", "Low Cut", 20, 150, 20, logr, " Hz" },     { "subDb", "Sub EQ", -12, 12, 0, lin, " dB" },
        { "mudHz", "Mud Freq", 120, 800, 300, logr, " Hz" }, { "mudDb", "Mud", -12, 3, 0, lin, " dB" },
        { "airDb", "Air", -12, 12, 0, lin, " dB" },
        { "width", "Width", 0, 2, 1, pct, "" },             { "monoBass", "Mono Bass", 0, 1, 1, flag, "" },
        { "outDb", "Output", -24, 12, 0, lin, " dB" },      { "autoGain", "Auto Gain", 0, 1, 0, flag, "" },
        { "velSens", "Velocity", 0, 1, 0.5f, pct, "" },     { "human", "Humanize", 0, 1, 0.1f, pct, "" },
        { "fit", "Tempo Fit", 0, 0, 0, choice, "Off|1 beat|1/2 beat|1/4 beat|1/8 beat" },
        { "keyMode", "Key Mode", 0, 0, 0, choice, "Free|Follow MIDI|Snap to Key" },
        { "keyRoot", "Root", 0, 0, 0, choice, "C|C#|D|D#|E|F|F#|G|G#|A|A#|B" },
        { "keyScale", "Scale", 0, 0, 0, choice, "Chromatic|Major|Minor|Pentatonic" },
        { "trig", "Trigger", 0, 0, 0, choice, "MIDI|Audio|MIDI + Audio" },
        { "audThr", "Threshold", -50, 0, -24, lin, " dB" }, { "audIn", "Input", -60, 6, 0, lin, " dB" },
    };
    return d;
}

inline juce::StringArray sampleChoices()
{
    juce::StringArray s { "None", "User Sample" };
    for (int i = 0; i < kickbank::kCount; ++i) s.add (kickbank::kNames[i]);
    return s;
}

inline juce::String noteName (float hz)
{
    static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int m = (int) std::lround (69.0 + 12.0 * std::log2 (hz / 440.0));
    return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
}

inline juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& d : defs())
    {
        const ParameterID pid { d.id, 1 };
        const String unit = d.unit;
        const String id = d.id;
        if (d.kind == flag) { l.add (std::make_unique<AudioParameterBool> (pid, d.name, d.def > 0.5f)); continue; }
        if (d.kind == choice)
        {
            const StringArray items = id == "smpSel" ? sampleChoices() : StringArray::fromTokens (unit, "|", "");
            l.add (std::make_unique<AudioParameterChoice> (pid, d.name, items, (int) d.def));
            continue;
        }
        NormalisableRange<float> r (d.lo, d.hi);
        if (d.kind == logr) r.setSkewForCentre (std::sqrt (d.lo * d.hi));
        auto attr = AudioParameterFloatAttributes().withStringFromValueFunction ([d, unit, id] (float v, int)
        {
            if (d.kind == pct) return String (juce::roundToInt (v * 100.0f)) + " %";
            String s = (v >= 100.0f ? String (juce::roundToInt (v)) : String (v, 1)) + unit;
            return id == "sEnd" ? s + " " + noteName (v) : s;
        });
        l.add (std::make_unique<AudioParameterFloat> (pid, d.name, r, d.def, attr));
    }
    return l;
}

// Preset "id=value;..." strings: choices/flags use the index / 0|1.
inline void applyPreset (juce::AudioProcessorValueTreeState& s, const char* values)
{
    for (const auto& d : defs())
        if (auto* p = s.getParameter (d.id))
            p->setValueNotifyingHost (p->getDefaultValue());
    for (const auto& tok : juce::StringArray::fromTokens (values, ";", ""))
    {
        const auto id = tok.upToFirstOccurrenceOf ("=", false, false);
        const float v = tok.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
        if (auto* p = s.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
}

struct Ptrs
{
    explicit Ptrs (juce::AudioProcessorValueTreeState& s) : st (s) {}
    float get (const char* id) const { return st.getRawParameterValue (id)->load(); }
    juce::AudioProcessorValueTreeState& st;
};

inline kick::Params read (juce::AudioProcessorValueTreeState& s)
{
    const Ptrs g (s);
    kick::Params p;
    p.subLvl = g.get ("subLvl"); p.subHarm = g.get ("subHarm"); p.sEnd = g.get ("sEnd"); p.sStart = g.get ("sStart");
    p.drop = g.get ("drop"); p.decay = g.get ("decay"); p.curve = g.get ("curve");
    p.clickLvl = g.get ("clickLvl"); p.clickHz = g.get ("clickHz"); p.clickDec = g.get ("clickDec");
    p.bodyLvl = g.get ("bodyLvl"); p.bodyNoise = g.get ("bodyNoise");
    p.smpLvl = g.get ("smpLvl"); p.smpTune = g.get ("smpTune"); p.smpStart = g.get ("smpStart"); p.smpSplit = g.get ("smpSplit");
    p.smpFollow = g.get ("smpFollow") > 0.5f;
    p.drive = g.get ("drive"); p.satType = (int) g.get ("satType"); p.clip = g.get ("clip"); p.tAtk = g.get ("tAtk"); p.tSus = g.get ("tSus");
    p.hpf = g.get ("hpf"); p.mudDb = g.get ("mudDb"); p.mudHz = g.get ("mudHz"); p.subDb = g.get ("subDb"); p.airDb = g.get ("airDb");
    p.width = g.get ("width"); p.monoBass = g.get ("monoBass") > 0.5f; p.outDb = g.get ("outDb"); p.autoGain = g.get ("autoGain") > 0.5f;
    p.velSens = g.get ("velSens"); p.human = g.get ("human"); p.fit = (int) g.get ("fit");
    p.keyMode = (int) g.get ("keyMode"); p.keyRoot = (int) g.get ("keyRoot"); p.keyScale = (int) g.get ("keyScale");
    p.trig = (int) g.get ("trig"); p.audThr = g.get ("audThr"); p.audIn = g.get ("audIn");
    return p;
}
} // namespace kp
