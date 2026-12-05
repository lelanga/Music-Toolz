# EEzy FM factory presets

Generated from `tools/gen_presets.py` (the single source of truth). Edit the table there and re-run it to
change presets. Op columns read `ratio / level / A-D-S-R`; fine-tune is shown only when non-zero.
Unlisted globals use defaults: Poly, 8 voices, LP filter open (20 kHz), saturation/chorus/delay/reverb off, -6 dB out.

## Bass

| # | Preset | Algo | FB | Op1 | Op2 | Op3 | Op4 | Globals | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 1 | **Rubber Floor** | 1 | 0.3 | 1 / 1 / 0.001-0.6-0.5-0.08 | 1 / 0.55 / 0.001-0.25-0.2-0.08 | 2 / 0.3 / 0.001-0.15-0-0.05 | 1 / 0.2 / 0.001-0.1-0-0.05 | Mode Mono, Glide s 0.04, Cutoff Hz 6000, Gain dB -1 | Round, punchy mono bass; Op2 decay sets the 'bounce'. |
| 2 | **Sub Piston** | 6 | 0 | 0.5 / 1 / 0.001-1-0.9-0.1 | 1 / 0.35 / 0.001-0.2-0.1-0.1 | 1 / 0.6 / 0.001-0.5-0.4-0.1 | 3 / 0.25 / 0.001-0.08-0-0.05 | Mode Legato, Glide s 0.08, Cutoff Hz 5000, Gain dB -1 | Sub-octave carrier plus a short, bright top pair. |
| 3 | **Gravel Pluck** | 3 | 0.5 | 1 / 1 / 0.001-0.35-0-0.1 | 7 / 0.2 / 0.001-0.05-0-0.05 | 1 / 0.45 / 0.001-0.2-0.1-0.1 | 1 / 0.3 / 0.001-0.15-0-0.1 | Mode Mono, Cutoff Hz 8000, Gain dB -1, Sat drive dB 12, Sat mix 0.5 | Fast, gritty pluck; high Op2 ratio adds the 'gravel' transient. |
| 4 | **Neon Saw Bass** | 8 | 0.85 | 0.5 / 0.6 / 0.001-1-0.8-0.1 | off | off | 1 / 0.8 / 0.001-1-0.8-0.1 | Mode Mono, Glide s 0.05, Cutoff Hz 2500, Reso 0.4, Gain dB 4, Sat drive dB 9, Sat mix 0.6 | Op4 at high feedback produces a saw-like wave; filtered with resonance. |
| 5 | **Wooden Thump** | 2 | 0 | 1 / 1 / 0.001-0.35-0-0.1 | 0.5 / 0.45 / 0.001-0.2-0-0.1 | 3.5 / 0.3 / 0.001-0.03-0-0.03 | 1 / 0.4 / 0.001-0.06-0-0.05 | Mode Mono, Cutoff Hz 4000, Gain dB -1 | Short body-heavy bass; Op3's 3.5 ratio gives a woody knock. |
| 6 | **Dark Matter** | 1 | 0.2 | 1 / 1 / 0.002-1.5-0.8-0.15 | 1 / 0.4 / 0.002-0.8-0.3-0.15 | 1 / 0.3 / 0.002-0.6-0.2-0.15 | 1 / 0.2 / 0.002-0.5-0.1-0.15 | Mode Mono, Cutoff Hz 900, Reso 0.3 | Deep stacked bass, low cutoff, slow-ish modulator decay. |
| 7 | **Elastic Reese** | 6 | 0.25 | 1 / 1 / 0.005-2-0.9-0.2 | 1 / 0.3 / 0.005-2-0.8-0.2 | 1 / 1 / 0.005-2-0.9-0.2 (+12 ct) | 1 / 0.3 / 0.005-2-0.8-0.2 (-9 ct) | Mode Legato, Glide s 0.06, Cutoff Hz 1800, Reso 0.2, Gain dB -2, Chorus Hz 0.4, Chorus depth 0.3, Chorus mix 0.4 | Two detuned FM pairs beating against each other. |
| 8 | **Glass Sub** | 4 | 0 | 0.5 / 1 / 0.002-1.2-0.85-0.15 | 1.5 / 0.15 / 0.002-0.4-0.1-0.1 | 2.5 / 0.1 / 0.002-0.3-0-0.1 | 1 / 0.2 / 0.002-0.5-0.2-0.1 | Mode Mono, Cutoff Hz 7000, Gain dB -2 | Clean sub with faint inharmonic shimmer from the diamond. |

## Lead

