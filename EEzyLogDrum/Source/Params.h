#pragma once
#include "LogCore.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace lp
{
enum Kind { lin, logr, pct, flag, choice };
struct Def { const char* id; const char* name; float lo, hi, def; Kind kind; const char* unit; };

// One table drives the parameter layout, presets, importers, randomizer and editor labels.
inline const std::vector<Def>& defs()
{
    static const std::vector<Def> d = {
        { "shape", "Shape", 0, 1, 0.15f, pct, "" },            { "sub", "Sub", 0, 1, 0.45f, pct, "" },
        { "fmAmt", "Body FM", 0, 1, 0.35f, pct, "" },          { "fmRatio", "FM Ratio", 0.5f, 8, 2, lin, " x" },
        { "fmDec", "FM Decay", 5, 800, 90, logr, " ms" },      { "wood", "Wood", 0, 1, 0.2f, pct, "" },
        { "woodDec", "Wood Decay", 5, 300, 40, logr, " ms" },
        { "pDrop", "Pitch Drop", 0, 36, 10, lin, " st" },      { "pTime", "Drop Time", 2, 300, 30, logr, " ms" },
        { "bend", "Tail Bend", -12, 12, 0, lin, " st" },       { "bendTime", "Bend Time", 20, 2000, 400, logr, " ms" },
        { "glideMode", "Glide Mode", 0, 0, 1, choice, "Off|Overlap|Always" },
        { "glide", "Glide", 1, 800, 80, logr, " ms" },         { "smartGlide", "Smart Glide", 0, 1, 1, flag, "" },
        { "voiceMode", "Voice", 0, 0, 0, choice, "Mono|Legato|Poly" },
        { "bendRange", "Bend Range", 1, 24, 2, lin, " st" },
        { "aA", "Attack", 0.1f, 50, 0.5f, logr, " ms" },       { "aD", "Decay", 20, 3000, 380, logr, " ms" },
        { "aS", "Sustain", 0, 1, 0, pct, "" },                 { "aR", "Release", 5, 3000, 120, logr, " ms" },
        { "velSens", "Velocity", 0, 1, 0.6f, pct, "" },
        { "knock", "Knock", 0, 1, 0.3f, pct, "" },             { "knockHz", "Knock Tone", 300, 8000, 1800, logr, " Hz" },
        { "knockDec", "Knock Decay", 1, 60, 8, logr, " ms" },
        { "smpLvl", "Sample", 0, 1, 0, pct, "" },              { "smpTune", "Sample Tune", -24, 24, 0, lin, " st" },
        { "cutoff", "Tone", 80, 20000, 9000, logr, " Hz" },    { "res", "Resonance", 0, 1, 0.15f, pct, "" },
        { "fEnv", "Filter Env", 0, 1, 0.2f, pct, "" },         { "fDec", "Filter Decay", 5, 1500, 120, logr, " ms" },
        { "talk", "Talk", 0, 1, 0, pct, "" },                  { "talkTime", "Talk Speed", 20, 1500, 180, logr, " ms" },
        { "drvType", "Drive Type", 0, 0, 0, choice, "Warm|Hard|Fold" },
        { "drive", "Drive", 0, 1, 0.25f, pct, "" },            { "hpf", "Low Cut", 20, 200, 25, logr, " Hz" },
        { "subDb", "Sub EQ", -12, 12, 0, lin, " dB" },         { "airDb", "Air", -12, 12, 0, lin, " dB" },
        { "pattern", "Pattern", 0, 0, 0, choice, "Off|Walk|Bounce|Gwara Roll|Deep Glide|Talker|Sparse|School Run|Octave Jump" },
        { "patRate", "Rate", 0, 0, 0, choice, "1/16|1/8|1/16T" },
        { "swing", "Swing", 0, 1, 0.2f, pct, "" },
        { "keyMode", "Key Lock", 0, 0, 0, choice, "Off|Snap to Key" },
        { "keyRoot", "Root", 0, 0, 5, choice, "C|C#|D|D#|E|F|F#|G|G#|A|A#|B" },
        { "keyScale", "Scale", 0, 0, 2, choice, "Chromatic|Major|Minor|Pentatonic" },
        { "range", "Bass Range", 0, 0, 0, choice, "Off|Deep|Classic|High" },
        { "human", "Humanize", 0, 1, 0.1f, pct, "" },
        { "dlyMix", "Echo", 0, 1, 0, pct, "" },                { "dlyTime", "Echo Time", 0, 0, 2, choice, "1/16|1/8|1/8 Dotted|1/4" },
        { "dlyFb", "Feedback", 0, 0.9f, 0.35f, pct, "" },     { "spread", "Spread", 0, 1, 0.2f, pct, "" },
        { "width", "Width", 0, 2, 1, pct, "" },                { "monoBass", "Mono Bass", 0, 1, 1, flag, "" },
        { "autoGain", "Auto Gain", 0, 1, 0, flag, "" },        { "outDb", "Output", -24, 12, 0, lin, " dB" },
    };
    return d;
}
inline const Def* find (const juce::String& id) { for (auto& d : defs()) if (id == d.id) return &d; return nullptr; }

// Sound-design parameters the randomizer and the importers may touch (not output/groove/key settings).
inline bool isSoundParam (const juce::String& id)
{
    static const juce::StringArray s { "shape", "sub", "fmAmt", "fmRatio", "fmDec", "wood", "woodDec", "pDrop", "pTime", "bend", "bendTime", "glide", "aA", "aD",
                                       "knock", "knockHz", "knockDec", "cutoff", "res", "fEnv", "fDec", "talk", "talkTime", "drvType", "drive" };
    return s.contains (id);
}

struct Preset { const char* cat; const char* name; const char* values; };
// Original factory sounds (id=value; choices use the index).
inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> v = {
        { "Classic", "Log Classic", "" },
        { "Classic", "Woody Knock", "wood=0.5;woodDec=60;knock=0.45;knockHz=2200;fmAmt=0.3;aD=300" },
        { "Classic", "Rubber Walk", "shape=0.3;pDrop=7;pTime=45;glide=140;aD=520;fmAmt=0.25;sub=0.6" },
        { "Classic", "Sunday Log", "fmAmt=0.45;fmRatio=3;fmDec=60;pDrop=12;aD=350;dlyMix=0.12" },
        { "Classic", "Piano Bounce", "fmRatio=4;fmAmt=0.3;fmDec=40;wood=0.3;aD=260;pDrop=8" },
        { "Classic", "Midnight Thump", "sub=0.7;fmAmt=0.2;aD=600;pDrop=9;cutoff=4000;drive=0.15" },
        { "Classic", "Kasi Classic", "fmAmt=0.4;shape=0.25;drive=0.35;knock=0.35;aD=420" },
        { "Classic", "Long Walk", "aD=900;aS=0.15;aR=250;glide=160;voiceMode=1;glideMode=1" },
        { "Deep", "Deep Sub Log", "sub=0.85;fmAmt=0.15;shape=0;cutoff=2500;aD=700;pDrop=6;knock=0.15;range=1" },
        { "Deep", "Basement Boom", "sub=0.75;drive=0.4;aD=800;pDrop=14;pTime=50;subDb=3" },
        { "Deep", "Velvet Low", "sub=0.6;shape=0.1;fmAmt=0.12;cutoff=1800;res=0.1;aD=650;glide=200" },
        { "Deep", "Dark Matter", "sub=0.7;fmAmt=0.25;fmRatio=1;cutoff=1200;fEnv=0.4;fDec=80;aD=700" },
        { "Deep", "Thick Floor", "sub=0.65;drive=0.5;drvType=1;aD=500;hpf=30" },
        { "Talking", "Talk To Me", "talk=0.6;talkTime=220;fmAmt=0.3;aD=450;glide=100" },
        { "Talking", "Mouth Harp Log", "talk=0.8;talkTime=120;shape=0.5;fmAmt=0.2;res=0.3;cutoff=3000;fEnv=0.3" },
        { "Talking", "Gossip", "talk=0.5;talkTime=300;bend=-2;bendTime=300;pattern=5" },
        { "Talking", "Wah Walk", "talk=0.4;cutoff=1500;res=0.55;fEnv=0.6;fDec=200;glide=120" },
        { "Talking", "Preacher", "talk=0.7;bend=-3;bendTime=500;aD=700;drive=0.3" },
        { "Bright & Pluck", "Marimba Log", "wood=0.7;woodDec=90;fmAmt=0.2;fmRatio=4;aD=250;pDrop=4;sub=0.3" },
        { "Bright & Pluck", "Glass Tine", "fmRatio=7;fmAmt=0.35;fmDec=30;wood=0.3;aD=220;sub=0.3;airDb=3" },
        { "Bright & Pluck", "Short Pluck", "aD=140;pDrop=12;pTime=15;knock=0.5;fmAmt=0.4" },
        { "Bright & Pluck", "Kalimba Drop", "wood=0.55;fmRatio=5;fmAmt=0.25;aD=300;dlyMix=0.18;dlyTime=1" },
        { "Bright & Pluck", "Shiny Bounce", "shape=0.35;fmAmt=0.5;fmRatio=3;cutoff=12000;airDb=2;spread=0.4" },
        { "Hard", "Gqom Grit", "drive=0.65;drvType=1;fmAmt=0.5;knock=0.4;aD=420;pDrop=16" },
        { "Hard", "Fold Monster", "drive=0.55;drvType=2;fmAmt=0.3;aD=500" },
        { "Hard", "Square Thump", "shape=0.9;drive=0.4;cutoff=3500;fEnv=0.4;aD=380" },
        { "Hard", "Distorted Walk", "drive=0.75;glide=120;aD=450;subDb=-2;hpf=35" },
        { "Patterns", "Walk Pattern", "pattern=1" },
        { "Patterns", "Bounce Pattern", "pattern=2;swing=0.25" },
        { "Patterns", "Gwara Roll", "pattern=3;aD=300" },
        { "Patterns", "Deep Glide Groove", "pattern=4;sub=0.7;glide=180" },
        { "Patterns", "School Run", "pattern=7;wood=0.3" },
        { "Patterns", "Octave Jumper", "pattern=8;dlyMix=0.1" },
    };
    return v;
}

