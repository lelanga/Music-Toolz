# EEzy Stereo

**by lelanga · EEzy Plugins**: a free, original stereo imager for macOS and Windows. Features: 4 band widths with draggable crossovers (phase-aligned Linkwitz-Riley split of Mid and Side), global Width 0-200 %, Stereoize (decorrelated side from the mono sum, mono compatible), Bass Mono, Mono Guard (limits widening so correlation stays positive), Mid and Side gain, goniometer with correlation and width meters, in/out meters, auto gain, Easy and Expert modes, 27 presets. Same design language as [EEzy SAT](../EEzySAT) and [EEzy L](../EEzyL).

![EEzy Stereo, Easy mode](docs/eezy-stereo.png)

| Format | macOS 12+ (Apple Silicon + Intel) | Windows 10/11 (64-bit) |
|---|---|---|
| VST3 | yes | yes |
| AU (Audio FX) | yes | n/a |

## Installation guide

### macOS

1. Download `EEzyStereo-<version>-macOS.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases). Look for the release titled **EEzy Stereo**.
2. Double-click the zip to unpack it.
3. **Right-click** `Install-Mac.command`, choose **Open**, then click **Open** again in the dialog.
   - A plain double-click is blocked because the build isn't notarized by Apple yet.
   - If macOS still refuses, go to **System Settings > Privacy & Security** and click **Open Anyway**.
   - **Don't drag the plug-ins into `/Library/Audio/Plug-Ins` yourself.** macOS blocks downloaded copies there. The installer unblocks the plug-ins and signs them for your Mac.
4. Restart your DAW, or rescan plug-ins.

The plug-ins are installed to `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components`.

### Windows

1. Download `EEzyStereo-<version>-Windows-x64.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases).
2. Right-click the zip, choose **Extract All...**, then click **Extract**.
3. Double-click `Install-Windows.bat`.
   - If SmartScreen shows "Windows protected your PC", click **More info**, then **Run anyway**.
   - Click **Yes** on the administrator prompt.
4. Restart your DAW, or rescan plug-ins.

The plug-in is installed to `C:\Program Files\Common Files\VST3\EEzy Stereo.vst3`.

### Finding EEzy Stereo in your DAW

| DAW | Where to look |
|---|---|
| **Ableton Live** | Settings > Plug-Ins > **Rescan** (Option/Alt-click for a full rescan), then **Plug-Ins > EEzy Plugins > EEzy Stereo**. |
| **FL Studio** | Options > Manage plugins > **Find plugins**, then add EEzy Stereo to a mixer slot. |
| **Logic Pro** | Audio FX slot > **Audio Units > EEzy Plugins > EEzy Stereo**. |
| **Reaper** | Options > Preferences > Plug-ins > VST > **Re-scan**, then FX > EEzy Stereo. |

**Uninstall:** delete `EEzy Stereo.vst3` and `EEzy Stereo.component` from the folders above.

## Tests

Automated harness (19 checks): unity at defaults, Width 0 = mono, Width 200 = +6 dB side with mid untouched, band isolation, Bass Mono attenuation, Stereoize keeps the mono sum, Mono Guard keeps correlation positive, auto gain, Mid gain, all presets finite, state restore, CPU about 0.5 % of one core. CI runs auval and pluginval level 5.

## Licence

GNU AGPL v3. Original code, no third-party presets or artwork.
