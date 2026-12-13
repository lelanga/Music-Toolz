# EEzy Synth

**by lelanga · EEzy Plugins**: a free, original, very light wavetable + sample synthesizer for macOS and Windows that can **load other synths' sounds** (Vital presets, wavetables, samples, SFZ) and **match recordings** of sounds from synths like Serum and Diva. Two wavetable oscillators with up to 7-voice unison, 12 built-in morphing wavetables, sample/SFZ playback, six filters, two LFOs, a 6-slot mod matrix, four auto-mapped macros, sub layer, MPE, glide and pitch FX, tempo-synced delay and LFOs, a live synced waveform display, chorus/delay/reverb, **Easy and Expert modes**, 27 presets.

![EEzy Synth, Easy mode](docs/eezy-synth.png)
![EEzy Synth, Expert mode](docs/eezy-synth-expert.png)

| Format | macOS 12+ (Apple Silicon + Intel) | Windows 10/11 (64-bit) |
|---|---|---|
| VST3 | yes | yes |
| AU (Instrument) | yes | n/a |

## Installation guide

### macOS

1. Download `EEzySynth-<version>-macOS.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases). Look for the release titled **EEzy Synth**.
2. Double-click the zip to unpack it.
3. **Right-click** `Install-Mac.command`, choose **Open**, then click **Open** again in the dialog.
   - A plain double-click is blocked because the build isn't notarized by Apple yet.
   - If macOS still refuses, go to **System Settings > Privacy & Security** and click **Open Anyway**.
   - **Don't drag the plug-ins into `/Library/Audio/Plug-Ins` yourself.** macOS blocks downloaded copies there. The installer unblocks the plug-ins and signs them for your Mac.
4. Restart your DAW, or rescan plug-ins.

The plug-ins are installed to `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`.

### Windows

1. Download `EEzySynth-<version>-Windows-x64.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases).
2. Right-click the zip, choose **Extract All...**, then click **Extract**.
3. Double-click `Install-Windows.bat`.
   - If SmartScreen shows "Windows protected your PC", click **More info**, then **Run anyway**.
   - Click **Yes** on the administrator prompt.
4. Restart your DAW, or rescan plug-ins.

The plug-in is installed to `C:\Program Files\Common Files\VST3\EEzy Synth.vst3`.

### Finding EEzy Synth in your DAW

| DAW | Where to look |
|---|---|
| **Ableton Live** | Settings > Plug-Ins > **Rescan** (Option/Alt-click for a full rescan), then **Plug-Ins > EEzy Plugins > EEzy Synth**. |
| **FL Studio** | Options > Manage plugins > **Find plugins**, then add EEzy Synth from the Channel rack (+ > More plugins). |
| **Logic Pro** | Instrument slot > **Audio Units > EEzy Plugins > EEzy Synth**. |
| **Reaper** | Options > Preferences > Plug-ins > VST > **Re-scan**, then FX > EEzy Synth. |

**Uninstall:** delete `EEzy Synth.vst3` and `EEzy Synth.component` from the folders above.

## Using it

- **Easy mode**: preset browser, wavetable and Position, unison Voices/Detune, Brightness, Resonance, Attack/Release, four macros (Tone, Motion, Space, Edge), Reverb, Width, Volume and an on-screen keyboard. Everything else keeps working underneath.
- **Expert mode**: all of it. Osc A/B (wavetable, position, level, tune, fine), unison/sub/noise, filter (LP12, LP24, HP12, Band, Notch, Ladder) with drive, env amount and key track, amp and second envelope, two LFOs (sine, triangle, saw, square, S&H), 6-slot mod matrix (LFO/envelopes/velocity/mod wheel/key/random/macros to cutoff, resonance, positions, pitch, level, pan, detune, drive, FX mixes), effects, voice settings (polyphony, mono/legato, glide, bend, quality) and output (width, bass mono, volume, auto level).
- The mode is saved with the project (not automatable). Both modes edit the same parameters.

## Playing features (1.1)