| # | Preset | Algo | FB | Op1 | Op2 | Op3 | Op4 | Globals | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 9 | **Solar Flare** | 1 | 0.6 | 1 / 1 / 0.003-1-0.9-0.2 | 2 / 0.5 / 0.003-0.5-0.6-0.2 | 1 / 0.4 / 0.003-0.4-0.5-0.2 | 3 / 0.3 / 0.003-0.3-0.5-0.2 | Mode Mono, Glide s 0.06, Dly mix 0.2, Dly s 0.375, Rev mix 0.12, Sat drive dB 6, Sat mix 0.35 | Bright, aggressive mono lead with delay throw. |
| 10 | **Brass Tangent** | 3 | 0.4 | 1 / 1 / 0.04-0.8-0.8-0.2 | 1 / 0.6 / 0.06-0.5-0.7-0.2 | 1 / 0.3 / 0.05-0.5-0.5-0.2 | 1 / 0.3 / 0.05-0.4-0.5-0.2 | Rev mix 0.15 | Brass-like swell: modulator attack slower than carrier. |
| 11 | **Chrome Whistle** | 5 | 0 | 2 / 0.5 / 0.01-1-0.8-0.3 | 1 / 1 / 0.005-1-0.8-0.3 | 2 / 0.35 / 0.005-0.6-0.6-0.3 | 4 / 0.15 / 0.005-0.4-0.3-0.3 | Mode Legato, Glide s 0.05, Rev mix 0.2, Dly mix 0.15 | Airy sine on Op1 layered with a stacked bright voice. |
| 12 | **Wire Lead** | 7 | 0.5 | 1 / 1 / 0.003-1-0.9-0.2 | 2 / 0.6 / 0.003-1-0.9-0.2 (+7 ct) | 3 / 0.4 / 0.003-1-0.9-0.2 (-7 ct) | 1 / 0.45 / 0.003-0.8-0.7-0.2 | Cutoff Hz 9000, Dly mix 0.12 | One modulator drives three detuned carriers for width. |
| 13 | **Overdrive Ribbon** | 1 | 0.9 | 1 / 1 / 0.003-1-0.9-0.2 | 1 / 0.8 / 0.003-1-0.8-0.2 | 1 / 0.7 / 0.003-1-0.8-0.2 | 1 / 0.6 / 0.003-1-0.8-0.2 | Mode Legato, Glide s 0.12, Cutoff Hz 4500, Reso 0.2, Gain dB -2, Sat drive dB 10, Sat mix 0.7 | Heavy stack with max feedback, tamed by the filter. |
| 14 | **Hollow Reed** | 6 | 0 | 1 / 1 / 0.05-1-0.9-0.25 | 1 / 0.15 / 0.05-1-0.8-0.25 | 2 / 0.4 / 0.08-1-0.8-0.25 | 4 / 0.08 / 0.05-1-0.6-0.25 | Dly mix 0.15, Rev mix 0.2 | Soft, breathy lead; slow Op3 attack adds the blow. |
| 15 | **Sync Chaser** | 2 | 0.3 | 1 / 1 / 0.002-1-0.9-0.15 | 1 / 0.6 / 0.002-1-0.8-0.15 | 2.5 / 0.4 / 0.002-0.6-0.5-0.15 | 5 / 0.2 / 0.002-0.4-0.3-0.15 | Mode Mono, Glide s 0.03 | Hard, sync-like tone from high-ratio Op3/Op4 into Op2. |
| 16 | **Pure Glide** | 6 | 0 | 1 / 1 / 0.01-1-1-0.3 | 1 / 0.2 / 0.01-1-0.8-0.3 | 2 / 0.2 / 0.01-1-0.9-0.3 | 1 / 0.1 / 0.01-1-0.8-0.3 | Mode Mono, Glide s 0.15, Rev mix 0.2, Dly mix 0.2 | Near-sine portamento lead for melodies. |

## Pad

