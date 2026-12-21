# EEzy Log Drum

Amapiano **log drum synth** by lelanga (EEzy Plugins). Original synthesis, original presets and patterns: nothing is copied from other products. Imports log drum sounds and presets from other synths as far as their formats can honestly be read.

![EEzy Log Drum](docs/eezylogdrum_easy.png)

- Formats: macOS AU + VST3 (Apple Silicon and Intel), Windows VST3 (x64). Instrument (`aumu`, code `Ezld`).
- 33 factory sounds: Classic, Deep, Talking, Bright & Pluck, Hard, Patterns.
- Light: about **0.7 %** of one core for one voice with every stage on, **2.3 %** for 6 voices + all effects, 0.05 % when silent (48 kHz, cloud x86 core).

## Installation guide
**macOS:** unzip the release, right-click `Install-Mac.command` > Open (installs to `~/Library/Audio/Plug-Ins`, removes quarantine, signs ad-hoc, refreshes the AU cache). Restart the DAW. Or use the **EEzy Plugins bundle** installer (all plug-ins).
**Windows:** unzip, run `Install-Windows.bat` (copies the VST3 to `C:\Program Files\Common Files\VST3`), or use the bundle installer.
**Build from source:** `cmake -B build && cmake --build build --config Release --target install_plugins` (JUCE 8 is fetched automatically, or pass `-DJUCE_PATH=...`).
Find it as *EEzy Plugins > EEzy Log Drum*.

## The sound
- **Body**: sine that morphs to triangle and a rounded square (Shape), phase-modulated by a second oscillator (Body FM, FM Ratio, FM Decay) for the woody "knock" that fades into a round tone.
- **Sub** (pure sine at the note), **Wood** (inharmonic 2.76x partial, marimba-like), **Knock** (band-passed noise strike: level, tone, decay), **Sample** layer (any one-shot, tuned from its detected root, follows pitch, glide and bends).
- **Pitch Drop** (semitones + time) and **Tail Bend** (slow bend of the tail, up or down), plus pitch bend (range 1-24 st).
- **Amp**: attack, decay, sustain, release, velocity.
- **Tone & Talk**: low-pass with envelope and resonance; **Talk** is a two-formant vowel filter that closes from "aah" to "ooh" (Talk Speed) - the talking log drum. Mod wheel adds Talk live.
- **Drive** (Warm / Hard / Fold), Low Cut, Sub EQ (80 Hz shelf), Air (6 kHz shelf), **Spread**, tempo-synced ping-pong **Echo**, Width, Output, safe output stage (never above 0 dBFS).

## What producers asked for, and what EEzy Log Drum adds
Research (producer guides, plug-in pages, forum threads; see below) shows the log drum lives on **pitch drop + glide**, must be **in key and in bass range**, and that existing tools are mostly sample players or preset packs with one or two macros. Added:
- **Glide modes**: Off, Overlap (legato playing), Always. **Smart Glide**: big leaps glide faster, small steps smoother, and slid notes get a softer restrike so walking lines stay clear but connected.
- **Voice**: Mono (restrike every note, last-note priority, returns to held notes), Legato (no restrike when overlapping), Poly (6 voices).
- **Key Lock**: every note snaps to the chosen root and scale (chromatic, major, minor, minor pentatonic) - no wrong notes in a bass line.
- **Bass Range**: folds any note by octaves into a two-octave log drum range (Deep E1, Classic A1, High E2) so melodies played anywhere sit right.
- **Patterns**: 8 original log drum grooves (Walk, Bounce, Gwara Roll, Deep Glide, Talker, Sparse, School Run, Octave Jump) with slides and accents. Hold a note to play; the held note transposes the pattern. Synced to the host when it plays, free-running at host tempo otherwise. Rate 1/16, 1/8, 1/16T, Swing.
- **Randomize**: new sound within musical ranges (keeps groove, key and output) - against "every log drum sounds the same".
- **Echo** with band-limited feedback (no bass in the repeats), **Spread** that stays 100 % mono-compatible, **Mono Bass** (everything under 120 Hz centred, 24 dB/oct).
- **Auto Gain** (level after drive/EQ matched to before, 1.5 s), **Humanize** (+-10 cents, velocity and decay variation), anti-click restrikes (phase continues).
- **Easy mode** (15 controls, big knobs) and **Expert** (everything); saved with the project. I/O meters, live preview of amplitude + pitch curve, on-screen keyboard.

