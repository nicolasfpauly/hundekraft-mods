#!/bin/sh
set -eu
: "${KENNEL:?Set KENNEL to the absolute path of ext/kennel}"
: "${TC:?Set TC to the absolute path of the Blackfin toolchain}"
export PATH="$TC/bin:$PATH"
cd "$(dirname "$0")"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
cp -R "$KENNEL/synth_sdk" "$temp/synth_sdk"
cp -R src/. "$temp/synth_sdk/"
mkdir -p dist
case "${1:-all}" in
    all) set -- plugins/gestures plugins/fxpresets plugins/naming plugins/scale plugins/trigguard ;;
    gestures) set -- plugins/gestures ;;
    *) echo "Usage: ./build.sh [gestures]" >&2; exit 2 ;;
esac
for folder do
    "${PYTHON:-python3}" "$KENNEL/tools/kennel/pack.py" "$temp/synth_sdk/$folder" -o "dist/${folder##*/}.knl" --toolchain "$TC"
done
