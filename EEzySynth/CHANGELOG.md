# Changelog - EEzy Synth

Newest first. Updated with every change and release.

## 1.1.2 - 2026-12-13
- **Fix (macOS): silent or frozen presets.** The Basic and PWM built-in wavetables were built with `std::polar` using negative amplitudes. Apple's C++ library returns NaN for that, so on Mac every patch using those tables (for example Sub Bass, Warm Pad and Tine Keys) put out NaN. In 1.1.0 that latched the output (the preset-switch freeze). In 1.1.1 the new safety check muted it. The tables are now computed directly. This was the root cause of the 1.1.0 freeze.
- Quality menu shows "Eco / Std / HQ" so it fits its box with macOS fonts (UI QA).
- Test: every built-in wavetable is finite at every frame and mip level.

## 1.1.1 - 2026-12-13
- **Fix: freeze / no sound after switching presets.** A patch change sets ~150 parameters one by one while the host keeps playing. The audio thread now stays silent during the switch and then resets voices and effects once. Before, a non-finite value could get into the voice envelope and the effect buffers and stay there. The output was then stuck at a constant +1.0 (DC): no sound, voices that never ended, and a flat scope line.
- **Self-heal**: if a non-finite sample ever appears in the voices or the master, the engine resets itself instead of latching it.
- **Fix: factory presets' mod-matrix routings were ignored** (stored under the wrong key). Presets such as Tine Keys (velocity to cutoff) now load their modulation as designed.
- Tests: switching presets while notes are held, switching from a second thread during playback, recovery from an injected NaN, preset mod slots applied.

## 1.1.0 - 2026-12-13
- **Keyboard** now spans the full window width at every size (C1-C8 key width follows the window).
- **Live synced waveform**: the wavetable view follows the real, modulated frame position of the newest note (moves with LFOs, envelopes, MPE), and a new triggered oscilloscope of the actual output is locked to the note's period so it stands still while playing.
- **Sub layer**: sine / triangle / band-limited square / band-limited saw, -1 or -2 octaves, separate level.
- **MPE**: per-note pitch bend (member channels, configurable range, default 48 st), channel pressure and slide (CC74), routed to brightness and wavetable position; also Pressure and Slide mod-matrix sources.
- **Glide**: now works in poly mode too, with Always / Legato modes (mono legato unchanged); glide time is the time to arrive.
- **Pitch FX**: pitch envelope (+/-24 st, adjustable time) and vibrato (depth, rate, fade-in).
- **Tempo sync** (host BPM and PPQ): delay time and both LFOs (4 bars to 1/32, dotted and triplets); synced LFOs lock to the host bar position while playing.
- Matrix is now 2 x 3 with roomier controls; shorter table names; base window size 1400 x 880.
- Tests: pitch envelope, MPE bend, glide, vibrato, synced delay (249 ms at 120 BPM for 1/8), sub waves; automated UI QA (clipping, truncation, overlap, empty space) at 60-200%.

## 1.0.0 - 2026-12-13
- First release: wavetable + sample synth, Vital/SFZ/wavetable import, Match Sound, macro auto-mapping, Smart Randomize, A/B morph, Easy/Expert, 27 presets.
