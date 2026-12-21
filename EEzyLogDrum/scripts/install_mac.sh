#!/usr/bin/env bash
# Installs EEzy Log Drum for the current user: copies bundles, strips quarantine,
# ad-hoc signs, and refreshes the Audio Unit cache.
# Usage: scripts/install_mac.sh [build-dir] [config]   (defaults: build Release)
set -euo pipefail

BUILD_DIR="${1:-build}"
CONFIG="${2:-Release}"
ART="$BUILD_DIR/EEzyLogDrum_artefacts/$CONFIG"
PLUGINS="$HOME/Library/Audio/Plug-Ins"

[[ "$(uname)" == "Darwin" ]] || { echo "error: macOS only" >&2; exit 1; }
[[ -d "$ART" ]] || { echo "error: $ART not found - build first (cmake --build $BUILD_DIR --config $CONFIG)" >&2; exit 1; }

installed=0
install_bundle() { # $1 = source bundle, $2 = destination folder
    local src="$1" dest="$2"
    [[ -e "$src" ]] || return 0
    mkdir -p "$dest"
    local target="$dest/$(basename "$src")"
    rm -rf "$target"
    ditto "$src" "$target"
    xattr -cr "$target" 2>/dev/null || true   # quarantine + Finder/File Provider detritus that breaks codesign
    codesign --force --deep --sign - --timestamp=none "$target"
    codesign --verify --deep --strict "$target"
    echo "installed: $target"
    installed=$((installed + 1))
}

install_bundle "$ART/VST3/EEzy Log Drum.vst3"      "$PLUGINS/VST3"
install_bundle "$ART/AU/EEzy Log Drum.component"   "$PLUGINS/Components"
install_bundle "$ART/VST/EEzy Log Drum.vst"        "$PLUGINS/VST"   # only if built with VST2_SDK_PATH

[[ $installed -gt 0 ]] || { echo "error: no plug-in bundles found in $ART" >&2; exit 1; }

# Make Logic/GarageBand rescan Audio Units.
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Done. Validate the AU with: auval -v aumu Ezld EEzy"
