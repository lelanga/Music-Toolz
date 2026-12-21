#!/usr/bin/env bash
# Downloads the newest release zips of every EEzy plug-in into <outdir>/{mac,win} and writes <outdir>/MANIFEST.txt.
# Plug-ins without a release yet (e.g. a new one still in CI) are skipped with a warning.
set -euo pipefail
OUT="${1:?usage: resolve.sh <outdir>}"
REPO="${GITHUB_REPOSITORY:-lelanga/Music-Toolz}"
# slug|tag prefix (the tag is <prefix><version>)
PLUGINS=("fm|v" "q|eezyq-v" "comp|eezycomp-v" "l|eezyl-v" "sat|eezysat-v" "clip|eezyclip-v" "stereo|eezystereo-v" "synth|eezysynth-v" "kick|eezykick-v" "logdrum|eezylogdrum-v")

mkdir -p "$OUT/mac" "$OUT/win"
: > "$OUT/MANIFEST.txt"
TAGS=""
for page in 1 2 3 4 5; do
    chunk=$(gh api "repos/$REPO/releases?per_page=100&page=$page" --jq '.[]|select(.draft==false and .prerelease==false)|.tag_name')
    [[ -n "$chunk" ]] || break
    TAGS+="$chunk"$'\n'
done

# fetch <tag> <asset name suffix> <dir>: downloads matching assets through the REST API
fetch() {
    gh api "repos/$REPO/releases/tags/$1" --jq ".assets[]|select(.name|endswith(\"$2\"))|\"\(.id) \(.name)\"" |
    while read -r id name; do
        gh api -H "Accept: application/octet-stream" "repos/$REPO/releases/assets/$id" > "$3/$name"
    done
}

for entry in "${PLUGINS[@]}"; do
    slug="${entry%%|*}"; prefix="${entry#*|}"
    ver=$(grep -E "^${prefix}[0-9]" <<<"$TAGS" | sed "s/^${prefix}//" | sort -V | tail -1 || true)
    if [[ -z "$ver" ]]; then echo "::warning::No release for '$slug' yet - skipped"; continue; fi
    tag="${prefix}${ver}"
    fetch "$tag" '-macOS.zip' "$OUT/mac"
    fetch "$tag" '-Windows-x64.zip' "$OUT/win"
    ls "$OUT"/mac/*-"$ver"-macOS.zip "$OUT"/win/*-"$ver"-Windows-x64.zip > /dev/null \
        || { echo "::error::$tag is missing a Mac or Windows zip"; exit 1; }
    echo "$slug $ver" >> "$OUT/MANIFEST.txt"
done
[[ -s "$OUT/MANIFEST.txt" ]] || { echo "::error::no plug-in releases found"; exit 1; }
cat "$OUT/MANIFEST.txt"