## Importing log drums from other synths
Drop a file on the window or press **Import...**. **Report** shows exactly what was kept, approximated and lost. Fidelity is stated honestly:

| Source | What is read | Fidelity |
|---|---|---|
| **.wav / .aif / .flac / .mp3 / .ogg** one-shot (most log drum packs) | Sample layer (stored in the project) + **Match Sound**: root note, pitch drop and drop time, decay, attack, FM brightness and decay, knock, tail bend | MEDIUM (tested: 12 st drop recovered as 12.3 st, 450 ms decay as 435 ms) |
| **Vital** `.vital` (plain JSON) | amp envelope, glide time/mode, mono/legato/poly, env -> transpose (pitch drop + time), env -> cutoff, osc 1 FM/distortion -> Body FM, osc 2 octave-down -> Sub, filter 1, distortion, delay, bend range | MEDIUM (wavetables, LFOs, other routings listed as lost) |
| **Ableton** `.adg` / `.adv` (gzip XML) | Simpler/Sampler: the referenced sample is loaded + Match Sound (if it exists on this computer). Synth devices: attack/decay/sustain/release/glide/cutoff/resonance/drive by parameter name | MEDIUM with a sample, LOW otherwise |
| **.fxp / .fxb** with an XML patch chunk (e.g. Surge) | same name-based mapping, units guessed | LOW |
| **Serum 1, Sylenth1** and other `.fxp` with private binary chunks | preset name only -> closest factory sound by name | NONE |
| **Serum 2** `.SerumPreset` | name from the JSON header; the body is zstd + CBOR and is not decoded | NONE |
| **u-he** `.h2p` and other `key=value` text | name-based heuristic | LOW |
| **EEzy** `.eezylog` (Save...) | everything | HIGH |

**Best route for any synth** (Serum, Sylenth, Phase Plant, FL Sytrus/3xOsc, Massive, Pigments...): render one note of the preset to a .wav in your DAW and drop it in. Match Sound rebuilds the synth settings and you also get the original sound as the Sample layer.

## Research notes
Surveyed: Log Drums X (Afroplug, free rompler, preset-based), Yano Log (Bumpin Audio, free beta, mono, one macro for drop/FM/decay/drive), Ableton racks and sample kits (LANDR, Loopmasters, Spitfire/Splice Amapiano packs), FL Studio DX10 "Log Drum" starting point, producer guides (FM body, ~+10 st drop over ~30 ms, ~70-400 ms decay, glide for the "walk", gentle saturation, tune to the song's root). Preset formats: Vital JSON (open), Serum 2 (XferJson + zstd/CBOR, reverse-engineered only), Serum 1/Sylenth1 fxp (private chunks), Phase Plant (binary/ZIP), Ableton (gzip XML). Direct user complaints were hard to find (few reviews), so the features answer the needs the guides describe.

## Tests
`tests/LogTest.cpp` (JUCE console harness; `xvfb-run` on Linux, run directly on macOS): 33 presets finite/audible/<= 0 dBFS; exact pitch (A2 = 110.00 Hz), pitch drop, tail bend; glide modes, mono last-note return, Smart Glide; Key Lock and Bass Range for all 128 notes; patterns on the internal clock and host-synced to the grid; width/Spread mono-compatibility/Mono Bass (-40 dB); tempo echo; Auto Gain (0.0 dB vs 3.5 dB off); safe output with 6 voices +12 dB; extreme values and preset switches during notes; Match Sound accuracy; every importer; .eezylog round trip; project state with sample; CPU; UI QA (Easy + Expert at 60/100/150/200 %) + screenshots. CI also runs `auval -v aumu Ezld EEzy` and pluginval level 5 on macOS and Windows.

## License
AGPL v3.
