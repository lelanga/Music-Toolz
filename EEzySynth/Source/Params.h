// EEzy Synth parameters + factory presets (original designs).
#pragma once
#include "Engine.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace sy
{
enum Kind { kFloat, kInt, kChoice, kBool };
struct PD { const char* id; const char* name; float lo, hi, def; Kind kind; float centre; const char* unit; };

inline const char* const kQuality[3] = { "Eco", "Normal", "HQ" };
inline const char* const kSrcKind[2] = { "Table", "Sample" };

inline juce::StringArray wtChoices()
{
    juce::StringArray a;
    for (int i = 0; i < es::kBuiltinCount; ++i) a.add (es::kBuiltinNames[i]);
    a.add ("User");
    return a;
}

inline const std::vector<PD>& defs()
{
    static std::vector<PD> d;
    if (! d.empty()) return d;
    const auto F = [&] (const char* id, const char* n, float lo, float hi, float df, const char* u = "", float c = 0) { d.push_back ({ id, n, lo, hi, df, kFloat, c, u }); };
    const auto I = [&] (const char* id, const char* n, int lo, int hi, int df, const char* u = "") { d.push_back ({ id, n, (float) lo, (float) hi, (float) df, kInt, 0, u }); };
    const auto C = [&] (const char* id, const char* n, int cnt, int df) { d.push_back ({ id, n, 0, (float) cnt - 1, (float) df, kChoice, 0, "" }); };
    const auto B = [&] (const char* id, const char* n, bool df) { d.push_back ({ id, n, 0, 1, df ? 1.0f : 0.0f, kBool, 0, "" }); };
    C ("aWt", "A Wavetable", es::kBuiltinCount + 1, 0); C ("aSrc", "A Source", 2, 0);
    F ("aPos", "A Position", 0, 1, 0, "%"); F ("aLvl", "A Level", 0, 1, 0.8f, "%"); I ("aTune", "A Tune", -24, 24, 0, " st"); F ("aFine", "A Fine", -100, 100, 0, " ct");
    B ("bOn", "B On", false); C ("bWt", "B Wavetable", es::kBuiltinCount + 1, 1);
    F ("bPos", "B Position", 0, 1, 0, "%"); F ("bLvl", "B Level", 0, 1, 0.6f, "%"); I ("bTune", "B Tune", -24, 24, 0, " st"); F ("bFine", "B Fine", -100, 100, 0, " ct");
    I ("uni", "Unison Voices", 1, 7, 1); F ("uniDet", "Unison Detune", 0, 100, 18, " ct"); F ("uniSpr", "Unison Spread", 0, 1, 0.6f, "%");
    F ("sub", "Sub", 0, 1, 0, "%"); C ("subWave", "Sub Wave", 4, 0); C ("subOct", "Sub Octave", 2, 0); F ("noise", "Noise", 0, 1, 0, "%");
    C ("fType", "Filter Type", 6, 1); F ("cutoff", "Cutoff", 20, 20000, 9000, "Hz", 1000); F ("res", "Resonance", 0, 1, 0.15f, "%");
    F ("fDrive", "Filter Drive", 0, 1, 0, "%"); F ("fEnv", "Filter Env Amount", -1, 1, 0, "%"); F ("keytrk", "Key Track", 0, 1, 0, "%");
    F ("aA", "Amp Attack", 0.001f, 10, 0.004f, "s", 0.25f); F ("aD", "Amp Decay", 0.002f, 10, 0.3f, "s", 0.4f); F ("aS", "Amp Sustain", 0, 1, 0.8f, "%"); F ("aR", "Amp Release", 0.002f, 12, 0.25f, "s", 0.4f);
    F ("eA", "Env2 Attack", 0.001f, 10, 0.01f, "s", 0.25f); F ("eD", "Env2 Decay", 0.002f, 10, 0.4f, "s", 0.4f); F ("eS", "Env2 Sustain", 0, 1, 0, "%"); F ("eR", "Env2 Release", 0.002f, 12, 0.3f, "s", 0.4f);
    F ("l1Rate", "LFO 1 Rate", 0.02f, 30, 2, "Hz", 2); C ("l1Shape", "LFO 1 Shape", 5, 0); C ("l1Sync", "LFO 1 Sync", es::kNumSync, 0);
    F ("l2Rate", "LFO 2 Rate", 0.02f, 30, 0.5f, "Hz", 2); C ("l2Shape", "LFO 2 Shape", 5, 1); C ("l2Sync", "LFO 2 Sync", es::kNumSync, 0);
    for (int s = 1; s <= es::kSlots; ++s)
    {
        static std::vector<std::string> keep; keep.reserve (64);
        keep.push_back ("m" + std::to_string (s) + "Src"); keep.push_back ("Mod " + std::to_string (s) + " Source");
        keep.push_back ("m" + std::to_string (s) + "Dst"); keep.push_back ("Mod " + std::to_string (s) + " Target");
        keep.push_back ("m" + std::to_string (s) + "Amt"); keep.push_back ("Mod " + std::to_string (s) + " Amount");
        const size_t b = keep.size() - 6;
        C (keep[b].c_str(), keep[b + 1].c_str(), es::kNumSrc, 0); C (keep[b + 2].c_str(), keep[b + 3].c_str(), es::kNumDst, 0); F (keep[b + 4].c_str(), keep[b + 5].c_str(), -1, 1, 0, "%");
    }
    F ("mac1", "Macro 1", 0, 1, 0, "%"); F ("mac2", "Macro 2", 0, 1, 0, "%"); F ("mac3", "Macro 3", 0, 1, 0, "%"); F ("mac4", "Macro 4", 0, 1, 0, "%");
    I ("poly", "Polyphony", 1, 16, 8); B ("mono", "Mono / Legato", false); F ("glide", "Glide", 0, 2000, 0, "ms", 200); C ("glideMode", "Glide Mode", 2, 0); I ("bend", "Bend Range", 0, 24, 2, " st");
    F ("pEnv", "Pitch Env Amount", -24, 24, 0, " st"); F ("pEnvT", "Pitch Env Time", 0.005f, 2, 0.15f, "s", 0.2f);
    F ("vibD", "Vibrato Depth", 0, 200, 0, " ct"); F ("vibR", "Vibrato Rate", 0.1f, 12, 5, "Hz", 4); F ("vibF", "Vibrato Fade-in", 0, 3, 0.3f, "s", 0.5f);
    B ("mpe", "MPE", false); I ("mpeBend", "MPE Bend Range", 1, 96, 48, " st"); F ("mpeP", "MPE Pressure", -1, 1, 0.4f, "%"); F ("mpeS", "MPE Slide", -1, 1, 0.5f, "%");
    F ("mDrive", "Drive", 0, 1, 0, "%"); F ("chorus", "Chorus", 0, 1, 0, "%"); F ("dly", "Delay Mix", 0, 1, 0, "%"); F ("dlyT", "Delay Time", 20, 1200, 320, "ms", 300); C ("dlySync", "Delay Sync", es::kNumSync, 0);
    F ("dlyFb", "Delay Feedback", 0, 0.9f, 0.35f, "%"); F ("rev", "Reverb Mix", 0, 1, 0, "%"); F ("revSz", "Reverb Size", 0, 1, 0.5f, "%");
    F ("width", "Width", 0, 200, 100, "%"); F ("bassMono", "Bass Mono", 0, 300, 0, "Hz"); F ("vol", "Volume", -36, 6, -6, "dB");
    B ("autoLvl", "Auto Level", true); C ("quality", "Quality", 3, 1);
    return d;
}

inline juce::StringArray choicesFor (const juce::String& id)
{
    juce::StringArray a;
    if (id == "aWt" || id == "bWt") return wtChoices();
    if (id == "aSrc") { for (auto* s : kSrcKind) a.add (s); return a; }
    if (id == "fType") { for (auto* s : es::kFilterNames) a.add (s); return a; }
    if (id == "l1Shape" || id == "l2Shape") { for (auto* s : es::kLfoShapes) a.add (s); return a; }
    if (id == "subWave") { for (auto* s : es::kSubWaves) a.add (s); return a; }
    if (id == "subOct") { for (auto* s : es::kSubOcts) a.add (s); return a; }
    if (id == "glideMode") { for (auto* s : es::kGlideModes) a.add (s); return a; }
    if (id.endsWith ("Sync")) { for (auto* s : es::kSyncNames) a.add (s); return a; }
    if (id == "quality") { for (auto* s : kQuality) a.add (s); return a; }
    if (id.endsWith ("Src") && id.startsWithChar ('m')) { for (auto* s : es::kSrcNames) a.add (s); return a; }
    if (id.endsWith ("Dst") && id.startsWithChar ('m')) { for (auto* s : es::kDstNames) a.add (s); return a; }
    return a;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    for (auto& d : defs())
    {
        const ParameterID pid { d.id, 1 };
        const juce::String unit (d.unit);
        switch (d.kind)
        {
            case kFloat:
            {
                NormalisableRange<float> r (d.lo, d.hi, 0.0f);
                if (d.centre > 0.0f) r.setSkewForCentre (d.centre);
                const bool pct = unit == "%";
                l.add (std::make_unique<AudioParameterFloat> (pid, d.name, r, d.def, AudioParameterFloatAttributes().withStringFromValueFunction (
                    [unit, pct, lo = d.lo, hi = d.hi] (float v, int)
                    {
                        if (pct) return String (roundToInt (lo < 0.0f ? v * 100.0f : (v - lo) / (hi - lo) * 100.0f)) + " %";
                        if (unit == "Hz") return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (v, v < 10 ? 2 : 0) + " Hz";
                        if (unit == "s") return v < 1.0f ? String (roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s";
                        return String (v, unit == "dB" ? 1 : 0) + " " + unit.trim();
                    })));
                break;
            }
            case kInt: l.add (std::make_unique<AudioParameterInt> (pid, d.name, (int) d.lo, (int) d.hi, (int) d.def, AudioParameterIntAttributes().withStringFromValueFunction ([unit] (int v, int) { return String (v) + unit; }))); break;
            case kChoice: l.add (std::make_unique<AudioParameterChoice> (pid, d.name, choicesFor (d.id), (int) d.def)); break;
            case kBool: l.add (std::make_unique<AudioParameterBool> (pid, d.name, d.def > 0.5f)); break;
        }
    }
    return l;
}

// ---- Factory presets: "id=value" lists applied over the defaults. Choice values are indices. ----------------
struct Preset { const char* category; const char* name; const char* values; };
// aWt: 0 Basic 1 SawStack 2 PWM 3 Organ 4 Vowels 5 Glass 6 Digital 7 Strings 8 Growl 9 NoisePad 10 Pluck 11 Reed
// fType: 0 LP12 1 LP24 2 HP12 3 Band 4 Notch 5 Ladder
// srcs: 1 LFO1 2 LFO2 3 EnvF 4 EnvA 5 Vel 6 Wheel 7 Key 8 Rand 9-12 Macros; dsts: 1 Cutoff 2 Res 3 PosA 4 PosB 5 Pitch 6 Level 7 Pan 8 Detune 9 Drive 10 Chorus 11 Delay 12 Reverb
inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p = {
        { "Init", "Init Saw", "aWt=1 aPos=1 cutoff=12000 res=0.1" },
        { "Init", "Init Sine", "aWt=0 aPos=0 cutoff=20000 res=0 fType=0" },
        { "Bass", "Sub Bass", "aWt=0 aPos=0.05 sub=0.7 fType=1 cutoff=400 res=0.2 fEnv=0.3 eD=0.25 eS=0.1 aA=0.003 aD=0.2 aS=0.9 aR=0.12 mono=1 poly=1 glide=40 bassMono=120" },
        { "Bass", "Rubber Bass", "aWt=1 aPos=0.4 bOn=1 bWt=2 bPos=0.2 bLvl=0.5 bTune=-12 fType=5 cutoff=260 res=0.5 fEnv=0.6 eD=0.18 eS=0 aS=0.7 aR=0.1 mono=1 poly=1 glide=60 fDrive=0.3 bassMono=140" },
        { "Bass", "Growl Reese", "aWt=8 aPos=0.5 uni=5 uniDet=26 bOn=1 bWt=1 bPos=1 bLvl=0.5 bTune=-12 cutoff=700 res=0.35 fEnv=0.2 s1Src=1 s1Dst=1 s1Amt=0.35 l1Rate=0.4 mDrive=0.3 bassMono=150 aR=0.2" },
        { "Bass", "Digital Wobble", "aWt=6 aPos=0.2 sub=0.4 cutoff=500 res=0.45 s1Src=1 s1Dst=3 s1Amt=0.5 s2Src=1 s2Dst=1 s2Amt=0.3 l1Rate=2.5 aS=0.9 bassMono=130" },
        { "Lead", "Glass Lead", "aWt=5 aPos=0.3 uni=3 uniDet=10 cutoff=11000 res=0.2 fEnv=0.1 aA=0.006 aS=0.85 aR=0.3 mono=1 poly=1 glide=70 s1Src=6 s1Dst=3 s1Amt=0.5 dly=0.25 dlyFb=0.4 rev=0.2" },
        { "Lead", "Saw Stack Lead", "aWt=1 aPos=0.6 uni=7 uniDet=30 cutoff=7000 res=0.25 fEnv=0.3 eD=0.5 eS=0.3 aR=0.35 chorus=0.2 dly=0.2 rev=0.2" },
        { "Lead", "Vowel Lead", "aWt=4 aPos=0.1 uni=2 uniDet=8 cutoff=14000 s1Src=1 s1Dst=3 s1Amt=0.6 l1Rate=0.6 l1Shape=1 mono=1 poly=1 glide=50 rev=0.25" },
        { "Lead", "Edge Lead", "aWt=6 aPos=0.5 uni=3 uniDet=14 fType=5 cutoff=5000 res=0.35 fDrive=0.4 mDrive=0.3 dly=0.2" },
        { "Pad", "Warm Pad", "aWt=7 aPos=0.4 uni=5 uniDet=24 bOn=1 bWt=0 bPos=0.3 bLvl=0.4 cutoff=3200 res=0.12 fEnv=0.2 eA=1.2 eD=2 eS=0.5 aA=0.9 aD=1 aS=0.85 aR=1.6 chorus=0.35 rev=0.4 width=140" },
        { "Pad", "Aurora Wash", "aWt=9 aPos=0.3 uni=6 uniDet=35 cutoff=5200 s1Src=2 s1Dst=3 s1Amt=0.5 l2Rate=0.12 aA=1.4 aR=2.4 chorus=0.5 rev=0.6 dly=0.25 width=170" },
        { "Pad", "Choir Pad", "aWt=4 aPos=0.5 uni=4 uniDet=14 cutoff=6000 s1Src=1 s1Dst=3 s1Amt=0.4 l1Rate=0.15 aA=0.7 aS=0.9 aR=1.4 rev=0.5 width=130" },
        { "Pad", "Organ Pad", "aWt=3 aPos=0.2 uni=3 uniDet=8 cutoff=4000 aA=0.25 aR=0.7 chorus=0.5 rev=0.3" },
        { "Pad", "Orbital Strings", "aWt=7 aPos=0.1 uni=7 uniDet=28 cutoff=4800 res=0.1 s1Src=1 s1Dst=3 s1Amt=0.7 l1Rate=0.08 aA=0.6 aR=1.2 chorus=0.4 rev=0.4 width=160" },
        { "Keys", "Tine Keys", "aWt=0 aPos=0.2 bOn=1 bWt=5 bPos=0 bLvl=0.35 bTune=12 cutoff=6500 fEnv=0.4 eD=0.4 eS=0 aA=0.002 aD=1.4 aS=0 aR=0.4 s1Src=5 s1Dst=1 s1Amt=0.4 chorus=0.25 rev=0.25" },
        { "Keys", "Organ Keys", "aWt=3 aPos=0 cutoff=9000 fType=0 aA=0.004 aS=1 aR=0.09 chorus=0.4 rev=0.15" },
        { "Keys", "Soft Electric", "aWt=10 aPos=0 bOn=1 bWt=0 bPos=0 bLvl=0.3 cutoff=5200 fEnv=0.5 eD=0.35 eS=0 aD=1.0 aS=0.1 aR=0.3 s1Src=5 s1Dst=1 s1Amt=0.5 chorus=0.35 rev=0.2" },
        { "Pluck", "Soft Pluck", "aWt=10 aPos=0.1 uni=2 uniDet=8 cutoff=3000 fEnv=0.6 eD=0.3 eS=0 aD=0.45 aS=0 aR=0.3 dly=0.2 rev=0.25" },
        { "Pluck", "Glass Pluck", "aWt=5 aPos=0.5 cutoff=9000 s1Src=3 s1Dst=3 s1Amt=-0.6 eD=0.25 eS=0 aD=0.5 aS=0 aR=0.5 dly=0.3 rev=0.35" },
        { "Pluck", "Log Drum", "aWt=0 aPos=0 sub=0.3 cutoff=1800 res=0.3 fEnv=0.6 eD=0.12 eS=0 aA=0.001 aD=0.35 aS=0 aR=0.2 rev=0.15" },
        { "Pluck", "Marimba Hit", "aWt=5 aPos=0.1 bOn=1 bWt=0 bLvl=0.4 bTune=12 cutoff=7000 aA=0.001 aD=0.5 aS=0 aR=0.4 rev=0.25" },
        { "Arp", "Digital Arp", "aWt=6 aPos=0.4 cutoff=4200 res=0.3 fEnv=0.5 eD=0.14 eS=0 aD=0.22 aS=0 aR=0.12 dly=0.35 dlyFb=0.45 rev=0.2" },
        { "Arp", "Reed Arp", "aWt=11 aPos=0.7 uni=2 uniDet=10 cutoff=3600 fEnv=0.4 eD=0.2 eS=0 aD=0.28 aS=0 aR=0.15 dly=0.3 rev=0.2" },
        { "FX", "Noise Rise", "aWt=9 aPos=0.1 noise=0.5 fType=3 cutoff=700 res=0.5 fEnv=0.9 eA=6 eD=1 eS=1 aA=3.5 aS=1 aR=1.5 rev=0.5" },
        { "FX", "Alien Morph", "aWt=6 aPos=0 uni=3 uniDet=40 s1Src=1 s1Dst=3 s1Amt=1 l1Rate=0.7 s2Src=2 s2Dst=1 s2Amt=0.5 l2Rate=0.31 aA=0.4 aR=1.2 rev=0.5 dly=0.3 mDrive=0.2 width=180" },
        { "FX", "Cinematic Hit", "aWt=8 aPos=0.5 sub=0.6 uni=5 uniDet=40 cutoff=2000 fEnv=0.8 eD=1.4 eS=0 aA=0.003 aD=2.5 aS=0 aR=2.5 rev=0.6 mDrive=0.4" },
    };
    return p;
}
} // namespace sy
