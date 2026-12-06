# EEzy Comp

**by lelanga · EEzy Plugins**: a free, original compressor for macOS and Windows, built to get a clean, controlled sound fast. It has 7 styles, mid/side, sidechain, Easy and Expert modes, **Smart Set**, **Smart Release**, **Transient Guard**, auto gain, stereo width and 36 presets. It uses the same design language as [EEzy Q](../EEzyQ) and [EEzy FM](../EEzyFM).

![EEzy Comp, Easy mode](docs/eezy-comp.png)

| Format | macOS 12+ (Apple Silicon + Intel) | Windows 10/11 (64-bit) |
|---|---|---|
| VST3 | yes | yes |
| AU (Audio FX, with sidechain) | yes | n/a (Apple-only format) |

## Installation guide

### macOS

1. Download `EEzyComp-<version>-macOS.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases). Look for the release titled **EEzy Comp**.
2. Double-click the zip to unpack it.
3. **Right-click** `Install-Mac.command`, choose **Open**, then click **Open** again in the dialog.
   - A plain double-click is blocked because the build isn't notarized by Apple yet.
   - If macOS still refuses, go to **System Settings > Privacy & Security** and click **Open Anyway**.
   - **Don't drag the plug-ins into `/Library/Audio/Plug-Ins` yourself.** macOS blocks downloaded copies there. The installer unblocks the plug-ins and signs them for your Mac.
4. Restart your DAW, or rescan plug-ins.

The plug-ins are installed to `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`.

### Windows

1. Download `EEzyComp-<version>-Windows-x64.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases).
2. Right-click the zip, choose **Extract All...**, then click **Extract**.
3. Double-click `Install-Windows.bat`.
   - If SmartScreen shows "Windows protected your PC", click **More info**, then **Run anyway**.
   - Click **Yes** on the administrator prompt.
4. Restart your DAW, or rescan plug-ins.

The plug-in is installed to `C:\Program Files\Common Files\VST3\EEzy Comp.vst3`.

### Finding EEzy Comp in your DAW

| DAW | Where to look |
|---|---|
| **Ableton Live** | Settings > Plug-Ins > **Rescan** (Option/Alt-click for a full rescan), then **Plug-Ins > EEzy Plugins > EEzy Comp**. |
| **FL Studio** | Options > Manage plugins > **Find plugins**, then add EEzy Comp to a mixer slot. |
| **Logic Pro** | Audio FX slot > **Audio Units > EEzy Plugins > EEzy Comp**. |
| **Reaper** | Options > Preferences > Plug-ins > VST > **Re-scan**, then FX > EEzy Comp. |

**Uninstall:** delete `EEzy Comp.vst3` and `EEzy Comp.component` from the folders above.

## Using EEzy Comp

**Fast workflow (Easy mode)**

1. Pick a preset for your source (Drums, Bass, Vocals, Instruments, Mix Bus, Mastering, Creative), or pick a style.
2. Play the track and press **Smart Set**. EEzy Comp listens for 3 seconds and sets the threshold for the right amount of compression for the chosen style (about 4 dB for Clean, 2 dB for Glue, 6 dB for FET, 1.5 dB for Master).
3. Adjust **Mix** for parallel compression and **Width** for the stereo image. **Auto Gain** keeps the level matched, so you hear the compression and not just a volume change.

Switch to **Expert** for every control. Both modes share the same settings, and the plug-in remembers which mode you used. You can also drag the threshold line in the display. Double-click a knob to reset it.

**Styles** (original voicings)

| Style | Character | Good for |
|---|---|---|
| Clean | Transparent feed-forward peak control | Anything, de-essing, precise control |
| Punch | Lets the front of each hit through, with a little bite | Kick, 808, log drum, groove |
| Glue | RMS-style bus compression with a soft knee | Drum bus, mix bus, vocal bus |
| FET | Fast, feedback-style detector with odd harmonics | Vocals, snare, room mics, parallel drums |
| Opto | Slow attack and a two-stage, program-dependent release | Vocals, bass, acoustic guitar |
| Tube | Very soft knee, with even harmonics when driven | Piano, pads, mix warmth |
| Master | Clean and smooth, made for the final mix | Mastering, with lookahead |

**Smart features**

