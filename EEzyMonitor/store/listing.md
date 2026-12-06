# EEzy Monitor - Google Play listing

## Title (max 30)
EEzy Monitor: Loudness Meter

## Short description (max 80)
Pro LUFS and true-peak loudness meter. Free, no ads, audio never leaves your phone.

## Full description (max 4000)
EEzy Monitor is a professional loudness meter for Android phones and tablets, built on the ITU-R BS.1770-5 / EBU R128 measurement method. Check your mix, podcast, video or live sound against the targets that matter - with no ads, no account and no data leaving your device.

MEASURE
- Momentary, short-term and integrated loudness (LUFS)
- Loudness range (LRA)
- True peak (4x oversampled), PLR and PSR
- Loudness history graph and circular "Orbit" history
- Spectrum analyzer
- Stereo vectorscope and correlation meter

KNOW IF YOU PASS
- Compliance verdict against EBU R128 (-23), ATSC A/85 (-24), ARIB, OP-59, Netflix (-27), Spotify (-14, incl. Loud -11), Apple Music (-16), YouTube (-14), Tidal, Amazon Music, Deezer (-15), SoundCloud, TikTok / Instagram, Apple Podcasts (-16), AES speech (-18) or your own custom target
- Streaming normalization preview, for example "YouTube will turn you down 3.2 dB"
- Smart issue detection with plain-language advice: true peak over, clipping, too loud or too quiet, phase problems, mono, DC offset, channel imbalance, over-compression, wide loudness range, no signal and room noise

YOUR INPUT, YOUR WAY
- Built-in microphone
- Wired headset or aux line through the headphone jack (TRRS adapter)
- USB-C audio interfaces, including multichannel such as 5.1
- Playback capture of other apps (Android 10+, only where the other app allows capture)
- Offline analysis of audio files: WAV, MP3, AAC, FLAC and OGG
- Built-in demo signal to explore the app
- Microphone calibration offset

MADE TO USE
- Big meter tiles you can resize and reorder, plus a fullscreen focus mode
- 7 design themes: EEzy Dark, Hardware LED, Neon Night, Daylight, Mono Pro, Vintage VU and Material You
- Session history with text and CSV report export

PRIVATE BY DESIGN
EEzy Monitor is free, with no ads and no account. Microphone audio is analyzed in memory only. It is never recorded, stored or uploaded, and no data leaves your device.

PLEASE NOTE
Phone microphones are not calibrated measurement instruments. Readings taken through the microphone are approximate and are best used for relative comparison. For accurate measurement, use a wired or USB line input, or analyze an audio file. Compliance verdicts are a guide; always confirm against the delivery specification of your platform or broadcaster.

EEzy Monitor is an original product by lelanga (EEzy Plugins). It is not affiliated with or endorsed by any streaming service, broadcaster or standards body named above; names are used only to describe target levels.

## Category
Music & Audio

## Tags (suggested)
Loudness meter, LUFS, audio meter, true peak, EBU R128, sound level, audio analyzer, spectrum analyzer, mastering, podcast

## Content rating notes
IARC questionnaire: no violence, no sexual content, no profanity, no controlled substances, no gambling, no user-generated content, no user interaction or sharing between users, no location sharing, no purchases. Expected rating: Everyone / PEGI 3.

## Data safety form answers
- Does the app collect or share any of the required user data types? No.
- Data collected: none. Data shared: none.
- Is all data encrypted in transit? Not applicable (no data is transmitted; the app does not use the network for user data).
- Can users request data deletion? Not applicable (no data is collected or stored off-device). Locally stored session history can be deleted in the app or by clearing app data / uninstalling.
- Microphone / audio: used on-device only for real-time loudness analysis, processed in memory, never recorded, stored off-device or transmitted. Because it is processed ephemerally and stays on the device, it is not "collected" under Play's definition.
- Ads: none. Account: none. In-app purchases: none.
- Privacy policy URL: publish store/privacy-policy.html (for example via GitHub Pages) and enter its URL.

## Permission justifications
- RECORD_AUDIO: Needed to measure loudness from the built-in microphone, a wired headset / aux line through the headphone jack, or a USB audio interface, and for the "playback capture" mode. Audio is analyzed in memory in real time and is never recorded, saved or uploaded.
- FOREGROUND_SERVICE: Keeps the loudness measurement running reliably while the screen is off or the app is in the background (for example during a long program-loudness measurement).
- FOREGROUND_SERVICE_MICROPHONE: Required for the foreground service to continue capturing microphone / line-input audio for live measurement while the app is in the background.
- FOREGROUND_SERVICE_MEDIA_PROJECTION: Required for the optional playback-capture feature, which measures loudness of audio played by other apps after the user grants the system screen/audio capture consent dialog. Only audio is used; no screen content is captured or stored.
- POST_NOTIFICATIONS: Android 13+ requires this to show the persistent notification that is mandatory for a foreground service, so users can see and stop an active measurement. No marketing notifications are sent.

## Foreground service declaration (Play Console)
Type: microphone
- Feature: Live loudness measurement from the microphone, headset/aux input or USB audio interface, started by the user tapping Start in the app.
- Why a foreground service: Long measurements (for example integrated loudness of a full program, live event or broadcast check) must continue when the user switches apps or the screen turns off. Stopping capture would invalidate the integrated LUFS and loudness-range values.
- User impact if not foreground: Android would stop microphone access for a background app, silently ending the measurement and losing the session data.
- User visibility: A persistent notification with a Stop action is shown whenever the service is running. The service only starts after an explicit user action while the app is visible.
- Data handling: Audio is analyzed in memory and discarded; nothing is recorded or transmitted.

Type: mediaProjection
- Feature: Optional "playback capture" input that measures loudness of audio from other apps (Android 10+, only for apps that allow capture).
- Why a foreground service: Android requires a foreground service of type mediaProjection to hold an active MediaProjection / AudioPlaybackCapture session, and measurement must continue while the user plays audio in the other app.
- User consent: The user must accept the system capture consent dialog each time; the app captures audio only, never screen content.
- User visibility: Persistent notification with a Stop action while active.
- Data handling: Audio is analyzed in memory and discarded; nothing is recorded or transmitted.
