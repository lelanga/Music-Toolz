# EEzy Q

**by lelanga · EEzy Plugins**: a free, original 8-band parametric EQ for macOS and Windows. It's built for getting a clean sound quickly, with dynamic EQ, mid/side, a live analyzer, auto gain, and **Smart Clean** resonance detection. It uses the same design language as [EEzy FM](../EEzyFM).

![EEzy Q](docs/eezy-q.png)

| Format | macOS 12+ (Apple Silicon + Intel) | Windows 10/11 (64-bit) |
|---|---|---|
| VST3 | yes | yes |
| AU (Audio FX) | yes | n/a (Apple-only format) |

## Installation guide

### macOS

1. Download `EEzyQ-<version>-macOS.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases). Look for the release titled **EEzy Q**.
2. Double-click the zip to unpack it.
3. **Right-click** `Install-Mac.command`, choose **Open**, then click **Open** again in the dialog.
   - A plain double-click is blocked because the build isn't notarized by Apple yet.
   - If macOS still refuses, go to **System Settings > Privacy & Security** and click **Open Anyway**.
   - **Don't drag the plug-ins into `/Library/Audio/Plug-Ins` yourself.** macOS blocks downloaded copies there. The installer unblocks the plug-ins and signs them for your Mac.
4. Restart your DAW, or rescan plug-ins.

The plug-ins are installed to `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`.

### Windows

1. Download `EEzyQ-<version>-Windows-x64.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases).
2. Right-click the zip, choose **Extract All...**, then click **Extract**.
3. Double-click `Install-Windows.bat`.
   - If SmartScreen shows "Windows protected your PC", click **More info**, then **Run anyway**.
   - Click **Yes** on the administrator prompt.
4. Restart your DAW, or rescan plug-ins.

The plug-in is installed to `C:\Program Files\Common Files\VST3\EEzy Q.vst3`.

### Finding EEzy Q in your DAW

| DAW | Where to look |
|---|---|
| **Ableton Live** | Settings > Plug-Ins > **Rescan** (Option/Alt-click for a full rescan), then **Plug-Ins > EEzy Plugins > EEzy Q**. |
| **FL Studio** | Options > Manage plugins > **Find plugins**, then add EEzy Q to a mixer slot. |
| **Logic Pro** | Audio FX slot > **Audio Units > EEzy Plugins > EEzy Q**. |
| **Reaper** | Options > Preferences > Plug-ins > VST > **Re-scan**, then FX > EEzy Q. |

**Uninstall:** delete `EEzy Q.vst3` and `EEzy Q.component` from the folders above.

## Using EEzy Q

| Action | How |
|---|---|
| Add a band | Double-click an empty spot in the display. Below 40 Hz you get a low cut, above 16 kHz a high cut, otherwise a bell. |
| Move a band | Drag its numbered node. Hold Shift to change only the frequency. |
| Change width (Q) | Scroll over a node. |
| Shape, slope, stereo, solo | Right-click a node, or use the band strip at the bottom. |
| Remove a band | Double-click its node. |
| Reset a knob | Double-click it. |

**Features**

- **8 bands**, each with its own shape: Bell, Low/High Shelf, Low/High Cut (6-96 dB/oct), Notch or Band Pass.
- **Per-band stereo placement:** Stereo, Left, Right, Mid or Side. For example, a Side low cut makes the bass mono (see the *Mono Lows* preset).
- **Dynamic EQ on any bell or shelf.** Set **Dyn Thresh** and **Dyn Range** (+/-24 dB). The band only moves while that frequency region is louder than the threshold, so harshness and mud are tamed only when they occur. A ring around the node shows when it's working.
- **Smart Clean:** play your track for a few seconds, then press it. EEzy Q looks for narrow peaks that stand out from the surrounding spectrum (150 Hz-12 kHz) and places up to 4 dynamic cuts on free bands.
- **Analyzer:** Pre, Post or both, with a +4.5 dB/oct tilt so a balanced mix reads roughly flat.
- **Band solo:** listen to just the frequency region of a band, which helps when hunting problems.
- **Auto Gain:** matches the output loudness to the input, so boosts don't fool your ears.
- **9 starter presets:** Clean Slate, Vocal Clarity, Kick Tight, Bass Tidy, Mud Remover, Harshness Tamer, Mono Lows, Mix Air, Telephone.
- Zero latency, mono or stereo, resizable from 60% to 200%.

## Performance and tests

These numbers come from the offline test harness: 48 kHz, stereo, x86-64.

| Test | Result |
|---|---|
| All bands off | Bit-exact passthrough, about 0% CPU |
| 8 bands on: two 96 dB/oct cuts, 4 dynamic bands, M/S, auto gain | **~1% of one CPU core** |
| Memory | ~140 KB of plug-in state, plus a small analyzer buffer only while the window is open |
| Bell 1 kHz +6 dB | +6.00 dB at 1 kHz, +0.07 dB at 100 Hz |
| Low cut 100 Hz, 24 dB/oct | -2.97 dB at 100 Hz, -24.09 dB at 50 Hz |
| Side-only low cut | Mono content untouched, pure side at 60 Hz -41.8 dB |
| Dynamic bell (thr -30, range -12) | Loud tone -12.0 dB, quiet tone 0.0 dB |
| Auto gain on a +12 dB boost | Output matched to the input within 0.1 dB |
| Smart Clean on noise with resonances at 430 Hz and 2.7 kHz | Both found and cut |

CPU stays low because disabled bands cost nothing and filters are recalculated only while a parameter or dynamic band is moving. The analyzer's FFT runs on the UI thread, and only while the window is open.

## Build from source

Requirements are the same as for [EEzy FM](../EEzyFM/README.md#build-on-macos): CMake 3.22 or later, plus Xcode 15 or later on macOS or Visual Studio 2022 on Windows.

```bash
cd EEzyQ
cmake -B build -G Xcode                       # macOS, universal arm64 + x86_64
cmake --build build --config Release
cmake --build build --config Release --target install_plugins
auval -v aufx Ezeq EEzy                       # validate the AU
```

```powershell
cd EEzyQ
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
# elevated PowerShell:
powershell -ExecutionPolicy Bypass -File scripts\install_windows.ps1 -BuildDir build -Config Release
```

**Releases:** bump `project(EEzyQ VERSION x.y.z)` in `CMakeLists.txt` and push to `main`. The `EEzy Q` workflow builds both platforms, validates them (auval, plus pluginval at strictness 5) and publishes an `eezyq-vX.Y.Z` release.

Signing, notarization, SmartScreen and VST2 work the same way as for EEzy FM. See [EEzy FM's README](../EEzyFM/README.md#code-signing-and-distribution).

## License

GNU AGPL v3. See [LICENSE](LICENSE). EEzy Q is original work. Its filters use the standard published bilinear-transform (RBJ cookbook) and Butterworth designs.