- **Smart Set** learns the level of your audio and sets the threshold to hit the style's target gain reduction.
- **Smart Release** reads the crest factor of the signal. Punchy material releases fast, and sustained material releases slowly, so the sound doesn't pump or distort.
- **Transient Guard** detects attacks and holds back gain reduction on them, so the punch survives heavy compression.
- **Safe Clip** puts a smooth ceiling just under 0 dBFS. It is transparent below -1 dBFS.
- **Mono Bass** makes everything below the set frequency mono, so widening never smears the low end.
- **Delta** lets you hear only what the compressor removes. **SC Listen** lets you hear the filtered sidechain.

**All controls**

- **Compress:** Threshold, Ratio (1:1 to 20:1), Knee (0-24 dB), Attack (0.05-250 ms), Release (5 ms-2.5 s), Range (limits the maximum reduction).
- **Character:** Transient Guard, Drive (style-coloured saturation), Lookahead (off, 1, 2, 5 or 10 ms; it reports latency to the DAW).
- **Stereo / Mid-Side:** Stereo with Link 0-100%, Dual L/R, Mid/Side (separate mid and side detection, with Side Thresh offset), Mid Only, Side Only. Width 0-200%, Mono Bass.
- **Sidechain:** high-pass filter (20 Hz-10 kHz), External sidechain input (for ducking), Listen.
- **Output:** Input gain, Mix (dry/wet), Output, Auto Gain, Safe Clip, Delta.
- **Meters:** input and output peak (L/R), gain reduction, auto gain amount, a scrolling level and gain-reduction history, and a live transfer curve.

**External sidechain:** in Ableton Live, open the plug-in's sidechain section and choose the source track. In Logic, use the Side Chain menu at the top of the plug-in window. Then switch **External** on.

## Performance and tests

These numbers come from the offline test harness: 48 kHz, stereo, x86-64, release build.

| Test | Result |
|---|---|
| CPU, Default / Room Crush (FET + drive) / Master M/S Focus (M/S + 5 ms lookahead) | **0.21% / 0.29% / 0.30% of one CPU core** |
| Memory | A few KB of DSP state, a 10 ms lookahead buffer, and a 1024-point history only fed while the window is open |
| Ratio 1:1 | Bit-exact passthrough |
| 4:1 above -30 dB, -6 dBFS sine | -23.8 dBFS out (theory: -24) |
| Range 6 dB | Reduction capped at 6.0 dB |
| Mid Only / Side Only | The other component stays untouched (0.000 dB change) |
| Dual L/R | A quiet right channel is untouched while the left is compressed |
| Width 0% / Mono Bass 150 Hz | Mono output / 50 Hz side reduced to -28 dB, 2 kHz side kept |
| Auto gain under heavy compression | Output within 0.4 dB of the input loudness |
| External sidechain | Main signal ducked by 21 dB |
| Transient Guard 100% | Hit peaks preserved (+15 dB versus off) |
| Smart Set (Clean, 4:1) | 3.7 dB reduction (target 4 dB) |
| Lookahead 5 ms | 240 samples reported to the host |
| All 36 presets | Finite output, no overs |

## Build from source

Requirements are the same as for [EEzy FM](../EEzyFM/README.md#build-on-macos): CMake 3.22 or later, plus Xcode 15 or later on macOS or Visual Studio 2022 on Windows.

```bash
cd EEzyComp
cmake -B build -G Xcode                       # macOS, universal arm64 + x86_64
cmake --build build --config Release
cmake --build build --config Release --target install_plugins
auval -v aufx Ezcp EEzy                       # validate the AU
```

```powershell
cd EEzyComp
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
# elevated PowerShell:
powershell -ExecutionPolicy Bypass -File scripts\install_windows.ps1 -BuildDir build -Config Release
```

**Releases:** bump `project(EEzyComp VERSION x.y.z)` in `CMakeLists.txt` and push to `main`. The `EEzy Comp` workflow builds both platforms, validates them (auval, plus pluginval at strictness 5) and publishes an `eezycomp-vX.Y.Z` release.

Signing, notarization, SmartScreen and VST2 work the same way as for EEzy FM. See [EEzy FM's README](../EEzyFM/README.md#code-signing-and-distribution).

## License

GNU AGPL v3. See [LICENSE](LICENSE). EEzy Comp is original work. Its styles are original voicings built on standard published compressor designs (log-domain detector, soft-knee gain computer); they are not models of specific hardware or software.