| Feature | Details |
|---|---|
| **Live waveform** | Wavetable view moves with the real modulated position; a triggered scope of the output is locked to the note so it holds still. |
| **Sub layer** | Sine, triangle, square, saw (band-limited), -1/-2 octaves. |
| **MPE** | Turn on *MPE*: per-note pitch bend (range up to 96 st, default 48), pressure to brightness, slide (CC74) to wavetable position; Pressure/Slide are also mod sources. Mono mode is ignored while MPE is on. |
| **Glide** | Always or Legato, in poly and mono. |
| **Pitch FX** | Pitch envelope (+/-24 st) and vibrato with fade-in. |
| **Tempo sync** | Delay and both LFOs, 4 bars to 1/32 plus dotted and triplets; follows host BPM and bar position. |

See [CHANGELOG.md](CHANGELOG.md).

## Smart features

| Feature | What it does |
|---|---|
| **Macro auto-mapping** | Tone/Motion/Space/Edge are mapped from the current patch. A bright patch gets a Tone macro that darkens, a wet patch gets a Space macro that dries, so every macro always has headroom. Re-run with *Auto-map Macros*. Runs on every preset load and import. |
| **Smart Randomize** (*Dice*) | Style-aware (Any, Bass, Lead, Pad, Pluck, Keys) with bounded ranges so results are never silent or harsh; *Amount* below 100% gently mutates the current patch instead. |
| **Preset morph** | *Store A*, change anything, *Store B*, then drag *A <-> B morph*: continuous parameters glide, switches flip at the halfway point. |
| **Match Sound** | Pick a recording of a held note (for example bounced from Serum or Diva). EEzy Synth detects pitch, builds a morphing wavetable from successive cycles of the note, derives the amp envelope, wires Env 2 to the wavetable position so the timbre evolves like the original, and also loads the raw recording as a sample for A/B. |
| **Auto Level** | Slow, bounded loudness leveller (about -9 to +6 dB) so presets and imports sit at a similar level. The footer shows CPU and voices. |
| **Safe output** | Soft clip above -1 dBFS; the output never exceeds 0 dBFS. |
| **Band-limited everywhere** | Mip-mapped wavetables pick a harmonic-limited table per note, so there is no aliasing without oversampling. |

## Loading other synths' sounds (honest feasibility)

Serum and Diva presets are proprietary and their engines differ from EEzy Synth, so an exact null-test copy is not possible. What works, in order of reliability:

