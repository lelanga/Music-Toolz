#!/usr/bin/env bash
# usage: build_pkg.sh <dir with macOS zips> <version> <out.pkg>
set -euo pipefail
ZIPS="$(cd "$1" && pwd)"; VER="$2"; OUT="$(cd "$(dirname "$3")" && pwd)/$(basename "$3")"
HERE="$(cd "$(dirname "$0")" && pwd)"
W="$(mktemp -d)"; ROOT="$W/root/private/tmp/EEzy-Plugins-Bundle"
mkdir -p "$ROOT/VST3" "$ROOT/Components" "$W/x" "$W/res"
for z in "$ZIPS"/*-macOS.zip; do ditto -x -k "$z" "$W/x"; done
find "$W/x" -maxdepth 3 -name '*.vst3' -print0      | while IFS= read -r -d '' b; do ditto "$b" "$ROOT/VST3/$(basename "$b")"; done
find "$W/x" -maxdepth 3 -name '*.component' -print0 | while IFS= read -r -d '' b; do ditto "$b" "$ROOT/Components/$(basename "$b")"; done
LIST=$(cd "$ROOT/VST3" && ls -d *.vst3 | sed 's/\.vst3$//; s/^/<li>/; s/$/<\/li>/' | tr -d '\n')
sed "s#@LIST@#$LIST#; s#@VER@#$VER#" "$HERE/welcome.html" > "$W/res/welcome.html"
cp "$HERE/conclusion.html" "$W/res/conclusion.html"
pkgbuild --root "$W/root" --identifier com.eezyplugins.bundle --version "$VER" --scripts "$HERE/scripts" "$W/component.pkg"
sed "s#@VER@#$VER#" "$HERE/distribution.xml" > "$W/distribution.xml"
productbuild --distribution "$W/distribution.xml" --resources "$W/res" --package-path "$W" "$OUT"
echo "Built $OUT"; rm -rf "$W"
