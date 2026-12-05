# Fourfold FM

An original 4-operator FM synthesizer built with JUCE 8 and CMake. One codebase builds:

| Format | macOS (universal arm64 + x86_64) | Windows (x64) |
|---|---|---|
| VST3 | yes | yes |
| AU | yes | n/a (Apple-only format) |
| VST2 | only with your own VST2 SDK (see below) | only with your own VST2 SDK |
| Standalone app | yes | yes |

All DSP, GUI and presets are written from scratch. No third-party synth code, artwork, presets or names are used.

## Download

Get the latest macOS or Windows zip from the [Releases page](https://github.com/lelanga/Music-Toolz/releases/latest), unzip it, and follow `INSTALL.txt` inside. Requirements: macOS 12 or later (Apple Silicon or Intel), or Windows 10/11 64-bit.

Builds are not notarized or Authenticode-signed yet. On macOS, right-click `Install-Mac.command` and choose Open. On Windows, if SmartScreen warns you, click More info > Run anyway.

## Features and defaults

- **4 sine operators** (phase modulation), each with Ratio (0.5-16), Fine (+/-50 ct), Level, Velocity sensitivity and its own ADSR (linear attack, exponential decay/release).
- **8 algorithms**; operator 4 is always the top modulator and has the **feedback** control.

  | # | Routing | # | Routing |
  |---|---|---|---|
  | 1 | 4 > 3 > 2 > 1 | 5 | 4 > 3 > 2, plus 1 |
  | 2 | (4 + 3) > 2 > 1 | 6 | 4 > 3 and 2 > 1 (two pairs) |
  | 3 | 4 > 3 > 1, 2 > 1 | 7 | 4 > 3, 2, 1 (three carriers) |
  | 4 | 4 > 3 and 4 > 2, both > 1 (diamond) | 8 | all four carriers (additive) |

- **Voices:** 1-16 (default 8), Poly / Mono / Legato, glide (mono and legato), pitch-bend range 0-24 semitones (default 2), sustain pedal (poly). Voice stealing takes released voices first, then the oldest.
- **Global filter:** state-variable low / band / high-pass, cutoff 20 Hz-20 kHz, resonance.
- **FX:** stereo ping-pong delay (10 ms-1.5 s, damped feedback), reverb (size, damping, mix).
- **Master:** output gain (default -6 dB) and a limiter with a hard ceiling (default -0.3 dBFS).
- **40 original factory presets** (8 each: Bass, Lead, Pad, Keys, Percussion). They are documented in [PRESETS.md](PRESETS.md) and exposed as host programs.
- **Resizable GUI** (60%-200%, fixed aspect) with an algorithm diagram, a live envelope display per operator, and a preset browser grouped by category.

## Project layout

```
CMakeLists.txt            build for all formats; fetches JUCE 8.0.9 automatically
Source/Params.h           parameter IDs, ranges and algorithm table
Source/FMEngine.h         sine table, envelope, voice
Source/Effects.h          stereo delay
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

Every push to `main` builds and validates macOS and Windows on GitHub Actions. The zips are attached to each run as artifacts. To publish a download, tag a version:

```bash
git tag v1.0.1 && git push origin v1.0.1
```

The workflow then creates a GitHub Release with `FourfoldFM-<version>-macOS.zip` and `FourfoldFM-<version>-Windows-x64.zip`.

To change presets, edit `tools/gen_presets.py`, run `python3 tools/gen_presets.py`, and rebuild.

Before you ship, change `COMPANY_NAME`, `BUNDLE_ID`, `PLUGIN_MANUFACTURER_CODE` (4 characters with at least one uppercase letter) and `PLUGIN_CODE` in `CMakeLists.txt` to your own. Hosts identify the plug-in by these codes, so don't change them after you release.

## Build on macOS

Requirements: Xcode 15 or later (with the command-line tools), CMake 3.22 or later (`brew install cmake`), and git. The minimum deployment target is macOS 12, which is the lowest that Xcode 27 supports.

```bash
cd FourfoldFM
cmake -B build -G Xcode                      # universal arm64 + x86_64 by default
cmake --build build --config Release         # builds VST3, AU, Standalone
cmake --build build --config Release --target install_plugins
```

`install_plugins` runs `scripts/install_mac.sh`, which:

1. Copies the bundles to `~/Library/Audio/Plug-Ins/VST3`, `~/Library/Audio/Plug-Ins/Components` and, if you built VST2, `~/Library/Audio/Plug-Ins/VST`.
2. Removes `com.apple.quarantine` from the bundles.
3. Ad-hoc signs them (`codesign --force --deep --sign -`) and verifies the signature.
4. Restarts `AudioComponentRegistrar` so Logic and GarageBand rescan the AU.

You can also run the script directly: `bash scripts/install_mac.sh build Release`. Then validate the AU with `auval -v aumu Ff4m Ffld`, and rescan plug-ins in Ableton, FL Studio or Reaper.

To check that a binary is universal: `lipo -info "build/FourfoldFM_artefacts/Release/VST3/Fourfold FM.vst3/Contents/MacOS/Fourfold FM"`.

## Build on Windows

Requirements: Visual Studio 2022 with the **Desktop development with C++** workload, CMake 3.22 or later (bundled with VS), and git.

From a **Developer PowerShell for VS 2022**:

```powershell
cd FourfoldFM
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Then install from an **elevated** (Administrator) PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install_windows.ps1 -BuildDir build -Config Release
```

The script copies `Fourfold FM.vst3` to `C:\Program Files\Common Files\VST3`, copies the VST2 `.dll` to `-Vst2Dir` (default `C:\Program Files\VSTPlugins`) if you built it, and runs `Unblock-File`. `Unblock-File` removes the "downloaded from the internet" mark, which is Windows' equivalent of macOS quarantine. The MSVC runtime is linked statically, so users don't need the VC++ redistributable.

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
     --sign "Developer ID Application: Your Name (TEAMID)" "Fourfold FM.vst3"
   ```
   Repeat for `.component` and `.vst`.
3. Package the bundles: either a zip/dmg, or a `.pkg` built with `pkgbuild`/`productbuild` and signed with `--sign "Developer ID Installer: ..."`. A pkg can install straight into `/Library/Audio/Plug-Ins/...`.
4. **Notarize:** `xcrun notarytool submit Fourfold.pkg --apple-id you@example.com --team-id TEAMID --password <app-specific-password> --wait`. Store the credentials with `notarytool store-credentials` rather than typing them into scripts.
5. **Staple:** `xcrun stapler staple Fourfold.pkg` (or staple the `.dmg`). You can't staple a zip, so staple the bundles inside it first.
6. Check the result: `spctl -a -vvv -t install Fourfold.pkg` and `codesign -dv --verbose=4 "Fourfold FM.vst3"`.

Only you can do steps 1-5, because they need your Apple account, certificates and credentials.

### Windows: your own machine

No signing is needed. Hosts load unsigned VST3s, and `Unblock-File` clears the internet zone mark.

### Windows: distributing to other people

- **Authenticode:** sign the plug-in binary inside the bundle (`Fourfold FM.vst3\Contents\x86_64-win\Fourfold FM.vst3`), the VST2 `.dll`, and your installer with a code-signing certificate from a CA (DigiCert, Sectigo, SSL.com, and others):
  ```powershell
  signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 /a "Fourfold FM.vst3"
  ```
  Since 2023, CAs issue code-signing keys only on hardware tokens or cloud HSMs, for example Azure Trusted Signing, DigiCert KeyLocker or SSL.com eSigner. Always timestamp (`/tr`), so the signature stays valid after the certificate expires.
- **SmartScreen:** an unsigned or newly signed **installer** shows "Windows protected your PC" until the certificate builds a download reputation. EV certificates no longer skip this (since 2024); reputation now builds from downloads over time for both OV and EV. Azure Trusted Signing is the cheapest current option. SmartScreen applies to the downloaded installer or zip, not to the DLL a DAW loads.
- Installer: use Inno Setup or WiX to install into `C:\Program Files\Common Files\VST3`, then sign the setup `.exe`.

## License

Fourfold FM is licensed under the GNU Affero General Public License v3.0. See [LICENSE](LICENSE). It uses JUCE under JUCE's AGPLv3 option.

## Licensing you must handle

- **JUCE 8** is dual-licensed: AGPLv3 (you must release your source under the AGPL) or a commercial JUCE licence. JUCE offers a free Starter tier below a revenue limit. Check https://juce.com/get-juce before you sell or distribute closed-source builds.
- **VST3 SDK** is MIT-licensed from version 3.8 (October 2025). The VST3 logo has separate usage guidelines.
- **AU** needs no extra licence.

## Troubleshooting

- **The AU doesn't show in Logic:** run `auval -a | grep Ffld`. If it's missing, rerun the install script, which restarts the AU registrar, or log out and back in.
- **"Damaged / can't be opened" on another Mac:** the bundle wasn't notarized. See the distribution section above.
- **FL Studio doesn't list the plug-in:** go to Options > Manage plugins, make sure the VST3 folder is in the search paths, and click Find plugins.
