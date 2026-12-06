# EEzy FM

**by lelanga · EEzy Plugins**: a free, original 4-operator FM synthesizer for macOS and Windows, with MPE support, built-in effects and a light CPU footprint.

![EEzy FM](docs/eezy-fm.png)

| Format | macOS 12+ (Apple Silicon + Intel) | Windows 10/11 (64-bit) |
|---|---|---|
| VST3 | yes | yes |
| AU | yes | n/a (Apple-only format) |
| Standalone app | build from source | build from source |

## Installation guide

### macOS

1. Download `EEzyFM-<version>-macOS.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases). Look for the release titled **EEzy FM**.
2. Double-click the zip to unpack it. You get a folder with `EEzy FM.vst3`, `EEzy FM.component`, `Install-Mac.command` and `INSTALL.txt`.
3. **Right-click** `Install-Mac.command`, choose **Open**, then click **Open** again in the dialog.
   - A plain double-click is blocked because the build isn't notarized by Apple yet. Right-click > Open is the standard way to allow it once.
   - If macOS still refuses, go to **System Settings > Privacy & Security**, scroll down, and click **Open Anyway** next to the message about `Install-Mac.command`.
4. A Terminal window shows `Installed ...` for each plug-in. You can close it.
5. Restart your DAW, or rescan plug-ins.

The installer copies the VST3 to `~/Library/Audio/Plug-Ins/VST3` and the AU to `~/Library/Audio/Plug-Ins/Components`. It also clears the download quarantine and signs the plug-ins for your Mac, so they load without warnings.

<details><summary>Manual install (without the script)</summary>

```bash
cd ~/Downloads/EEzyFM-*-macOS
cp -R "EEzy FM.vst3" ~/Library/Audio/Plug-Ins/VST3/
cp -R "EEzy FM.component" ~/Library/Audio/Plug-Ins/Components/
xattr -cr ~/Library/Audio/Plug-Ins/VST3/"EEzy FM.vst3" ~/Library/Audio/Plug-Ins/Components/"EEzy FM.component"
codesign --force --deep --sign - ~/Library/Audio/Plug-Ins/VST3/"EEzy FM.vst3" ~/Library/Audio/Plug-Ins/Components/"EEzy FM.component"
killall -9 AudioComponentRegistrar
```
</details>

### Windows

1. Download `EEzyFM-<version>-Windows-x64.zip` from the [Releases page](https://github.com/lelanga/Music-Toolz/releases). Look for the release titled **EEzy FM**.
2. Right-click the zip, choose **Extract All...**, then click **Extract**. Don't run anything from inside the zip.
3. Double-click `Install-Windows.bat`.
   - If SmartScreen shows "Windows protected your PC", click **More info**, then **Run anyway**. It appears because the build isn't code-signed yet.
   - Click **Yes** on the administrator (UAC) prompt. Installing into Program Files needs administrator rights.
4. The window shows `Installed C:\Program Files\Common Files\VST3\EEzy FM.vst3`. Press Enter to close it.
5. Restart your DAW, or rescan plug-ins.

<details><summary>Manual install (without the script)</summary>

Copy the whole `EEzy FM.vst3` folder into `C:\Program Files\Common Files\VST3\`. Windows asks for administrator approval. Then right-click the copied folder's files and choose **Properties > Unblock** if that option appears.
</details>

### Finding EEzy FM in your DAW

| DAW | Where to look |
|---|---|
| **Ableton Live** | Settings > Plug-Ins: turn on **Use VST3 Plug-in System Folders** (and **Use Audio Units** on Mac), then click **Rescan**. In the browser, open **Plug-Ins > EEzy Plugins > EEzy FM** and drag it onto a MIDI track. |
| **FL Studio** | Options > Manage plugins > **Find plugins**, then star EEzy FM so it appears in the Add menu. |
| **Logic Pro / GarageBand** (Mac) | On an instrument track, open the instrument slot and choose **AU Instruments > EEzy Plugins > EEzy FM**. |
| **Reaper** | Options > Preferences > Plug-ins > VST > **Re-scan**, then Insert virtual instrument > EEzy FM. |
| **Bitwig / Cubase / Studio One** | Rescan plug-ins in the plug-in settings. EEzy FM appears under the vendor **EEzy Plugins**. |

### Uninstall

- **macOS:** delete `~/Library/Audio/Plug-Ins/VST3/EEzy FM.vst3` and `~/Library/Audio/Plug-Ins/Components/EEzy FM.component`.
- **Windows:** delete `C:\Program Files\Common Files\VST3\EEzy FM.vst3`.

## Playing with MPE

EEzy FM responds to MPE controllers (ROLI Seaboard / LUMI, Linnstrument, Sensel Morph, Expressive E Osmose, Push 3) and to MPE clips in Ableton Live 11 and later.

- **Note Bend:** per-note pitch bend range in semitones (default 48, the MPE standard). Slide one finger without bending the others.
- **Pressure:** how much per-note pressure (aftertouch) raises the FM depth, which makes the note brighter.
- **Timbre:** how much the Y-axis / slide (CC74) changes the FM depth, around its centre.
- **Master channel:** pitch bend on MIDI channel 1 bends every note, using the Voice > Bend range.
- **Ableton:** right-click the EEzy FM device title bar and choose **Enable MPE Mode**.
- Turn **MPE > Enabled** off if a multi-channel, non-MPE MIDI setup behaves oddly. Every channel then acts like a normal keyboard.

The Glide knob works in every voice mode. In Poly it gives polyphonic portamento from the last played note.

## Features

- **4 sine operators** (phase modulation), each with Ratio (0.5-16), Fine (+/-50 cents), Level, Velocity sensitivity and its own ADSR.
- **8 algorithms**: click the diagram, or use < >, to switch. Operator 4 is always the top modulator and has the **Feedback** control. Each operator card shows whether it is a carrier or a modulator.

  | # | Routing | # | Routing |
  |---|---|---|---|
  | 1 | 4 > 3 > 2 > 1 | 5 | 4 > 3 > 2, plus 1 |
  | 2 | (4 + 3) > 2 > 1 | 6 | 4 > 3 and 2 > 1 (two pairs) |
  | 3 | 4 > 3 > 1, 2 > 1 | 7 | 4 > 3, 2, 1 (three carriers) |
  | 4 | 4 > 3 and 4 > 2, both > 1 (diamond) | 8 | all four carriers (additive) |

- **Voices:** 1-16 (default 8), Poly / Mono / Legato, glide, pitch-bend range, sustain pedal, MPE.
- **FX chain:** Saturate (drive, mix) > Filter (low / band / high-pass, cutoff, resonance) > Chorus (rate, depth, mix) > Delay (ping-pong, damped) > Reverb > Master gain > Limiter with a hard ceiling.
- **40 original presets** across Bass, Lead, Pad, Keys and Percussion, including **Log Drum**. They are listed in [PRESETS.md](PRESETS.md).
- **Interface:** resizable from 60% to 200%, live oscilloscope and output meter, envelope displays, and double-click on any knob to reset it.
- **Light on CPU and RAM:** silent operators and idle effects are skipped, and the open filter is bypassed. In a benchmark, 16 voices with every effect on used about **2.5% of one CPU core** (x86-64, 48 kHz). The whole plug-in needs only a few MB of RAM, with no samples to load.

## Project layout

```
CMakeLists.txt            build for all formats; fetches JUCE 8.0.9 automatically
Source/Params.h           parameter IDs, ranges and algorithm table
Source/FMEngine.h         sine table, envelope, voice
Source/Effects.h          stereo delay, saturator
Source/PluginProcessor.*  voice allocation, MIDI, filter / FX / limiter chain, presets, state
Source/PluginEditor.*     GUI
Source/FactoryPresets.h   GENERATED from tools/gen_presets.py
tools/gen_presets.py      preset source of truth; also writes PRESETS.md
scripts/install_mac.sh    copy + de-quarantine + ad-hoc sign + AU cache refresh
scripts/install_windows.ps1  copy to Common Files\VST3 + unblock
packaging/                end-user installers + INSTALL.txt shipped inside release zips
.github/workflows/build.yml  CI: builds, validates (auval, pluginval) and packages both OSes
```

## Releases (maintainers)

The GitHub Actions workflow lives at the repository root, in `.github/workflows/build.yml`. Every push to `main` builds and validates macOS and Windows: auval, plus pluginval at strictness 5 for the VST3 and AU. The zips are attached to each run as artifacts.

**To publish a new download,** bump the version in `EEzyFM/CMakeLists.txt` (`project(EEzyFM VERSION 2.1.0 ...)`) and push to `main`. When both builds pass, the workflow creates the `v2.1.0` tag and a GitHub Release with `EEzyFM-<version>-macOS.zip` and `EEzyFM-<version>-Windows-x64.zip`. Pushing a `v*` tag works too.

To change presets, edit `tools/gen_presets.py`, run `python3 tools/gen_presets.py`, and rebuild.

Hosts identify the plug-in by `PLUGIN_MANUFACTURER_CODE` (`EEzy`) and `PLUGIN_CODE` (`Ezfm`) in `CMakeLists.txt`. Don't change them, or saved projects will lose the plug-in.

## Build on macOS

Requirements: Xcode 15 or later (with the command-line tools), CMake 3.22 or later (`brew install cmake`), and git. The minimum deployment target is macOS 12, which is the lowest that Xcode 27 supports.

```bash
cd EEzyFM
cmake -B build -G Xcode                      # universal arm64 + x86_64 by default
cmake --build build --config Release         # builds VST3, AU, Standalone
cmake --build build --config Release --target install_plugins
```

`install_plugins` runs `scripts/install_mac.sh`, which:

1. Copies the bundles to `~/Library/Audio/Plug-Ins/VST3`, `~/Library/Audio/Plug-Ins/Components` and, if you built VST2, `~/Library/Audio/Plug-Ins/VST`.
2. Clears extended attributes (download quarantine, plus iCloud/Finder metadata that blocks signing).
3. Ad-hoc signs them (`codesign --force --deep --sign -`) and verifies the signature.
4. Restarts `AudioComponentRegistrar` so Logic and GarageBand rescan the AU.

You can also run the script directly: `bash scripts/install_mac.sh build Release`. Then validate the AU with `auval -v aumu Ezfm EEzy`, and rescan plug-ins in Ableton, FL Studio or Reaper.

To check that a binary is universal: `lipo -info "build/EEzyFM_artefacts/Release/VST3/EEzy FM.vst3/Contents/MacOS/EEzy FM"`.

## Build on Windows

Requirements: Visual Studio 2022 with the **Desktop development with C++** workload, CMake 3.22 or later (bundled with VS), and git.

From a **Developer PowerShell for VS 2022**:

```powershell
cd EEzyFM
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Then install from an **elevated** (Administrator) PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install_windows.ps1 -BuildDir build -Config Release
```

The script copies `EEzy FM.vst3` to `C:\Program Files\Common Files\VST3`, copies the VST2 `.dll` to `-Vst2Dir` (default `C:\Program Files\VSTPlugins`) if you built it, and runs `Unblock-File`. `Unblock-File` removes the "downloaded from the internet" mark, which is Windows' equivalent of macOS quarantine. The MSVC runtime is linked statically, so users don't need the VC++ redistributable.

You can also run `cmake --build build --config Release --target install_plugins` from an elevated prompt.

## VST2 (optional, both platforms)

Steinberg stopped distributing the VST2 SDK in 2018, and new VST2 licences are no longer granted. Build VST2 only if you already hold the SDK and a signed VST2 licence agreement:

```bash
cmake -B build -G Xcode -DVST2_SDK_PATH=/path/to/vstsdk2.4      # macOS
cmake -B build -G "Visual Studio 17 2022" -A x64 -DVST2_SDK_PATH=C:/SDKs/vstsdk2.4   # Windows
```

The folder must contain `pluginterfaces/vst2.x/aeffect.h`. Without it, VST2 is skipped and everything else builds. All current DAWs, including FL Studio, Ableton, Reaper and Logic (via AU), load VST3 or AU, so VST2 is rarely needed.

## Code signing and distribution

### macOS: your own machine

The install script's ad-hoc signature plus quarantine removal is enough for every host on the machine that built it. Nothing else is needed.

### macOS: distributing to other people

Ad-hoc signatures and quarantine removal don't carry over to other Macs. A downloaded, unnotarized plug-in is blocked by Gatekeeper. To distribute:

1. Join the **Apple Developer Program** (paid yearly) and create a **Developer ID Application** certificate. You also need a **Developer ID Installer** certificate if you ship a `.pkg`.
2. Sign each bundle with the hardened runtime and a secure timestamp (`HARDENED_RUNTIME_ENABLED` is already on in CMake):
   ```bash
   codesign --force --deep --options runtime --timestamp \
     --sign "Developer ID Application: Your Name (TEAMID)" "EEzy FM.vst3"
   ```
   Repeat for `.component` and `.vst`.
3. Package the bundles: either a zip/dmg, or a `.pkg` built with `pkgbuild`/`productbuild` and signed with `--sign "Developer ID Installer: ..."`. A pkg can install straight into `/Library/Audio/Plug-Ins/...`.
4. **Notarize:** `xcrun notarytool submit EEzyFM.pkg --apple-id you@example.com --team-id TEAMID --password <app-specific-password> --wait`. Store the credentials with `notarytool store-credentials` rather than typing them into scripts.
5. **Staple:** `xcrun stapler staple EEzyFM.pkg` (or staple the `.dmg`). You can't staple a zip, so staple the bundles inside it first.
6. Check the result: `spctl -a -vvv -t install EEzyFM.pkg` and `codesign -dv --verbose=4 "EEzy FM.vst3"`.

Only you can do steps 1-5, because they need your Apple account, certificates and credentials.

### Windows: your own machine

No signing is needed. Hosts load unsigned VST3s, and `Unblock-File` clears the internet zone mark.

### Windows: distributing to other people

- **Authenticode:** sign the plug-in binary inside the bundle (`EEzy FM.vst3\Contents\x86_64-win\EEzy FM.vst3`), the VST2 `.dll`, and your installer with a code-signing certificate from a CA (DigiCert, Sectigo, SSL.com, and others):
  ```powershell
  signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 /a "EEzy FM.vst3"
  ```
  Since 2023, CAs issue code-signing keys only on hardware tokens or cloud HSMs, for example Azure Trusted Signing, DigiCert KeyLocker or SSL.com eSigner. Always timestamp (`/tr`), so the signature stays valid after the certificate expires.
- **SmartScreen:** an unsigned or newly signed **installer** shows "Windows protected your PC" until the certificate builds a download reputation. EV certificates no longer skip this (since 2024); reputation now builds from downloads over time for both OV and EV. Azure Trusted Signing is the cheapest current option. SmartScreen applies to the downloaded installer or zip, not to the DLL a DAW loads.
- Installer: use Inno Setup or WiX to install into `C:\Program Files\Common Files\VST3`, then sign the setup `.exe`.

## License

EEzy FM is licensed under the GNU Affero General Public License v3.0. See [LICENSE](LICENSE). It uses JUCE under JUCE's AGPLv3 option.

## Licensing you must handle

- **JUCE 8** is dual-licensed: AGPLv3 (you must release your source under the AGPL) or a commercial JUCE licence. JUCE offers a free Starter tier below a revenue limit. Check https://juce.com/get-juce before you sell or distribute closed-source builds.
- **VST3 SDK** is MIT-licensed from version 3.8 (October 2025). The VST3 logo has separate usage guidelines.
- **AU** needs no extra licence.

## Troubleshooting

- **EEzy FM doesn't appear in any DAW (Mac):** don't drag the plug-ins into `/Library/Audio/Plug-Ins` yourself. A browser-downloaded copy keeps its quarantine flag, and macOS refuses to load it. Remove any copy there (`sudo rm -rf "/Library/Audio/Plug-Ins/VST3/EEzy FM.vst3" "/Library/Audio/Plug-Ins/Components/EEzy FM.component"`), run `Install-Mac.command`, then rescan. In Ableton, Option-click **Rescan** to force a full rescan.

- **The AU doesn't show in Logic:** run `auval -a | grep EEzy`. If it's missing, rerun the install script, which restarts the AU registrar, or log out and back in.
- **"Damaged / can't be opened" on another Mac:** the bundle wasn't notarized. See the distribution section above.
- **FL Studio doesn't list the plug-in:** go to Options > Manage plugins, make sure the VST3 folder is in the search paths, and click Find plugins.
