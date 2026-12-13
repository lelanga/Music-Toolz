# EEzy Kick

Kick-drum synth **and** kick enhancer by lelanga (EEzy Plugins). One instrument that synthesises a kick from sub, click, body and sample layers, and can also process audio (your own kick sample or the audio on its input). Original design and original sounds: every sample is synthesised by `tools/gen_kicks.py`, nothing is taken from other products.

![EEzy Kick](docs/eezy-kick.png)

- Formats: macOS AU + VST3 (Apple Silicon and Intel), Windows VST3 (x64). Plug-in type: instrument (`aumu`, code `Ezkk`).
- 35 factory kicks: House, Techno, Trap, Drum & Bass, Hard, Afro, Pop & EDM (5 each), all built on the small embedded sample bank (173 KB).
- Load your own kick (drop a .wav/.aif/.flac on the window or press **Load Kick...**). It is stored inside your project.
- Very light: about **0.26 %** of one core for a typical kick pattern, **0.56 %** with every stage on at 8 hits per second, 0.03 % when silent (48 kHz stereo, cloud x86 core, no SIMD tuning). Dozens of instances are fine.

## Installation guide
**macOS:** unzip the release, double-click `Install-Mac.command` (installs to `~/Library/Audio/Plug-Ins`, removes quarantine, signs ad-hoc, refreshes the AU cache). Restart the DAW.
**Windows:** unzip, run `Install-Windows.bat` (copies the VST3 to `C:\Program Files\Common Files\VST3`).
**Build from source:** `cmake -B build && cmake --build build --config Release --target install_plugins` (JUCE 8 is fetched automatically, or pass `-DJUCE_PATH=...`).
Find it as *EEzy Plugins > EEzy Kick* (Ableton: Plug-Ins; Logic: Instrument slot; FL Studio: Manage plugins). In hosts that allow instrument audio input (Reaper, Cubase, FL, sidechain input in Live) enable the input to use it as an enhancer.

## How it sounds
Layers, all mixed before the shared tone section:
- **Sub**: sine with an exponential pitch drop (Punch Pitch to Sub Pitch over Drop ms), Decay (time to -40 dB), Curve, and Warmth (3rd harmonic so it speaks on small speakers).
- **Click**: band-passed noise (tone and decay adjustable), decorrelated left/right for a wide, short transient.
- **Body**: mid thump plus low-passed noise, decays faster than the sub.
- **Sample**: a factory or user kick, played with cubic interpolation.
Then: transient shaper (Attack/Sustain), saturation (Warm/Tube/Tape), smooth clipper, EQ (low cut, sub shelf, mud bell, air shelf), width, auto gain, output, and a safe output limiter that never lets a peak pass 0 dBFS.

## Smart features
- **Auto-Tune sample**: the sample's fundamental is detected on load; it is re-pitched so its body sits exactly on the synth Sub Pitch (and follows key/MIDI).
- **Phase Align**: measures polarity and sub-millisecond timing between the synth sub and the low end of the sample and flips/delays one of them so the two always add instead of cancelling. Updates automatically when you change pitch, drop, sample or key.
- **Sub Swap**: removes the sample's own low end above-the-chosen-frequency crossover so a clean synth sub replaces a weak or muddy one without double bass.
- **Key Mode**: Free, Follow MIDI (note +12 = one octave up) or **Snap to Key** (Root and Scale: chromatic, major, minor, minor pentatonic). **Tune to Key** snaps the sub to the nearest scale note and shows the note name.
- **Tempo Fit**: caps the tail at a beat fraction of the host tempo so the kick never smears into the next hit.
- **Velocity + Humanize**: velocity controls level and click; Humanize adds tiny pitch and decay variation (about 20 cents at 100 %) so loops don't machine-gun.
- **Auto Gain**: matches the level after drive/clip/EQ to the level before them (1.5 s average, clamped to 12 dB, smoothed) so you can compare fairly.
- **Audio-In Enhancer**: with an audio input, the plug-in processes your track (transient shaper, saturation, clip, EQ, width) and, with Trigger = Audio, **reinforces** every detected hit with the synth sub/click/body. Mute the input (Input = -60 dB) to keep only the synth layer: perfect for replacing weak kicks.
- **Mono Bass**: side signal below 150 Hz is folded to the centre so the sub stays solid on any system. Width 0-200 %.
- **I/O meters**: peak in/out with dB read-outs, and a live waveform preview of the exact kick being synthesised (same DSP, not a drawing).
- **Easy mode**: 12 controls, big knobs. **Expert**: everything. The mode is saved in the project.

## Presets
Genres: House, Techno, Trap, Drum & Bass, Hard, Afro, Pop & EDM, five kicks each. Presets are generated from `tools/gen_kicks.py` (also the origin of the sample bank): edit the recipe table and run it to regenerate `Source/KickBank.h` and `Source/KickPresets.h`.

## Research notes
Surveyed Sonic Academy KICK 3 (5 layers, import and analyze, clip/tube/tape effects, EQ, trigger mode), The Him DSP Kick Ninja (morphing oscillator, drawable envelopes, 3 sample layers, pitch tracking, tuning line), D16 PunchBox (kick synth with sub/click/body engines and a drive, EQ, compressor chain). Their gaps that EEzy Kick answers: one macro per parameter and little key/velocity modulation (here: key/scale snap, follow MIDI, velocity, humanize), manual phase work between layers (automatic), no tempo-aware length (Tempo Fit), no easy mode, heavy CPU.

## Tests
`tests/KickTest.cpp` (JUCE console harness, `xvfb-run` for screenshots): 35 presets render finite audio below 0 dBFS; neutral settings null bit-exact; width/mono-bass/low-cut; key snap, auto-tune, phase align (polarity and 1 ms offset), pitch detector, Tempo Fit, Follow MIDI octave, transient shaper, Auto Gain, audio trigger; user-sample save/restore; CPU benchmark; editor screenshots. CI also runs `auval -v aumu Ezkk EEzy` and pluginval level 5 on macOS and Windows.

## License
AGPL v3.
