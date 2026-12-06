# EEzy L

**by lelanga · EEzy Plugins**: a free, original mastering limiter for macOS and Windows. It combines a true-peak limiter with a clipper, saturation, Air and Low enhancers, mid/side processing, loudness targets with Auto Loudness and Learn, and full BS.1770 / EBU R128 metering. It uses the same design language as [EEzy Comp](../EEzyComp), [EEzy Q](../EEzyQ) and [EEzy FM](../EEzyFM).

![EEzy L, Easy mode](docs/eezy-l.png)

| Format | macOS 12+ (Apple Silicon + Intel) | Windows 10/11 (64-bit) |
|---|---|---|
| VST3 | yes | yes |
| AU (Audio FX) | yes | n/a (Apple-only format) |

## Installation guide

### macOS

1. Download `EEzyL-<version>-macOS.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases). Look for the release titled **EEzy L**.
2. Double-click the zip to unpack it.
3. **Right-click** `Install-Mac.command`, choose **Open**, then click **Open** again in the dialog.
   - A plain double-click is blocked because the build isn't notarized by Apple yet.
   - If macOS still refuses, go to **System Settings > Privacy & Security** and click **Open Anyway**.
   - **Don't drag the plug-ins into `/Library/Audio/Plug-Ins` yourself.** macOS blocks downloaded copies there. The installer unblocks the plug-ins and signs them for your Mac.
4. Restart your DAW, or rescan plug-ins.

The plug-ins are installed to `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`.

### Windows

1. Download `EEzyL-<version>-Windows-x64.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases).
2. Right-click the zip, choose **Extract All...**, then click **Extract**.
3. Double-click `Install-Windows.bat`.
   - If SmartScreen shows "Windows protected your PC", click **More info**, then **Run anyway**.
   - Click **Yes** on the administrator prompt.
4. Restart your DAW, or rescan plug-ins.

The plug-in is installed to `C:\Program Files\Common Files\VST3\EEzy L.vst3`.

### Finding EEzy L in your DAW

| DAW | Where to look |
|---|---|
| **Ableton Live** | Settings > Plug-Ins > **Rescan** (Option/Alt-click for a full rescan), then **Plug-Ins > EEzy Plugins > EEzy L**. |
| **FL Studio** | Options > Manage plugins > **Find plugins**, then add EEzy L to a mixer slot. |
| **Logic Pro** | Audio FX slot > **Audio Units > EEzy Plugins > EEzy L**. |
| **Reaper** | Options > Preferences > Plug-ins > VST > **Re-scan**, then FX > EEzy L. |

**Uninstall:** delete `EEzy L.vst3` and `EEzy L.component` from the folders above.

## Using EEzy L

**Fast workflow (Easy mode)**

1. Pick a preset for your material (Mastering by genre or platform, Mix Bus, Drums, Bass, Vocals, Instruments, Creative).
2. Choose a **Target** (Spotify -14, Apple Music -16, YouTube, Amazon, Tidal, Deezer, SoundCloud, Club -8, CD, Podcast, EBU R128 -23, ATSC A/85 -24, or Custom).
3. Either press **Learn** and play the loudest part of the song for 10 seconds (it sets **Gain** for the target), or switch on **Auto Loudness** to ride the gain continuously.
4. Season with **Clip**, **Saturation**, **Air**, **Low** and **Width**. Watch the loudness panel: the big integrated number turns green within 1 LU of the target.

Switch to **Expert** for every control. Both modes share the same settings, and the plug-in remembers which mode you used.

**Limiter styles** (original voicings)

| Style | Character |
|---|---|
| Clean | Transparent and low distortion: the all-rounder |
| Punch | Shorter attack that keeps the snap of drums |
| Loud | Fast and dense, for maximum loudness |
| Safe | Longest attack and hold: near-zero distortion, for acoustic and classical |
| Bus | Even release that glues a bus |
| Modern | Loud yet clean, for modern masters |

**Signal flow:** Gain (+ Auto Loudness) > DC filter > Air / Low > Width / Mono Bass > [oversampled: Saturation > Clipper] > true-peak Limiter > Dither > meters.

**Features**