| # | Preset | Algo | FB | Op1 | Op2 | Op3 | Op4 | Globals | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 17 | **Aurora Wash** | 6 | 0 | 1 / 1 / 1.2-3-0.9-2.5 | 2 / 0.25 / 1.5-3-0.8-2.5 | 1 / 0.8 / 1.2-3-0.9-2.5 (+8 ct) | 3 / 0.2 / 1.5-3-0.7-2.5 (-6 ct) | Rev mix 0.45, Rev size 0.85, Dly mix 0.2, Dly s 0.5, Gain dB -2, Chorus Hz 0.3, Chorus depth 0.6, Chorus mix 0.6 | Slow, detuned two-pair pad with long reverb. |
| 18 | **Velvet Cloud** | 7 | 0 | 0.5 / 0.7 / 0.9-3-0.9-2 | 1 / 1 / 0.9-3-0.9-2 | 2 / 0.5 / 0.9-3-0.9-2 (+5 ct) | 1 / 0.25 / 2-3-0.8-2 | Rev mix 0.4, Rev size 0.8, Cutoff Hz 6000, Gain dB -2, Chorus Hz 0.25, Chorus depth 0.5, Chorus mix 0.5 | One slow modulator brushing three carriers. |
| 19 | **Glacier Choir** | 4 | 0.3 | 1 / 1 / 0.9-3-0.9-2 | 2 / 0.3 / 1.2-3-0.8-2 | 3 / 0.2 / 1.2-3-0.7-2 | 1 / 0.2 / 1.5-3-0.8-2 | Cutoff Hz 3500, Rev mix 0.4, Rev size 0.9 | Vowel-ish diamond with gentle feedback. |
| 20 | **Tidal Drift** | 5 | 0 | 0.5 / 0.6 / 1-3-0.9-2 | 1 / 1 / 0.8-3-0.9-2 | 1 / 0.4 / 2-3-0.9-2 (+7 ct) | 2 / 0.2 / 1.5-3-0.7-2 | Rev mix 0.35, Dly mix 0.15, Dly s 0.6 | Sub sine plus an evolving stack (Op3 swells over 2 s). |
| 21 | **Dust Halo** | 8 | 0 | 1 / 0.8 / 1-3-0.9-2 | 2 / 0.4 / 1.2-3-0.9-2 (+3 ct) | 3 / 0.25 / 1.4-3-0.9-2 (-4 ct) | 4 / 0.15 / 1.6-3-0.9-2 (+2 ct) | Cutoff Hz 5000, Rev mix 0.4, Gain dB 2 | Additive organ-pad, each partial slightly detuned. |
| 22 | **Neon Fog** | 3 | 0.15 | 1 / 1 / 1-3-0.9-2.5 | 1.5 / 0.2 / 1.2-3-0.7-2.5 | 1 / 0.3 / 1.2-3-0.8-2.5 | 2 / 0.2 / 1.5-3-0.6-2.5 | Cutoff Hz 4000, Reso 0.25, Rev mix 0.5, Rev size 0.9 | Inharmonic 1.5 ratio gives a hazy, metallic pad. |
| 23 | **Orbital Strings** | 6 | 0.2 | 1 / 1 / 0.4-2-0.9-1.2 | 1 / 0.45 / 0.3-2-0.6-1.2 | 1 / 1 / 0.4-2-0.9-1.2 (+10 ct) | 1 / 0.45 / 0.3-2-0.6-1.2 (-3 ct) | Cutoff Hz 5500, Rev mix 0.35, Chorus Hz 0.6, Chorus depth 0.5, Chorus mix 0.7 | String-ensemble-style pad from feedback-saw modulators. |
| 24 | **Low Lantern** | 1 | 0 | 1 / 1 / 1.5-3-0.9-3 | 1 / 0.35 / 1.5-3-0.8-3 | 2 / 0.2 / 2-3-0.7-3 | 1 / 0.15 / 2-3-0.6-3 | Cutoff Hz 1200, Reso 0.15, Rev mix 0.45, Rev size 0.85 | Dark, warm pad for underscoring. |

## Keys

| # | Preset | Algo | FB | Op1 | Op2 | Op3 | Op4 | Globals | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 25 | **Tine Piano** | 6 | 0 | 1 / 1 / 0.001-2.5-0-0.4 | 1 / 0.3 / 0.001-1.2-0-0.4 | 1 / 0.4 / 0.001-2-0-0.4 | 14 / 0.25 / 0.001-0.08-0-0.1 | Rev mix 0.15, Chorus Hz 0.5, Chorus depth 0.35, Chorus mix 0.5 | Electric-piano feel: Op4 at ratio 14 gives the tine click. |
| 26 | **Glass Bell Keys** | 6 | 0 | 1 / 1 / 0.001-3-0-1 | 3.5 / 0.3 / 0.001-1.5-0-1 | 1 / 0.6 / 0.001-2.5-0-1 | 1.41 / 0.3 / 0.001-1.2-0-1 | Rev mix 0.3, Dly mix 0.1 | Bell-tone keys from non-integer ratios. |
| 27 | **Crystal Mallet** | 3 | 0 | 1 / 1 / 0.001-1-0-0.4 | 4 / 0.35 / 0.001-0.3-0-0.2 | 7 / 0.2 / 0.001-0.1-0-0.1 | 1 / 0.2 / 0.001-0.2-0-0.1 | Rev mix 0.2 | Hard mallet with fast-decaying bright partials. |
| 28 | **Funk Strike** | 1 | 0.4 | 1 / 1 / 0.001-0.5-0.2-0.1 | 3 / 0.5 / 0.001-0.2-0.1-0.1 | 1 / 0.3 / 0.001-0.2-0-0.1 | 2 / 0.2 / 0.001-0.1-0-0.1 | Cutoff Hz 7000, Reso 0.3, Sat drive dB 8, Sat mix 0.4 | Snappy, percussive keyboard for comping. |
| 29 | **Drawbar Lite** | 8 | 0 | 0.5 / 0.6 / 0.003-1-1-0.05 | 1 / 0.8 / 0.003-1-1-0.05 | 2 / 0.5 / 0.003-1-1-0.05 | 3 / 0.35 / 0.003-1-1-0.05 | Rev mix 0.2, Chorus Hz 4.5, Chorus depth 0.2, Chorus mix 0.4 | Additive organ: four sine partials at full sustain. |
| 30 | **Music Box Dream** | 6 | 0 | 2 / 1 / 0.001-1.8-0-0.8 | 7 / 0.2 / 0.001-0.4-0-0.3 | 4 / 0.5 / 0.001-1.2-0-0.8 | 11 / 0.15 / 0.001-0.2-0-0.2 | Rev mix 0.35, Rev size 0.7 | Tiny, high-pitched comb-like plucks with reverb. |
| 31 | **Harp Shimmer** | 5 | 0 | 1 / 0.6 / 0.001-2-0-0.8 | 1 / 1 / 0.001-1.5-0-0.8 | 2 / 0.3 / 0.001-0.5-0-0.5 | 3 / 0.15 / 0.001-0.2-0-0.3 | Rev mix 0.3, Dly mix 0.1 | Plucked string-ish tone with a pure sine body. |
| 32 | **Vibe Bar** | 6 | 0 | 1 / 1 / 0.001-3-0-1 | 4 / 0.2 / 0.001-0.5-0-0.5 | 4 / 0.3 / 0.001-1-0-0.8 | 1 / 0.1 / 0.001-0.5-0-0.5 | Rev mix 0.25, Dly mix 0.12, Dly s 0.3 | Soft metallic bar; long carrier decay. |

