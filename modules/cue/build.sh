#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${KENNEL:?path to ext/kennel}" "${TC:?Blackfin toolchain}"
export PATH="$TC/bin:$PATH"
mkdir -p dist
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/synth_sdk/plugins"
cp "$KENNEL"/synth_sdk/*.h "$tmp/synth_sdk/"
cp -R src "$tmp/synth_sdk/plugins/cue"
"${PYTHON:-python3}" "$KENNEL/tools/kennel/pack.py" "$tmp/synth_sdk/plugins/cue" -o dist/cue.knl --toolchain "$TC"
