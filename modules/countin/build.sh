#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${KENNEL:?set KENNEL}" "${TC:?set TC}"
export PATH="$TC/bin:$PATH"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -R "$KENNEL/synth_sdk" "$tmp/sdk"
cp src/countin.c src/field.h "$tmp/sdk/tape/"
cp src/plugin.json src/countin_feature.c "$tmp/sdk/plugins/countin/"
mkdir -p dist
"${PYTHON:-python3}" "$KENNEL/tools/kennel/pack.py" "$tmp/sdk/plugins/countin" -o dist/countin.knl --toolchain "$TC"
