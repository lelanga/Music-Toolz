# Changelog - EEzy Synth

Newest first. Updated with every change and release.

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
