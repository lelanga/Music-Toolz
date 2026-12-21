#!/usr/bin/env bash
# EEzy Log Drum installer for macOS. Installs the plug-ins next to this script for the current user.
# Gatekeeper may block a double-click on this file: right-click it, choose Open, then Open again.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
PLUGINS="$HOME/Library/Audio/Plug-Ins"
installed=0

install_bundle() { # $1 = bundle name, $2 = destination folder
    local src="$HERE/$1" dest="$PLUGINS/$2"
    [[ -e "$src" ]] || return 0
    mkdir -p "$dest"
    rm -rf "$dest/$1"
    ditto "$src" "$dest/$1"
    xattr -cr "$dest/$1" 2>/dev/null || true          # quarantine and other attributes that block loading
    codesign --force --deep --sign - "$dest/$1"       # ad-hoc signature for this Mac
    echo "Installed $dest/$1"
    installed=$((installed + 1))
}

install_bundle "EEzy Log Drum.vst3" "VST3"
install_bundle "EEzy Log Drum.component" "Components"
[[ $installed -gt 0 ]] || { echo "No plug-ins found next to this script." >&2; exit 1; }
killall -9 AudioComponentRegistrar 2>/dev/null || true

# Copies dragged into the system folder keep the download quarantine and won't load.
for stale in "/Library/Audio/Plug-Ins/VST3/EEzy Log Drum.vst3" "/Library/Audio/Plug-Ins/Components/EEzy Log Drum.component"; do
    if [[ -e "$stale" ]]; then
        echo
        echo "WARNING: an older copy exists at $stale and may block this one."
        echo "Remove it with:  sudo rm -rf \"$stale\""
    fi
done
echo
echo "Done. Restart your DAW or rescan plug-ins."