| Source | Support | Fidelity |
|---|---|---|
| **Wavetable .wav** (Serum/Vital/Surge style, `clm ` chunk or auto-detected 2048/1024/512/256 frames) | Osc A as a morphing wavetable | **Exact** waveform |
| **Sample .wav/.aif/.flac**, **SFZ** | Multi-region sampler: key/velocity ranges, root key, tune, volume, loops, amp attack/release. Pitch is auto-detected for single samples | **Exact** playback, EEzy filter/envelopes on top |
| **Vital .vital** | Baked wavetable keyframes (linear-morphed to 64 frames), levels, tune, unison, filter, 2 envelopes, 2 LFOs, up to 6 modulation routings (Env 2 to cutoff goes to the filter envelope amount), macros, chorus/delay/reverb | **Medium**: same waveforms, envelopes and settings; filter/unison/LFO algorithms differ. Procedural wavetable components, filter 2, osc 3, phaser/flanger/EQ/compressor are reported as lost |
| **Match Sound** (audio of any synth's note) | Pitched sounds become an editable morphing patch; noisy/percussive sounds become a sample | **Medium** for single-voice evolving sounds (tested on a synthetic evolving note: 1.0 dB mean harmonic-level error). Not captured: unison width, fast resonant sweeps, FX tails, polyphony |
| **Serum .fxp / .SerumPreset** | Container recognised and the preset name/tags read. The sound data is a proprietary compressed format (zstd + CBOR), which this plug-in does not decode | **None for parameters**: loads the closest EEzy template by tag (Pad, Bass, Lead...). For the real sound, load Serum's own wavetable .wav files and/or use Match Sound |
| **Diva .h2p** (u-he text) | Heuristic fuzzy-name parser: cutoff, resonance, envelopes, detune, chorus/reverb/delay, polyphony | **Low**: oscillator/filter models are not mapped, and the key names could not be verified against official documentation. Use Match Sound for real accuracy |
| Diva/Serum **.fxp binary banks** from other products | Not decodable | none |

Use *Import...* (or drop a file on the window) for presets, wavetables, samples and SFZ; *Match Sound...* for recordings. Every import shows a report listing what was mapped, approximated and lost. Imported wavetables and samples are embedded in the project state (16-bit, compressed), so projects stay portable; very large sample sets make projects larger (sample import is capped at about 12 million samples in total).

## CPU and memory

Designed so many instances can run at once:

- Band-limited mip-mapped wavetables (octave tables), 32-bit fixed-point phase, linear interpolation. No oversampling needed.
- Control-rate modulation (16 samples; 32 in Eco), idle voices cost nothing, disabled oscillators/sub/noise/effects and an open filter are skipped, polyphony limit with cheapest-voice stealing.
- No allocation or locks on the audio thread. Built-in wavetables (about 20 MB) are built once per process and shared by all instances, so extra instances only cost their own voices.
- **Quality**: Eco (unison capped at 3, slower control rate), Normal, HQ (2x oversampled master drive).

Measured with `tests/bench.cpp` and `tests/SynthTest.cpp` (48 kHz, plain `-O2` x86-64 without AVX, one core of a cloud VM; a modern desktop core is faster):

| Patch | CPU, one instance |
|---|---|
| Idle (no notes) | 0.06 % |
| Eco, 1 oscillator, 1 note | 0.15 % |
| Normal, 1 oscillator + LP24, 4-note chord | 0.5 % |
| Normal, 2 oscillators + sub, 8-note chord | 1.3 % |
| Heavy: 2 osc x 7 unison, ladder filter, chorus + delay + reverb, 8 notes | 3.0 % |
| Worst case: HQ, 16 voices x 7 unison x 2 osc + all effects | 6.0 % |
| Factory presets through the full plug-in (4-note chord) | 0.2 to 1.4 % |

The code is plain scalar C++ written so the compiler can auto-vectorise it; there are no hand-written SIMD intrinsics yet.

## Tests

- `EEzySynth/tests/bench.cpp` (stand-alone, no JUCE): band-limited check (alias energy -71 dB at a 3 kHz saw), no NaN/Inf with extreme settings, safe output, idle-voice freeing, polyphony limit, CPU benchmark.
- `EEzySynth/tests/SynthTest.cpp` (JUCE console app): all 27 presets render finite, audible and below 0 dBFS; wavetable (with/without `clm`), sample, SFZ, Vital, Serum and h2p imports; Match Sound accuracy; state save/restore including imported wavetables; 20 Smart Randomize runs; A/B morph; whole-plug-in CPU; editor screenshots.
- CI builds macOS (universal), checks `auval -v aumu Ezsy EEzy`, and runs pluginval strictness 5 on VST3 and AU, plus pluginval on Windows.

Run locally: `cmake -S EEzySynth/tests -B build-tests -DJUCE_PATH=/path/to/JUCE && cmake --build build-tests && build-tests/SynthTest_artefacts/Release/SynthTest` and `g++ -O2 -std=c++17 -IEEzySynth/Source EEzySynth/tests/bench.cpp -o bench && ./bench`.

## Build from source

```sh
cd EEzySynth
cmake -B build -G Xcode        # macOS (or: cmake -B build -A x64 on Windows)
cmake --build build --config Release
cmake --build build --config Release --target install_plugins
```

Research notes (synth feature survey and file-format notes) are in [docs/research](docs/research). They were gathered quickly; the format notes flag what is unverified.

## Originality

All code, wavetables, presets and artwork are original. EEzy Synth does not contain code, wavetables, presets or names from Serum, Vital, Diva or other products; importers read the user's own files.

Licensed under AGPLv3 (see `LICENSE`).
