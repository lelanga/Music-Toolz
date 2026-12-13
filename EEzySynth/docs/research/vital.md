# Vital .vital preset format

Sources (fetched from raw.githubusercontent.com/mtytel/vital/main, GPL-3.0 code):
- `src/common/synth_parameters.cpp` and `.h`: parameter tables (names, ranges, defaults, scales)
- `src/common/load_save.cpp`: JSON save/load, version migrations
- `src/synthesis/framework/value.cpp`/`.h`: how parameter values are stored
- `src/common/synth_constants.h`: enum and count constants
- forum.vital.audio thread 12267 (wave_data encoding)

Not fetched (paths 404 or unavailable): envelope/filter/LFO DSP code, wavetable_creator
JSON writer, synth_strings.cpp (enum name tables). Items that depend on them are flagged.

## Top-level structure

A `.vital` file is plain JSON (UTF-8 text, nlohmann::json style):

```
{
  "synth_version": "1.0.x",        // ProjectInfo::versionString; loader rejects newer feature versions
  "preset_name": "...",
  "author": "...",
  "comments": "...",
  "preset_style": "...",
  "macro1": "MACRO 1", ... "macro4": "MACRO 4",   // macro display names
  "settings": { ... }
}
```

Loader: `LoadSave::jsonToState` (load_save.cpp). If the file version is older than the
app, `updateFromOldVersion` rewrites keys before loading. Missing keys fall back to each
parameter's `default_value`. Unknown keys are ignored.

## The `settings` object

Contains:
1. One key per parameter (flat, e.g. `"osc_1_level": 0.7071`), values are the raw
   parameter value (see Scaling below).
2. `"sample"`: sample-source object (only if a sample is loaded).
3. `"modulations"`: array of connections (see Modulations).
4. `"wavetables"`: array of exactly 3 objects, one per oscillator (osc 1, 2, 3).
5. `"lfos"`: array of 8 LFO line-generator objects (`lfo_1`..`lfo_8` shapes).

Save writes every control in `synth->getControls()`, so every parameter key is present in
real presets.

## Value storage and scaling

`Value` (value.cpp) stores the raw value in `value_` and `set()` writes it directly, so
the JSON holds the same number the DSP uses. Each parameter has `min`/`max` (the raw
range) and `default_value`. The `value_scale` (`kLinear`, `kQuadratic`, `kCubic`,
`kQuartic`, `kSquareRoot`, `kExponential`) and `display_multiply` are used for the GUI
slider mapping and display units; the GUI mapping code is not in the fetched files.

Consequences:
- Stored `osc_N_level` default is 0.70710678 (= sqrt(0.5)). Its scale is quadratic. The
  0.2.7 migration stores `sqrt(...)`, so stored level is roughly the amplitude, not the
  slider position.
- Envelope times are stored as the raw value with a quartic scale (see below).
- Filter cutoff is stored as a MIDI-note-like number (8 to 136), not Hz.

## Parameter naming

Each prefix group is expanded by `ValueDetailsLookup::addParameterGroup` using 1-based
indices (`osc_1`, not `osc_0`):

| group | count | key pattern |
|---|---|---|
| oscillators | 3 | `osc_N_<name>` |
| envelopes | 6 | `env_N_<name>` |
| LFOs | 8 | `lfo_N_<name>` |
| random LFOs | 4 | `random_N_<name>` |
| filters | 2 + fx | `filter_N_<name>`, `filter_fx_<name>` |
| modulation slots | 64 | `modulation_N_<name>` (amount, power, bipolar, stereo, bypass) |
| macros | 4 | `macro_control_N` |

Global (no prefix) keys include `delay_*`, `reverb_*`, `chorus_*`, `phaser_*`,
`flanger_*`, `compressor_*`, `distortion_*`, `eq_*`, `sample_*`, `sub_*`, `volume`,
`voice_*`, `polyphony`, `portamento_*`, `legato`, `pitch_bend_range`, `oversampling`,
`stereo_mode`, `beats_per_minute`, `bypass`.

Non-prefixed keys that are per-parameter enums use integer values stored as floats.

## Modulations

`settings.modulations` is an array (length up to 64) of objects:

```
{ "source": "lfo_1", "destination": "osc_1_wave_frame", "line_mapping": {...}? }
```

- `source` is a modulation-source name (e.g. `env_1`, `lfo_1`, `random_1`, `macro_control_1`,
  `velocity`, `modwheel`/`mod_wheel`, `pitch_wheel`, `note`, `perlin`; exact spelling of
  the built-in sources not verified).
- `destination` is a parameter key.
- `line_mapping` is only present for non-linear mappings. It is a LineGenerator JSON.
- Amount, power, bipolar, stereo, and bypass live in `settings` as `modulation_N_amount`
  etc., where N is the array index + 1.
- Empty source or destination entries are skipped on load.

## Wavetables (`settings.wavetables`)

Array of 3 objects, one per oscillator. Written by `WavetableCreator::stateToJson()`.

- Wave frames: 257 per oscillator (`kNumOscillatorWaveFrames`). `osc_N_wave_frame` runs
  0 to 256.
