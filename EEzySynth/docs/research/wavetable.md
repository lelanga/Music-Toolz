# Wavetable .wav conventions, band-limited playback, minimal SFZ

Source note: written from prior knowledge, without a live web check. Items marked (unverified) need confirmation against the product docs or sample files before implementation.

## 1. Serum-style wavetable .wav conventions
- Container: plain RIFF/WAVE, mono, PCM 16-bit or IEEE float 32-bit. Frames are concatenated back to back in the `data` chunk.
- Default frame size is 2048 samples (Serum). Frame count is `data_samples / frame_size`, commonly up to 256 frames.
- `clm ` chunk (Serum): text such as `<!>2048 10000000`. Field 1 is frame size. Field 2 is an opaque value (treat as unknown). Parse it only if the chunk is present and the text begins with `<!>`.
- Surge XT: writes its own `uhWT` chunk (frame size and metadata) and reads `clm ` for Serum compatibility (unverified in detail).
- Vital, Bitwig: read Serum-style files. Exact frame-size and frame-count limits differ by product (unverified).
- Autodetect when no chunk is present:
  1. For candidate in [2048, 1024, 512, 256]: if `data_samples % candidate == 0`, use it.
  2. Otherwise treat the file as one single-cycle frame of `data_samples`.
  - Ambiguity: a 4096-sample file fits 2048 and 1024. Prefer 2048 unless the `clm ` chunk says otherwise.
  - Some files have a frame count not divisible by the expected frame size. Reject or pad with a warning.

## 2. Band-limited wavetable playback
- Per frame: take one FFT (size = frame size), then for each mip level keep harmonics up to `Nyquist_level` and IFFT. Store the mip tables as precomputed data.
- Mip levels: one per octave of playback pitch. For N = 2048 that is about 10 levels (2048, 1024, ..., 4 samples). Level for a note at `f0`: `k = ceil(log2(sr / (2 * f0 * maxHarmonic)))`, clamped to the top level. Lower pitches use fewer harmonics, so they use the highest-resolution (most harmonic) level.
- Memory: `frames * levels * N * 4 bytes`. Example: 256 frames * 10 levels * 2048 * 4 = 20 MB float32. Use float32 or 16-bit storage if that is too large.
- Interpolation cost per sample (approximate):
  - Nearest: 1 read.
  - Linear in-frame: 2 reads, 1 multiply-add.
  - 4-point Hermite or cubic: 4 reads, about 6 multiply-adds.
  - Frame (position) crossfade: doubles the reads.
  - Mip crossfade between two octave levels: also doubles the reads. Use it only when pitch changes continuously, to avoid audible level jumps.
- Recommended default: linear interpolation inside the frame, linear crossfade between adjacent frames, and a mip level picked per voice from its current pitch. Use Hermite for the in-frame step when quality matters more than CPU.
- Phase accumulator: double or 32-bit fixed point, so pitch stays accurate over long notes. Wrap at frame size.

## 3. SFZ basics (minimal subset)
- Text format. Headers: `<control>`, `<global>`, `<master>`, `<group>`, `<region>`. Opcodes are `name=value` separated by whitespace. A `sample=` value may contain spaces and runs to end of line.
- Inheritance: control, then global, master, group, region. Later scopes override earlier ones.
- Minimal set worth supporting:
  - Mapping: `sample`, `lokey`, `hikey`, `key` (sets lokey, hikey, and pitch_keycenter), `pitch_keycenter`, `lovel`, `hivel`.
  - Paths: `default_path` (in `<control>`), relative to the .sfz file.
  - Tuning: `tune` (cents), `transpose` (semitones).
  - Looping: `loop_mode` (`no_loop`, `one_shot`, `loop_continuous`, `loop_sustain`), `loop_start`, `loop_end` (sample indices).
  - Amp envelope: `ampeg_attack`, `ampeg_decay`, `ampeg_sustain` (percent, 0-100), `ampeg_release` (seconds).
  - Level: `volume` (dB), `pan` (-100 to 100).
  - Note names accepted, e.g. `c4` (C4 = 60 in SFZ convention).
- Skip for v1: `#include`, `#define`, `<curve>`, `<effect>`, LFOs, round robin (`seq_*`), and `<group>` polyphony opcodes.
- Parsing tip: strip `//` comments, tokenize per line, and handle `<header>` tokens before opcodes on the same line.
