#!/usr/bin/env python3
"""Single source of truth for EEzy FM factory presets.

Generates Source/FactoryPresets.h and PRESETS.md. Edit the table below, then run:
    python3 tools/gen_presets.py
Only parameters that differ from the defaults need to be listed; anything omitted
falls back to the parameter's default value (see Source/Params.h).
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def op(r=1.0, l=0.0, a=0.002, d=0.4, s=0.7, rel=0.3, v=0.5, f=0.0):
    return dict(ratio=r, fine=f, level=l, vel=v, attack=a, decay=d, sustain=s, release=rel)


def P(name, cat, desc, algo, ops, fb=0.0, **g):
    assert len(ops) == 4 and 1 <= algo <= 8
    return dict(name=name, cat=cat, desc=desc, algo=algo, ops=ops, fb=fb, g=g)


MONO, LEGATO = 1, 2
LP, BP, HP = 0, 1, 2

PRESETS = [
    # ---------------- Bass ----------------
    P("Rubber Floor", "Bass", "Round, punchy mono bass; Op2 decay sets the 'bounce'.", 1,
      [op(1, 1, 0.001, 0.6, 0.5, 0.08), op(1, 0.55, 0.001, 0.25, 0.2, 0.08), op(2, 0.3, 0.001, 0.15, 0.0, 0.05), op(1, 0.2, 0.001, 0.1, 0.0, 0.05)],
      fb=0.3, mode=MONO, glide=0.04, cutoff=6000),
    P("Sub Piston", "Bass", "Sub-octave carrier plus a short, bright top pair.", 6,
      [op(0.5, 1, 0.001, 1.0, 0.9, 0.1), op(1, 0.35, 0.001, 0.2, 0.1, 0.1), op(1, 0.6, 0.001, 0.5, 0.4, 0.1), op(3, 0.25, 0.001, 0.08, 0.0, 0.05)],
      mode=LEGATO, glide=0.08, cutoff=5000),
    P("Gravel Pluck", "Bass", "Fast, gritty pluck; high Op2 ratio adds the 'gravel' transient.", 3,
      [op(1, 1, 0.001, 0.35, 0.0, 0.1, 0.7), op(7, 0.2, 0.001, 0.05, 0.0, 0.05), op(1, 0.45, 0.001, 0.2, 0.1, 0.1), op(1, 0.3, 0.001, 0.15, 0.0, 0.1)],
      fb=0.5, mode=MONO, cutoff=8000),
    P("Neon Saw Bass", "Bass", "Op4 at high feedback produces a saw-like wave; filtered with resonance.", 8,
      [op(0.5, 0.6, 0.001, 1.0, 0.8, 0.1), op(1, 0), op(1, 0), op(1, 0.8, 0.001, 1.0, 0.8, 0.1)],
      fb=0.85, mode=MONO, glide=0.05, cutoff=2500, resonance=0.4),
    P("Wooden Thump", "Bass", "Short body-heavy bass; Op3's 3.5 ratio gives a woody knock.", 2,
      [op(1, 1, 0.001, 0.35, 0.0, 0.1), op(0.5, 0.45, 0.001, 0.2, 0.0, 0.1), op(3.5, 0.3, 0.001, 0.03, 0.0, 0.03), op(1, 0.4, 0.001, 0.06, 0.0, 0.05)],
      mode=MONO, cutoff=4000),
    P("Dark Matter", "Bass", "Deep stacked bass, low cutoff, slow-ish modulator decay.", 1,
      [op(1, 1, 0.002, 1.5, 0.8, 0.15), op(1, 0.4, 0.002, 0.8, 0.3, 0.15), op(1, 0.3, 0.002, 0.6, 0.2, 0.15), op(1, 0.2, 0.002, 0.5, 0.1, 0.15)],
      fb=0.2, mode=MONO, cutoff=900, resonance=0.3),
    P("Elastic Reese", "Bass", "Two detuned FM pairs beating against each other.", 6,
      [op(1, 1, 0.005, 2, 0.9, 0.2), op(1, 0.3, 0.005, 2, 0.8, 0.2), op(1, 1, 0.005, 2, 0.9, 0.2, f=12), op(1, 0.3, 0.005, 2, 0.8, 0.2, f=-9)],
      fb=0.25, mode=LEGATO, glide=0.06, cutoff=1800, resonance=0.2),
    P("Glass Sub", "Bass", "Clean sub with faint inharmonic shimmer from the diamond.", 4,
      [op(0.5, 1, 0.002, 1.2, 0.85, 0.15), op(1.5, 0.15, 0.002, 0.4, 0.1, 0.1), op(2.5, 0.1, 0.002, 0.3, 0.0, 0.1), op(1, 0.2, 0.002, 0.5, 0.2, 0.1)],
      mode=MONO, cutoff=7000),

    # ---------------- Lead ----------------
    P("Solar Flare", "Lead", "Bright, aggressive mono lead with delay throw.", 1,
      [op(1, 1, 0.003, 1, 0.9, 0.2), op(2, 0.5, 0.003, 0.5, 0.6, 0.2), op(1, 0.4, 0.003, 0.4, 0.5, 0.2), op(3, 0.3, 0.003, 0.3, 0.5, 0.2)],
      fb=0.6, mode=MONO, glide=0.06, dlyMix=0.2, dlyTime=0.375, revMix=0.12),
    P("Brass Tangent", "Lead", "Brass-like swell: modulator attack slower than carrier.", 3,
      [op(1, 1, 0.04, 0.8, 0.8, 0.2), op(1, 0.6, 0.06, 0.5, 0.7, 0.2, 0.7), op(1, 0.3, 0.05, 0.5, 0.5, 0.2), op(1, 0.3, 0.05, 0.4, 0.5, 0.2)],
      fb=0.4, revMix=0.15),
    P("Chrome Whistle", "Lead", "Airy sine on Op1 layered with a stacked bright voice.", 5,
      [op(2, 0.5, 0.01, 1, 0.8, 0.3), op(1, 1, 0.005, 1, 0.8, 0.3), op(2, 0.35, 0.005, 0.6, 0.6, 0.3), op(4, 0.15, 0.005, 0.4, 0.3, 0.3)],
      mode=LEGATO, glide=0.05, revMix=0.2, dlyMix=0.15),
    P("Wire Lead", "Lead", "One modulator drives three detuned carriers for width.", 7,
      [op(1, 1, 0.003, 1, 0.9, 0.2), op(2, 0.6, 0.003, 1, 0.9, 0.2, f=7), op(3, 0.4, 0.003, 1, 0.9, 0.2, f=-7), op(1, 0.45, 0.003, 0.8, 0.7, 0.2)],
      fb=0.5, cutoff=9000, dlyMix=0.12),
    P("Overdrive Ribbon", "Lead", "Heavy stack with max feedback, tamed by the filter.", 1,
      [op(1, 1, 0.003, 1, 0.9, 0.2), op(1, 0.8, 0.003, 1, 0.8, 0.2), op(1, 0.7, 0.003, 1, 0.8, 0.2), op(1, 0.6, 0.003, 1, 0.8, 0.2)],
      fb=0.9, mode=LEGATO, glide=0.12, cutoff=4500, resonance=0.2),
    P("Hollow Reed", "Lead", "Soft, breathy lead; slow Op3 attack adds the blow.", 6,
      [op(1, 1, 0.05, 1, 0.9, 0.25, 0.3), op(1, 0.15, 0.05, 1, 0.8, 0.25), op(2, 0.4, 0.08, 1, 0.8, 0.25, 0.3), op(4, 0.08, 0.05, 1, 0.6, 0.25)],
      dlyMix=0.15, revMix=0.2),
    P("Sync Chaser", "Lead", "Hard, sync-like tone from high-ratio Op3/Op4 into Op2.", 2,
      [op(1, 1, 0.002, 1, 0.9, 0.15), op(1, 0.6, 0.002, 1, 0.8, 0.15), op(2.5, 0.4, 0.002, 0.6, 0.5, 0.15), op(5, 0.2, 0.002, 0.4, 0.3, 0.15)],
      fb=0.3, mode=MONO, glide=0.03),
    P("Pure Glide", "Lead", "Near-sine portamento lead for melodies.", 6,
      [op(1, 1, 0.01, 1, 1, 0.3), op(1, 0.2, 0.01, 1, 0.8, 0.3), op(2, 0.2, 0.01, 1, 0.9, 0.3), op(1, 0.1, 0.01, 1, 0.8, 0.3)],
      mode=MONO, glide=0.15, revMix=0.2, dlyMix=0.2),

    # ---------------- Pad ----------------
    P("Aurora Wash", "Pad", "Slow, detuned two-pair pad with long reverb.", 6,
      [op(1, 1, 1.2, 3, 0.9, 2.5), op(2, 0.25, 1.5, 3, 0.8, 2.5), op(1, 0.8, 1.2, 3, 0.9, 2.5, f=8), op(3, 0.2, 1.5, 3, 0.7, 2.5, f=-6)],
      revMix=0.45, revSize=0.85, dlyMix=0.2, dlyTime=0.5),
    P("Velvet Cloud", "Pad", "One slow modulator brushing three carriers.", 7,
      [op(0.5, 0.7, 0.9, 3, 0.9, 2), op(1, 1, 0.9, 3, 0.9, 2), op(2, 0.5, 0.9, 3, 0.9, 2, f=5), op(1, 0.25, 2.0, 3, 0.8, 2)],
      revMix=0.4, revSize=0.8, cutoff=6000),
    P("Glacier Choir", "Pad", "Vowel-ish diamond with gentle feedback.", 4,
      [op(1, 1, 0.9, 3, 0.9, 2), op(2, 0.3, 1.2, 3, 0.8, 2), op(3, 0.2, 1.2, 3, 0.7, 2), op(1, 0.2, 1.5, 3, 0.8, 2)],
      fb=0.3, cutoff=3500, revMix=0.4, revSize=0.9),
    P("Tidal Drift", "Pad", "Sub sine plus an evolving stack (Op3 swells over 2 s).", 5,
      [op(0.5, 0.6, 1, 3, 0.9, 2), op(1, 1, 0.8, 3, 0.9, 2), op(1, 0.4, 2, 3, 0.9, 2, f=7), op(2, 0.2, 1.5, 3, 0.7, 2)],
      revMix=0.35, dlyMix=0.15, dlyTime=0.6),
    P("Dust Halo", "Pad", "Additive organ-pad, each partial slightly detuned.", 8,
      [op(1, 0.8, 1, 3, 0.9, 2), op(2, 0.4, 1.2, 3, 0.9, 2, f=3), op(3, 0.25, 1.4, 3, 0.9, 2, f=-4), op(4, 0.15, 1.6, 3, 0.9, 2, f=2)],
      cutoff=5000, revMix=0.4),
    P("Neon Fog", "Pad", "Inharmonic 1.5 ratio gives a hazy, metallic pad.", 3,
      [op(1, 1, 1, 3, 0.9, 2.5), op(1.5, 0.2, 1.2, 3, 0.7, 2.5), op(1, 0.3, 1.2, 3, 0.8, 2.5), op(2, 0.2, 1.5, 3, 0.6, 2.5)],
      fb=0.15, cutoff=4000, resonance=0.25, revMix=0.5, revSize=0.9),
    P("Orbital Strings", "Pad", "String-ensemble-style pad from feedback-saw modulators.", 6,
      [op(1, 1, 0.4, 2, 0.9, 1.2), op(1, 0.45, 0.3, 2, 0.6, 1.2), op(1, 1, 0.4, 2, 0.9, 1.2, f=10), op(1, 0.45, 0.3, 2, 0.6, 1.2, f=-3)],
      fb=0.2, cutoff=5500, revMix=0.35),
    P("Low Lantern", "Pad", "Dark, warm pad for underscoring.", 1,
      [op(1, 1, 1.5, 3, 0.9, 3), op(1, 0.35, 1.5, 3, 0.8, 3), op(2, 0.2, 2, 3, 0.7, 3), op(1, 0.15, 2, 3, 0.6, 3)],
      cutoff=1200, resonance=0.15, revMix=0.45, revSize=0.85),

    # ---------------- Keys ----------------
    P("Tine Piano", "Keys", "Electric-piano feel: Op4 at ratio 14 gives the tine click.", 6,
      [op(1, 1, 0.001, 2.5, 0.0, 0.4, 0.6), op(1, 0.3, 0.001, 1.2, 0.0, 0.4, 0.8), op(1, 0.4, 0.001, 2, 0.0, 0.4, 0.6), op(14, 0.25, 0.001, 0.08, 0.0, 0.1, 0.9)],
      revMix=0.15),
    P("Glass Bell Keys", "Keys", "Bell-tone keys from non-integer ratios.", 6,
      [op(1, 1, 0.001, 3, 0.0, 1, 0.6), op(3.5, 0.3, 0.001, 1.5, 0.0, 1, 0.7), op(1, 0.6, 0.001, 2.5, 0.0, 1), op(1.41, 0.3, 0.001, 1.2, 0.0, 1)],
      revMix=0.3, dlyMix=0.1),
    P("Crystal Mallet", "Keys", "Hard mallet with fast-decaying bright partials.", 3,
      [op(1, 1, 0.001, 1, 0.0, 0.4, 0.7), op(4, 0.35, 0.001, 0.3, 0.0, 0.2, 0.8), op(7, 0.2, 0.001, 0.1, 0.0, 0.1), op(1, 0.2, 0.001, 0.2, 0.0, 0.1)],
      revMix=0.2),
    P("Funk Strike", "Keys", "Snappy, percussive keyboard for comping.", 1,
      [op(1, 1, 0.001, 0.5, 0.2, 0.1, 0.7), op(3, 0.5, 0.001, 0.2, 0.1, 0.1, 0.8), op(1, 0.3, 0.001, 0.2, 0.0, 0.1), op(2, 0.2, 0.001, 0.1, 0.0, 0.1)],
      fb=0.4, cutoff=7000, resonance=0.3),
    P("Drawbar Lite", "Keys", "Additive organ: four sine partials at full sustain.", 8,
      [op(0.5, 0.6, 0.003, 1, 1, 0.05, 0), op(1, 0.8, 0.003, 1, 1, 0.05, 0), op(2, 0.5, 0.003, 1, 1, 0.05, 0), op(3, 0.35, 0.003, 1, 1, 0.05, 0)],
      revMix=0.2),
    P("Music Box Dream", "Keys", "Tiny, high-pitched comb-like plucks with reverb.", 6,
      [op(2, 1, 0.001, 1.8, 0.0, 0.8), op(7, 0.2, 0.001, 0.4, 0.0, 0.3), op(4, 0.5, 0.001, 1.2, 0.0, 0.8), op(11, 0.15, 0.001, 0.2, 0.0, 0.2)],
      revMix=0.35, revSize=0.7),
    P("Harp Shimmer", "Keys", "Plucked string-ish tone with a pure sine body.", 5,
      [op(1, 0.6, 0.001, 2, 0.0, 0.8), op(1, 1, 0.001, 1.5, 0.0, 0.8), op(2, 0.3, 0.001, 0.5, 0.0, 0.5), op(3, 0.15, 0.001, 0.2, 0.0, 0.3)],
      revMix=0.3, dlyMix=0.1),
    P("Vibe Bar", "Keys", "Soft metallic bar; long carrier decay.", 6,
      [op(1, 1, 0.001, 3, 0.0, 1, 0.6), op(4, 0.2, 0.001, 0.5, 0.0, 0.5), op(4, 0.3, 0.001, 1, 0.0, 0.8), op(1, 0.1, 0.001, 0.5, 0.0, 0.5)],
      revMix=0.25, dlyMix=0.12, dlyTime=0.3),

    # ---------------- Percussion ----------------
    P("Kick Core", "Percussion", "Low thump with a short FM click; play around C1-C2.", 1,
      [op(0.5, 1, 0.001, 0.3, 0.0, 0.1, 0.8), op(1, 0.6, 0.001, 0.02, 0.0, 0.02), op(1, 0), op(3, 0.3, 0.001, 0.01, 0.0, 0.01)],
      fb=0.5, cutoff=3000),
    P("Metal Tick", "Percussion", "Hi-hat-like: dense inharmonic stack, high-passed.", 2,
      [op(1, 1, 0.001, 0.08, 0.0, 0.08, 0.8), op(3.7, 0.6, 0.001, 0.05, 0.0, 0.05), op(5.2, 0.5, 0.001, 0.04, 0.0, 0.04), op(11.3, 0.4, 0.001, 0.03, 0.0, 0.03)],
      fb=0.7, fltType=HP, cutoff=4000),
    P("Clank Plate", "Percussion", "Struck metal plate; diamond of odd ratios.", 4,
      [op(1, 1, 0.001, 0.4, 0.0, 0.4), op(2.73, 0.4, 0.001, 0.3, 0.0, 0.3), op(4.1, 0.35, 0.001, 0.25, 0.0, 0.25), op(6.6, 0.3, 0.001, 0.2, 0.0, 0.2)],
      revMix=0.2),
    P("Log Drum", "Percussion", "Hollow wooden tone, two short pairs.", 6,
      [op(1, 1, 0.001, 0.25, 0.0, 0.2, 0.8), op(2, 0.35, 0.001, 0.05, 0.0, 0.05), op(1.5, 0.5, 0.001, 0.15, 0.0, 0.1), op(3, 0.2, 0.001, 0.03, 0.0, 0.03)],
      revMix=0.12),
    P("Snap Rim", "Percussion", "Noisy rim click from maximum feedback.", 1,
      [op(1, 1, 0.001, 0.1, 0.0, 0.08, 0.9), op(1.5, 0.5, 0.001, 0.05, 0.0, 0.05), op(2.3, 0.5, 0.001, 0.04, 0.0, 0.04), op(1, 0.7, 0.001, 0.05, 0.0, 0.05)],
      fb=1.0, fltType=BP, cutoff=2500, resonance=0.2),
    P("Steel Pan Hit", "Percussion", "Tuned steel-drum-like ring.", 3,
      [op(1, 1, 0.001, 0.8, 0.0, 0.5, 0.7), op(2, 0.3, 0.001, 0.2, 0.0, 0.2), op(3, 0.25, 0.001, 0.3, 0.0, 0.3), op(1, 0.2, 0.001, 0.2, 0.0, 0.2)],
      revMix=0.2),
    P("Tom Drop", "Percussion", "Deep tom-like body with a short attack transient.", 1,
      [op(0.5, 1, 0.001, 0.5, 0.0, 0.3, 0.8), op(1.5, 0.3, 0.001, 0.05, 0.0, 0.05), op(1, 0), op(1, 0)],
      revMix=0.15, cutoff=5000),
    P("Zap Blip", "Percussion", "Short sci-fi blip with ping-pong echoes.", 1,
      [op(1, 1, 0.001, 0.15, 0.0, 0.1), op(8, 0.7, 0.001, 0.06, 0.0, 0.06), op(0.5, 0.4, 0.001, 0.1, 0.0, 0.1), op(1, 0)],
      fb=0.3, dlyMix=0.3, dlyTime=0.19, dlyFeedback=0.45),
]

# Output-gain trims (dB) that level-match quieter patches to the rest of the bank.
GAIN_TRIM = {"Rubber Floor": -1, "Sub Piston": -1, "Gravel Pluck": -1, "Neon Saw Bass": 4, "Wooden Thump": -1,
             "Elastic Reese": -2, "Glass Sub": -2, "Overdrive Ribbon": -2, "Aurora Wash": -2, "Velvet Cloud": -2,
             "Dust Halo": 2, "Snap Rim": 0}
for _p in PRESETS:
    if _p["name"] in GAIN_TRIM:
        _p["g"]["gain"] = GAIN_TRIM[_p["name"]]

# v2 FX touches: chorus on lush sounds, saturation on gritty ones.
FX_V2 = {
    "Neon Saw Bass":    dict(satDrive=9, satMix=0.6),
    "Gravel Pluck":     dict(satDrive=12, satMix=0.5),
    "Overdrive Ribbon": dict(satDrive=10, satMix=0.7),
    "Solar Flare":      dict(satDrive=6, satMix=0.35),
    "Funk Strike":      dict(satDrive=8, satMix=0.4),
    "Tine Piano":       dict(chorusRate=0.5, chorusDepth=0.35, chorusMix=0.5),
    "Aurora Wash":      dict(chorusRate=0.3, chorusDepth=0.6, chorusMix=0.6),
    "Orbital Strings":  dict(chorusRate=0.6, chorusDepth=0.5, chorusMix=0.7),
    "Velvet Cloud":     dict(chorusRate=0.25, chorusDepth=0.5, chorusMix=0.5),
    "Elastic Reese":    dict(chorusRate=0.4, chorusDepth=0.3, chorusMix=0.4),
    "Drawbar Lite":     dict(chorusRate=4.5, chorusDepth=0.2, chorusMix=0.4),
}
for _p in PRESETS:
    _p["g"].update(FX_V2.get(_p["name"], {}))

GLOBAL_LABELS = dict(mode="Mode", glide="Glide s", fltType="Filter", cutoff="Cutoff Hz", resonance="Reso",
                     dlyTime="Dly s", dlyFeedback="Dly FB", dlyMix="Dly mix", revSize="Rev size",
                     revDamp="Rev damp", revMix="Rev mix", gain="Gain dB", voices="Voices",
                     satDrive="Sat drive dB", satMix="Sat mix", chorusRate="Chorus Hz", chorusDepth="Chorus depth",
                     chorusMix="Chorus mix")
VALUE_NAMES = dict(mode=["Poly", "Mono", "Legato"], fltType=["LP", "BP", "HP"])


def fmt(x):
    return f"{x:g}"


def to_values(p):
    vals = [("algorithm", p["algo"] - 1), ("feedback", p["fb"])]
    for i, o in enumerate(p["ops"], start=1):
        vals += [(f"op{i}_{k}", v) for k, v in o.items()]
    vals += list(p["g"].items())
    return vals


def main():
    names = [p["name"] for p in PRESETS]
    assert len(names) == len(set(names)), "duplicate preset names"
    assert len(PRESETS) == 40, len(PRESETS)

    h = ["// GENERATED by tools/gen_presets.py - do not edit by hand.", "#pragma once", "#include <vector>", "",
         "namespace ez", "{", "struct PresetValue { const char* id; float value; };",
         "struct FactoryPreset { const char* name; const char* category; std::vector<PresetValue> values; };", "",
         "inline const std::vector<FactoryPreset>& factoryPresets()", "{",
         "    static const std::vector<FactoryPreset> presets {"]
    for p in PRESETS:
        body = ", ".join(f'{{ "{k}", {float(v)!r}f }}' for k, v in to_values(p))
        h.append(f'        {{ "{p["name"]}", "{p["cat"]}", {{ {body} }} }},')
    h += ["    };", "    return presets;", "}", "} // namespace ez", ""]
    (ROOT / "Source" / "FactoryPresets.h").write_text("\n".join(h))

    md = ["# EEzy FM factory presets", "",
          "Generated from `tools/gen_presets.py` (the single source of truth). Edit the table there and re-run it to",
          "change presets. Op columns read `ratio / level / A-D-S-R`; fine-tune is shown only when non-zero.",
          "Unlisted globals use defaults: Poly, 8 voices, LP filter open (20 kHz), saturation/chorus/delay/reverb off, -6 dB out.", ""]
    for cat in ["Bass", "Lead", "Pad", "Keys", "Percussion"]:
        md += [f"## {cat}", "", "| # | Preset | Algo | FB | Op1 | Op2 | Op3 | Op4 | Globals | Notes |",
               "|---|---|---|---|---|---|---|---|---|---|"]
        for idx, p in enumerate(PRESETS):
            if p["cat"] != cat:
                continue
            ops = []
            for o in p["ops"]:
                if o["level"] == 0:
                    ops.append("off")
                    continue
                s = f'{fmt(o["ratio"])} / {fmt(o["level"])} / {fmt(o["attack"])}-{fmt(o["decay"])}-{fmt(o["sustain"])}-{fmt(o["release"])}'
                if o["fine"]:
                    s += f' ({o["fine"]:+g} ct)'
                ops.append(s)
            gl = ", ".join(f'{GLOBAL_LABELS[k]} {VALUE_NAMES[k][v] if k in VALUE_NAMES else fmt(v)}' for k, v in p["g"].items())
            md.append(f'| {idx + 1} | **{p["name"]}** | {p["algo"]} | {fmt(p["fb"])} | ' + " | ".join(ops) + f' | {gl or "-"} | {p["desc"]} |')
        md.append("")
    (ROOT / "PRESETS.md").write_text("\n".join(md))
    print(f"Wrote {len(PRESETS)} presets")


if __name__ == "__main__":
    main()
