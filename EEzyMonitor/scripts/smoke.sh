#!/usr/bin/env bash
# Installs the APK on a running emulator, opens the app in demo mode with every theme,
# fails on any crash, and saves screenshots. Usage: smoke.sh <apk> <screenshot dir>
set -u
APK=$1
OUT=$2
PKG=com.eezyplugins.monitor
LOG=smoke.log
mkdir -p "$OUT"
: > "$LOG"
adb install -r -g "$APK" >> "$LOG" 2>&1 || { echo "install failed" >> "$LOG"; exit 1; }
adb logcat -c
# Slow software-rendered emulators often show a launcher "not responding" dialog; let it settle.
sleep 20
adb shell am broadcast -a android.intent.action.CLOSE_SYSTEM_DIALOGS > /dev/null 2>&1
fail=0
for theme in eezy led neon daylight mono vintage; do
  adb shell am start -S -W -n "$PKG/.MainActivity" --ez demo true --es theme "$theme" >> "$LOG" 2>&1
  sleep 9
  adb shell am broadcast -a android.intent.action.CLOSE_SYSTEM_DIALOGS > /dev/null 2>&1
  sleep 1
  if [ -z "$(adb shell pidof $PKG 2>/dev/null | tr -d '\r')" ] && [ -z "$(adb shell ps | grep $PKG)" ]; then
    echo "app not running after launch with theme $theme" >> "$LOG"; fail=1
  fi
  adb exec-out screencap -p > "$OUT/$theme.png"
done
# Rotate to landscape (tablet-like width) once.
adb shell settings put system accelerometer_rotation 0
adb shell settings put system user_rotation 1
sleep 4
adb shell am broadcast -a android.intent.action.CLOSE_SYSTEM_DIALOGS > /dev/null 2>&1
sleep 1
adb exec-out screencap -p > "$OUT/landscape.png"
adb shell settings put system user_rotation 0
# Open settings screen via the UI is not scripted; check for crashes in logcat.
if adb logcat -d | grep -E "FATAL EXCEPTION|AndroidRuntime: .*$PKG" >> "$LOG"; then
  adb logcat -d | grep -A 30 "FATAL EXCEPTION" >> "$LOG"
  fail=1
fi
echo "smoke result: $fail" >> "$LOG"
cat "$LOG"
exit $fail