## Percussion

| # | Preset | Algo | FB | Op1 | Op2 | Op3 | Op4 | Globals | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 33 | **Kick Core** | 1 | 0.5 | 0.5 / 1 / 0.001-0.3-0-0.1 | 1 / 0.6 / 0.001-0.02-0-0.02 | off | 3 / 0.3 / 0.001-0.01-0-0.01 | Cutoff Hz 3000 | Low thump with a short FM click; play around C1-C2. |
| 34 | **Metal Tick** | 2 | 0.7 | 1 / 1 / 0.001-0.08-0-0.08 | 3.7 / 0.6 / 0.001-0.05-0-0.05 | 5.2 / 0.5 / 0.001-0.04-0-0.04 | 11.3 / 0.4 / 0.001-0.03-0-0.03 | Filter HP, Cutoff Hz 4000 | Hi-hat-like: dense inharmonic stack, high-passed. |
| 35 | **Clank Plate** | 4 | 0 | 1 / 1 / 0.001-0.4-0-0.4 | 2.73 / 0.4 / 0.001-0.3-0-0.3 | 4.1 / 0.35 / 0.001-0.25-0-0.25 | 6.6 / 0.3 / 0.001-0.2-0-0.2 | Rev mix 0.2 | Struck metal plate; diamond of odd ratios. |
| 36 | **Log Drum** | 6 | 0 | 1 / 1 / 0.001-0.25-0-0.2 | 2 / 0.35 / 0.001-0.05-0-0.05 | 1.5 / 0.5 / 0.001-0.15-0-0.1 | 3 / 0.2 / 0.001-0.03-0-0.03 | Rev mix 0.12 | Hollow wooden tone, two short pairs. |
| 37 | **Snap Rim** | 1 | 1 | 1 / 1 / 0.001-0.1-0-0.08 | 1.5 / 0.5 / 0.001-0.05-0-0.05 | 2.3 / 0.5 / 0.001-0.04-0-0.04 | 1 / 0.7 / 0.001-0.05-0-0.05 | Filter BP, Cutoff Hz 2500, Reso 0.2, Gain dB 0 | Noisy rim click from maximum feedback. |
| 38 | **Steel Pan Hit** | 3 | 0 | 1 / 1 / 0.001-0.8-0-0.5 | 2 / 0.3 / 0.001-0.2-0-0.2 | 3 / 0.25 / 0.001-0.3-0-0.3 | 1 / 0.2 / 0.001-0.2-0-0.2 | Rev mix 0.2 | Tuned steel-drum-like ring. |
| 39 | **Tom Drop** | 1 | 0 | 0.5 / 1 / 0.001-0.5-0-0.3 | 1.5 / 0.3 / 0.001-0.05-0-0.05 | off | off | Rev mix 0.15, Cutoff Hz 5000 | Deep tom-like body with a short attack transient. |
| 40 | **Zap Blip** | 1 | 0.3 | 1 / 1 / 0.001-0.15-0-0.1 | 8 / 0.7 / 0.001-0.06-0-0.06 | 0.5 / 0.4 / 0.001-0.1-0-0.1 | off | Dly mix 0.3, Dly s 0.19, Dly FB 0.45 | Short sci-fi blip with ping-pong echoes. |
