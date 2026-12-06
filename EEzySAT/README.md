# EEzy SAT

**by lelanga · EEzy Plugins**: a free, original multiband saturation for macOS and Windows. Eight crossover bands, each with its own saturation type, drive and mix. Types: Clean, Warm, Tape, Tube, Transistor, Diode. Features: 8-band phase-aligned split (Linkwitz-Riley), Tilt, global type override, Mid/Side (Stereo, Mid only, Side only), stereo Width and Bass Mono, 2x/4x oversampling, Mix, Delta, auto gain, in/out meters, Easy and Expert modes, 25 presets. Same design language as [EEzy L](../EEzyL) and [EEzy Comp](../EEzyComp).

![EEzy SAT, Easy mode](docs/eezy-sat.png)

| Format | macOS 12+ (Apple Silicon + Intel) | Windows 10/11 (64-bit) |
|---|---|---|
| VST3 | yes | yes |
| AU (Audio FX) | yes | n/a |

## Installation guide

### macOS

1. Download `EEzySAT-<version>-macOS.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases). Look for the release titled **EEzy SAT**.
2. Double-click the zip to unpack it.
3. **Right-click** `Install-Mac.command`, choose **Open**, then click **Open** again in the dialog.
   - A plain double-click is blocked because the build isn't notarized by Apple yet.
   - If macOS still refuses, go to **System Settings > Privacy & Security** and click **Open Anyway**.
   - **Don't drag the plug-ins into `/Library/Audio/Plug-Ins` yourself.** macOS blocks downloaded copies there. The installer unblocks the plug-ins and signs them for your Mac.
4. Restart your DAW, or rescan plug-ins.

The plug-ins are installed to `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`.

### Windows

1. Download `EEzySAT-<version>-Windows-x64.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases).
2. Right-click the zip, choose **Extract All...**, then click **Extract**.
3. Double-click `Install-Windows.bat`.
   - If SmartScreen shows "Windows protected your PC", click **More info**, then **Run anyway**.
   - Click **Yes** on the administrator prompt.
4. Restart your DAW, or rescan plug-ins.

The plug-in is installed to `C:\Program Files\Common Files\VST3\EEzy SAT.vst3`.

### Finding EEzy SAT in your DAW

| DAW | Where to look |
|---|---|
| **Ableton Live** | Settings > Plug-Ins > **Rescan** (Option/Alt-click for a full rescan), then **Plug-Ins > EEzy Plugins > EEzy SAT**. |
| **FL Studio** | Options > Manage plugins > **Find plugins**, then add EEzy SAT to a mixer slot. |
| **Logic Pro** | Audio FX slot > **Audio Units > EEzy Plugins > EEzy SAT**. |
| **Reaper** | Options > Preferences > Plug-ins > VST > **Re-scan**, then FX > EEzy SAT. |

**Uninstall:** delete `EEzy SAT.vst3` and `EEzy SAT.component` from the folders above.

## Tests

Automated harness: band sum flat (<0.2 dB), Mix 0 = delayed dry, oversampler latency, band isolation, per-type THD, Tilt, M/S, Width, Bass Mono, auto gain, state restore, all presets finite, CPU ~1.5% (OS off) to ~6% (4x). CI runs auval and pluginval level 5.

## Licence

GNU AGPL v3. Original code, no third-party presets or artwork.