- Each keyframe stores `wave_data` as a Base64 string of raw **float32** time-domain
  samples, as the forum thread describes (`WaveSourceKeyframe::stateToJson` uses JUCE
  `Base64::toBase64` over `sizeof(float) * kWaveformSize` bytes). **The sample count
  (kWaveformSize) was not confirmed. The 2048 figure in the task is unverified.**
- Keyframe `position` and the `groups` and `components` nesting were not confirmed in
  source. The structure in the task (`groups[].components[].keyframes[]`) is unverified
  and should be checked against a real preset.
- Decoding a `wave_data` string: Base64-decode, then reinterpret as little-endian float32.
  Byte count / 4 gives the sample count.

Sample data (`sample.samples`, `samples_stereo`) is different: it is stored as int16 PCM
(`convertBufferToPcm` in load_save.cpp, version 0.3.7 onward).

## Filters (`filter_1_*`, `filter_2_*`, `filter_fx_*`)

| key | min | max | default | scale | units / notes |
|---|---|---|---|---|---|
| filter_N_on | 0 | 1 | 0 | indexed | |
| filter_N_model | 0 | 7 | 0 | indexed | enum, see below |
| filter_N_style | 0 | 9 | 0 | indexed | names not verified |
| filter_N_cutoff | 8 | 136 | 60 | linear | "semitones" (MIDI note scale) |
| filter_N_resonance | 0 | 1 | 0.5 | linear | shown as % |
| filter_N_drive | 0 | 20 | 0 | linear | dB |
| filter_N_mix | 0 | 1 | 1 | linear | shown as % |
| filter_N_blend | 0 | 2 | 0 | linear | |
| filter_N_keytrack | -1 | 1 | 0 | linear | shown as % |
| filter_N_blend_transpose | 0 | 84 | 42 | linear | "semitones" |
| filter_N_osc1_input | 0 | 1 | 1 (filter_1) | indexed | routing |
| filter_N_osc2_input / osc3_input / sample_input / filter_input | 0 | 1 | 0 | indexed | routing |
| filter_N_formant_x / formant_y | 0 | 1 | 0.5 | linear | |
| filter_N_formant_transpose | -12 | 12 | 0 | linear | |
| filter_N_formant_resonance | 0.3 | 1 | 0.85 | linear | |
| filter_N_formant_spread | -1 | 1 | 0 | linear | |

`FilterModel` enum (synth_constants.h): 0 Analog, 1 Dirty, 2 Ladder, 3 Digital, 4 Diode,
5 Formant, 6 Comb, 7 Phase.

Cutoff to Hz: the code treats the stored value as a MIDI note, so Hz = 440 * 2^((n-69)/12).
This is inferred from the `semitones` display unit and the 8 to 136 range. The DSP code
was not fetched, so treat this as likely but unverified.

## Envelopes (`env_1`..`env_6`)

| key | min | max | default | scale |
|---|---|---|---|---|
| env_N_delay | 0 | 1.41421356 | 0 | quartic, secs |
| env_N_attack | 0 | 2.37842 | 0.1495 | quartic, secs |
| env_N_hold | 0 | 1.41421356 | 0 | quartic, secs |
| env_N_decay | 0 | 2.37842 | 1.0 | quartic, secs |
| env_N_release | 0 | 2.37842 | 0.5476 | quartic, secs |
| env_N_attack_power / decay_power / release_power | -20 | 20 | 0 / -2 / -2 | linear |
| env_N_sustain | 0 | 1 | 1 | linear |

Max time check: 2.37842^4 = 32.0 s, and 1.41421^4 = 4.0 s. This supports
`seconds = raw^4` for kQuartic, which is the most likely mapping. The migration code in
load_save.cpp (raw = old^(2/3), then old^(3/4)) does not contradict this, but the DSP
mapping was not read, so treat it as inferred.

## LFOs (`lfo_1`..`lfo_8`) and random LFOs

- `lfo_N_frequency`: -7 to 9, default 1, exponential, displayed "secs" with
  `display_invert = true`. Likely Hz = 2^raw (display_invert suggests Hz rather than
  period). Not verified.
- `lfo_N_sync` (0 to kNumSyncOptions-1, default 1), `lfo_N_tempo` (0 to 12, default 7),
  `lfo_N_sync_type` (0 to kNumSyncTypes-1), `lfo_N_fade_time` (0 to 8 s, linear),
  `lfo_N_delay_time` (0 to 4 s), `lfo_N_phase` (0 to 1), `lfo_N_smooth_mode` (0/1),
  `lfo_N_smooth_time` (-10 to 4, exponential), `lfo_N_stereo` (-0.5 to 0.5).
- `random_N_style` (0 to kNumStyles-1), `random_N_frequency` (-7 to 9), `random_N_sync`,
  `random_N_tempo`, `random_N_stereo` (0/1).

## Oscillators (`osc_1`..`osc_3`)

Full set from `osc_parameter_list`. The most important ones are below in the table.
Waveform selection is by `wave_frame`, and the wavetable itself is in `settings.wavetables`.

## Effects

