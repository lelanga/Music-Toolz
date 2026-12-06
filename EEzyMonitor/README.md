# EEzy Monitor (Android)

**EEzy Monitor** by lelanga is a loudness meter for Android phones and tablets from **EEzy Plugins**. It measures to ITU-R BS.1770-5 and EBU R128 (Tech 3341 / 3342), checks your audio against broadcast and streaming targets, and points out problems while you work.

![EEzy Monitor](docs/screenshots/api35/eezy.png)

## Download and install

1. On your Android device (Android 5.0 or newer), open the [Releases page](https://github.com/lelanga/Music-Toolz/releases) and find the newest **EEzy Monitor** release.
2. Download `EEzyMonitor-<version>.apk` and open it. Allow installing from your browser or file manager when Android asks.
3. Open EEzy Monitor, press **START**, and allow the microphone.

## Inputs

| Input | How |
|---|---|
| Built-in microphone | Default. Phone mics are not calibrated instruments, so use **Calibration** for room checks. |
| Headphone jack (aux / headset) | Plug a TRRS headset or an aux-to-TRRS adapter. It appears as **Headphone jack**. Phone jacks expect mic level: lower the source or use an attenuator. |
| USB-C audio interface | Plug in; it appears as **USB: name**. Stereo, 5.1 and 7.1 where the interface supports it. |
| Phone playback (Android 10+) | Measures what other apps play, where those apps allow capture. |
| File analysis | WAV, MP3, AAC/M4A, FLAC, OGG and more, faster than real time. You can also share audio files to EEzy Monitor. |
| Demo | A built-in test program to explore the meters. |

In **Auto** input mode the app switches to a newly plugged headset or USB interface, and back to the built-in mic when it is unplugged.

## Meters

Ten tiles, each one resizable (S, M, L, Full width and height), movable and hideable with the edit button; tap a tile for full screen.

- **Loudness**: momentary, short-term and integrated, in LUFS or LU relative to the target.
- **Level meters**: M/S/I bars on a target-centred +9 scale plus per-channel true-peak bars with peak hold.
- **History**: momentary and short-term over 1, 5, 15 or 60 minutes with the target band.
- **Orbit**: a circular loudness history; one turn is the chosen time span.
- **Target check**: Pass, Close or Fail against the target, with the dB change to make.
- **Statistics**: LRA, true peak, sample peak, PLR, PSR, max momentary and short-term, time, clips.
- **Streaming preview**: how much each service would turn your audio up or down.
- **Spectrum**: log-frequency analyser with peak hold.
- **Stereo & phase**: goniometer, correlation and balance.
- **Smart issues**: live warnings with advice.

## Smart features

- **Targets**: EBU R128, ATSC A/85, ARIB TR-B32, OP-59, Netflix, Spotify (Normal and Loud), Apple Music, Tidal, Amazon Music, Deezer, SoundCloud, YouTube, TikTok/Instagram, Apple Podcasts, AES speech, and a custom target.
- **Streaming preview**: models turn-down only services (YouTube, Tidal) and turn-up services limited by true-peak headroom (Spotify, Apple Music). Services do not publish their exact algorithms, so these are estimates.
- **Issue detection**: true peak over the limit, clipping, too loud or quiet with the exact dB change, out-of-phase stereo, mono content, DC offset, channel imbalance, very dense masters (low PLR), wide LRA for speech targets, no signal, and room noise close to the program level.
- **Calibration**: play a reference of known loudness and tap **Match now** to set the mic offset.
- **Peak flash**: a red frame when the true peak passes the target limit.
- **History**: each measurement of 5 seconds or more and every analysed file is saved with its verdict; share a text report or export CSV.
- **Screen-off metering**: a foreground service keeps measuring with the screen off.

## Design languages

EEzy Dark, Hardware LED (segmented meters), Neon Night, Daylight (for bright light), Mono Pro, Vintage VU (needle meters) and Material You (Android 12+). The global meter size slider scales every tile from 60% to 200%. The grid uses 2 columns on phones and up to 6 on large tablets, in portrait and landscape.

## Privacy

Audio is analysed in memory on the device. Nothing is recorded, uploaded or shared, and the app has no account, ads or analytics. See [privacy policy](store/privacy-policy.md).

## Build

```
cd EEzyMonitor
./gradlew -PdspOnly :dsp:test          # DSP tests, no Android SDK needed
./gradlew :app:assembleDebug           # needs the Android SDK (compileSdk 36)
```

Release signing reads `EEZY_KEYSTORE_FILE`, `EEZY_KEYSTORE_PASSWORD`, `EEZY_KEY_ALIAS` and `EEZY_KEY_PASSWORD` from the environment. In CI they come from the repository secrets `EEZY_KEYSTORE_BASE64`, `EEZY_KEYSTORE_PASSWORD`, `EEZY_KEY_ALIAS` and `EEZY_KEY_PASSWORD`; without them CI signs with a temporary preview key.

To release, bump `versionName` and `versionCode` in `app/build.gradle.kts` and push to main. CI builds, tests on Android emulators, and publishes `eezymonitor-v<version>` with the APK and the Play Store AAB.

## Tests

- EBU Tech 3341 cases 1 to 6 (including 5.1 weighting) at 44.1, 48 and 96 kHz, within ±0.1 LU.
- EBU Tech 3342 LRA cases, within ±1 LU.
- True peak from 100 Hz to 19 kHz within +0.2 / -0.4 dB; inter-sample peaks detected.
- K-weighting response, correlation, balance, clip detection, reset, history rings, FFT, targets, verdicts, issue detection and report formats.
- CPU: about 0.5% of one desktop core for 48 kHz stereo.
- CI launches the app on Android 7 and Android 15 emulators in every theme and fails on any crash.

## License

AGPLv3, see [LICENSE](LICENSE). Original design and code; not affiliated with TC Electronic or any other meter maker.