inline juce::String noteName (double midi)
{
    static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int m = (int) std::lround (midi);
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
        if (d.kind == flag) { l.add (std::make_unique<AudioParameterBool> (pid, d.name, d.def > 0.5f)); continue; }
        if (d.kind == choice) { l.add (std::make_unique<AudioParameterChoice> (pid, d.name, StringArray::fromTokens (unit, "|", ""), (int) d.def)); continue; }
        NormalisableRange<float> r (d.lo, d.hi);
        if (d.kind == logr) r.setSkewForCentre (std::sqrt (d.lo * d.hi));
        const Kind kind = d.kind;
        auto attr = AudioParameterFloatAttributes().withStringFromValueFunction ([kind, unit] (float v, int)
        {
            if (kind == pct) return String (juce::roundToInt (v * 100.0f)) + " %";
            return (std::abs (v) >= 100.0f ? String (juce::roundToInt (v)) : String (v, 1)) + unit;
        });
        l.add (std::make_unique<AudioParameterFloat> (pid, d.name, r, d.def, attr));
    }
    return l;
}

// Sets every parameter to its default, then applies "id=value;..." (unknown ids are ignored).
inline void applyValues (juce::AudioProcessorValueTreeState& s, const juce::String& values, bool resetFirst = true)
{
    if (resetFirst)
        for (const auto& d : defs())
            if (auto* p = s.getParameter (d.id)) p->setValueNotifyingHost (p->getDefaultValue());
    for (const auto& tok : juce::StringArray::fromTokens (values, ";", ""))
    {
        const auto id = tok.upToFirstOccurrenceOf ("=", false, false).trim();
        const float v = tok.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
        if (auto* p = s.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
}

inline juce::String currentValues (juce::AudioProcessorValueTreeState& s)
{
    juce::StringArray out;
    for (const auto& d : defs()) out.add (juce::String (d.id) + "=" + juce::String (s.getRawParameterValue (d.id)->load(), 4));
    return out.joinIntoString (";");
}

inline ld::Params read (juce::AudioProcessorValueTreeState& s)
{
    const auto g = [&s] (const char* id) { return s.getRawParameterValue (id)->load(); };
    ld::Params p;
    p.shape = g ("shape"); p.sub = g ("sub"); p.fmAmt = g ("fmAmt"); p.fmRatio = g ("fmRatio"); p.fmDec = g ("fmDec"); p.wood = g ("wood"); p.woodDec = g ("woodDec");
    p.pDrop = g ("pDrop"); p.pTime = g ("pTime"); p.bend = g ("bend"); p.bendTime = g ("bendTime");
    p.glideMode = (int) g ("glideMode"); p.glide = g ("glide"); p.smartGlide = g ("smartGlide") > 0.5f; p.voiceMode = (int) g ("voiceMode"); p.bendRange = g ("bendRange");
    p.aA = g ("aA"); p.aD = g ("aD"); p.aS = g ("aS"); p.aR = g ("aR"); p.velSens = g ("velSens");
    p.knock = g ("knock"); p.knockHz = g ("knockHz"); p.knockDec = g ("knockDec"); p.smpLvl = g ("smpLvl"); p.smpTune = g ("smpTune");
    p.cutoff = g ("cutoff"); p.res = g ("res"); p.fEnv = g ("fEnv"); p.fDec = g ("fDec"); p.talk = g ("talk"); p.talkTime = g ("talkTime");
    p.drvType = (int) g ("drvType"); p.drive = g ("drive"); p.hpf = g ("hpf"); p.subDb = g ("subDb"); p.airDb = g ("airDb");
    p.pattern = (int) g ("pattern"); p.patRate = (int) g ("patRate"); p.swing = g ("swing");
    p.keyMode = (int) g ("keyMode"); p.keyRoot = (int) g ("keyRoot"); p.keyScale = (int) g ("keyScale"); p.range = (int) g ("range"); p.human = g ("human");
    p.dlyMix = g ("dlyMix"); p.dlyTime = (int) g ("dlyTime"); p.dlyFb = g ("dlyFb"); p.spread = g ("spread");
    p.width = g ("width"); p.monoBass = g ("monoBass") > 0.5f; p.autoGain = g ("autoGain") > 0.5f; p.outDb = g ("outDb");
    return p;
}
} // namespace lp