Each effect has a `*_on` switch. Keys: `delay_*`, `distortion_*`, `chorus_*`, `phaser_*`,
`flanger_*`, `reverb_*`, `compressor_*`, `eq_*`. Effect ordering is `effect_chain_order`
(a permutation index). `Effect` enum: 0 chorus, 1 compressor, 2 delay, 3 distortion,
4 eq, 5 filter_fx, 6 flanger, 7 phaser, 8 reverb.

`SourceDestination` enum (for `osc_N_destination` and `sample_destination`): 0 filter_1,
1 filter_2, 2 dual filters, 3 effects, 4 direct out. Oscillator default destinations:
osc_1 = 1 (filter_1 default `osc1_input=1`), osc_2 = 1, osc_3 = 3 (effects). Check the
current defaults in synth_parameters.cpp before relying on them.

## Top 30 parameters

Units: "raw" = value stored in the JSON. Percent parameters store 0 to 1 raw, shown as %.

| # | key | min | max | default | scale / unit |
|---|---|---|---|---|---|
| 1 | `osc_N_on` | 0 | 1 | 0 (osc_1 = 1) | indexed |
| 2 | `osc_N_level` | 0 | 1 | 0.7071 | quadratic |
| 3 | `osc_N_pan` | -1 | 1 | 0 | linear, %-displayed |
| 4 | `osc_N_transpose` | -48 | 48 | 0 | semitones, indexed |
| 5 | `osc_N_tune` | -1 | 1 | 0 | linear, cents-scale |
| 6 | `osc_N_wave_frame` | 0 | 256 | 0 | linear, frame index |
| 7 | `osc_N_unison_voices` | 1 | 16 | 1 | indexed |
| 8 | `osc_N_unison_detune` | 0 | 10 | 4.472 | quadratic |
| 9 | `osc_N_unison_blend` | 0 | 1 | 0.8 | linear, %-displayed |
| 10 | `osc_N_frame_spread` | -128 | 128 | 0 | linear, frames |
| 11 | `osc_N_stack_style` | 0 | kNumUnisonStackTypes-1 | 0 | indexed |
| 12 | `osc_N_spectral_morph_type` | 0 | kNumSpectralMorphTypes-1 | 0 | indexed |
| 13 | `osc_N_spectral_morph_amount` | 0 | 1 | 0.5 | linear, %-displayed |
| 14 | `osc_N_destination` | 0 | 13 | 0 (osc_2 = 1, osc_3 = 3) | indexed |
| 15 | `osc_N_distortion_type` | 0 | kNumDistortionTypes-1 | 0 | indexed |
| 16 | `osc_N_distortion_amount` | 0 | 1 | 0.5 | linear, %-displayed |
| 17 | `filter_N_on` | 0 | 1 | 0 | indexed |
| 18 | `filter_N_model` | 0 | 7 | 0 | indexed (FilterModel) |
| 19 | `filter_N_cutoff` | 8 | 136 | 60 | semitone (MIDI) scale |
| 20 | `filter_N_resonance` | 0 | 1 | 0.5 | linear, %-displayed |
| 21 | `filter_N_drive` | 0 | 20 | 0 | dB |
| 22 | `filter_N_mix` | 0 | 1 | 1 | linear, %-displayed |
| 23 | `filter_N_keytrack` | -1 | 1 | 0 | linear, %-displayed |
| 24 | `env_N_attack` | 0 | 2.37842 | 0.1495 | quartic, secs (inferred raw^4) |
| 25 | `env_N_decay` | 0 | 2.37842 | 1.0 | quartic, secs |
| 26 | `env_N_sustain` | 0 | 1 | 1 | linear |
| 27 | `env_N_release` | 0 | 2.37842 | 0.5476 | quartic, secs |
| 28 | `lfo_N_frequency` | -7 | 9 | 1 | exponential (Hz inferred, unverified) |
| 29 | `modulation_N_amount` | -1 | 1 | 0 | linear |
| 30 | `volume` | 0 | 7399.44 | 5473.04 | square-root, dB display, min -80 |

Other useful keys: `voice_tune` (-1 to 1, cents), `voice_transpose` (-48 to 48),
`polyphony` (1 to 32), `portamento_time` (-10 to 4, exponential), `reverb_dry_wet` (0 to
1), `delay_dry_wet` (0 to 1), `delay_feedback` (-1 to 1), `chorus_dry_wet` (0 to 1),
`macro_control_N` (0 to 1), `pitch_bend_range` (0 to 48), `oversampling` (0 to 3).

## Uncertain or unverified

- Wavetable JSON structure (`groups`, `components`, `keyframes`, `position`) was not read
  from source. Check a real preset.
- `wave_data` sample count: not confirmed (task said 2048).
- Envelope seconds mapping (quartic): inferred from max values, not from DSP code.
- Cutoff Hz mapping and LFO frequency Hz mapping: inferred, not from DSP code.
- Enum name tables (filter style, oscillator waveform names, modulation source names)
  were not fetched. Only the integer ranges and the FilterModel and Effect enums are
  confirmed.
- Repo is GPL-3.0. Parameter tables are copied from source; any reuse of code must comply
  with that license.