- **True-peak limiting.** Inter-sample peaks are detected at 8x and the ceiling is held in dBTP (BS.1770). Turn True Peak off for sample-peak limiting. Lookahead brickwall with Attack (0.1-5 ms), **Auto Attack** (reads the crest factor: punchy material gets a shorter attack, dense material a longer one), Release (1 ms-1 s) and **Auto Release** (spikes recover fast, sustained reduction slowly, so there's less pumping and distortion), plus Stereo Link.
- **Mid/Side limiting.** **Side Limit** sets how hard the sides are limited relative to the mid: negative values protect the stereo width, positive values tame wide transients. The ceiling still holds.
- **Clipper before the limiter**, with 6 types: Hard, Soft, Smooth, Cubic, Sine and Analog. **Clip** sets how much of the peaks the clipper takes, so the limiter works less. It runs oversampled (2x, 4x or 8x, linear-phase) to stay clean.
- **Saturation**, with 7 types: Tape (soft compression with high-frequency smoothing), Tube (asymmetric, even harmonics), Warm (gentle 2nd and 3rd harmonics), Transformer (saturates only the lows), Transistor (firm odd harmonics), Console (subtle summing colour) and Exciter (harmonics from the highs only). It is oversampled too.
- **Air** (10 kHz shelf) and **Low** (90 Hz shelf, mid channel only so the low end stays mono-safe) are smart: they listen to the mix and only add what is missing. A dark mix gets air and a bright one is left alone; a thin mix gets weight and a bass-heavy one is left alone. Up to +6 dB of Air and +4.5 dB of Low.
- **Loudness targets** with **Auto Loudness** (rides the gain on short-term loudness, rising up to 0.5 dB/s and falling up to 1.5 dB/s, freezing in silence) and **Learn** (sets Gain from 10 seconds of real playback through the limiter).
- **Metering** to ITU-R BS.1770 and EBU R128 / Tech 3341 / 3342: Momentary (400 ms), Short-term (3 s), Integrated (gated at -70 LUFS and -10 LU), Loudness Range (LRA), true-peak maximum (dBTP), PLR, PSR, RMS (AES17), correlation, input loudness, and input, gain reduction and output peak meters. A scrolling display shows output, gain reduction, short-term loudness and the target. **Reset** restarts the integrated measurements.
- **Width** (0-200%) and **Mono Bass** (mono below 20-300 Hz).
- **Level Match:** listen to the limited sound at the input loudness, so you can judge quality and not just volume. It's a monitoring aid; turn it off before you render.
- **Delta:** hear only what the limiter removes.
- **Dither:** 24-bit or 16-bit TPDF, optionally noise-shaped. **DC Filter** removes offset at the input.

## Performance and tests

These numbers come from the offline test harness: 48 kHz, stereo, x86-64, release build.

| Test | Result |
|---|---|
| CPU: default (true peak, 4x oversampling idle) / typical master (clip + tape + Air/Low + Auto Loudness) / worst case (8x, clip, saturation, M/S, auto attack, dither) | **0.9% / 2.1% / 2.9% of one CPU core** |
| Latency | 7.9 ms (5 ms window + true-peak detector + oversampling), reported to the DAW and constant whether the colour stage is on or off |
| K-weighting filter | Matches the BS.1770 coefficient table (error < 1e-6) |
| 997 Hz sine at -20 dBFS, stereo | Momentary, short-term and integrated all -20.0 LUFS |
| Gating (20 s at -36, then 60 s at -23 LUFS) | Integrated -23.02 LUFS |
| LRA (-20 then -30 LUFS, EBU 3342 style) | 10.0 LU |
| True-peak meter, fs/4 sine at 45 degrees (samples at -3 dB) | +0.13 dBTP (theory: 0) |
| Sample-peak ceiling under +18 dB of drive | Max sample exactly -1.00 dBFS |
| True-peak ceiling -1 dBTP under +15 dB of drive | -1.10 dBTP (independent 16x reference and BS.1770 meter) |
| Below the ceiling | Bit-exact passthrough |
| Clipper, all 6 types | Bounded, output stays at or below the ceiling |
| Saturation THD on a -6 dBFS tone, drive 80% | Tape 10%, Tube 12%, Warm 8%, Transformer 3%, Transistor 15%, Console 1%, Exciter 10% (3 kHz) |
| Air on a dark mix / a bright mix | +4.3 dB / +0.0 dB above 9 kHz |
| Low on a thin mix / a bass-heavy mix | +2.3 dB / +0.1 dB below 120 Hz |
| Auto Loudness to -14 LUFS | -14.2 LUFS short-term |
| Learn to -14 LUFS | -14.0 LUFS integrated |
| Level Match | Monitored output within 0.01 LU of the input |
| All 37 presets | Finite output, never above their ceiling |

## Build from source

Requirements are the same as for [EEzy FM](../EEzyFM/README.md#build-on-macos): CMake 3.22 or later, plus Xcode 15 or later on macOS or Visual Studio 2022 on Windows.

```bash
cd EEzyL
cmake -B build -G Xcode                       # macOS, universal arm64 + x86_64
cmake --build build --config Release
cmake --build build --config Release --target install_plugins
auval -v aufx Ezlm EEzy                       # validate the AU
```

```powershell
cd EEzyL
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
# elevated PowerShell:
powershell -ExecutionPolicy Bypass -File scripts\install_windows.ps1 -BuildDir build -Config Release
```

**Releases:** bump `project(EEzyL VERSION x.y.z)` in `CMakeLists.txt` and push to `main`. The `EEzy L` workflow builds both platforms, validates them (auval, plus pluginval at strictness 5) and publishes an `eezyl-vX.Y.Z` release.

Signing, notarization, SmartScreen and VST2 work the same way as for EEzy FM. See [EEzy FM's README](../EEzyFM/README.md#code-signing-and-distribution).

## License

GNU AGPL v3. See [LICENSE](LICENSE). EEzy L is original work. Its limiter, clipper and saturation are original designs built on standard published techniques (sliding-window lookahead, windowed-sinc true-peak interpolation, ITU-R BS.1770 K-weighting). They are not models of other products.
