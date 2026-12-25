#!/bin/sh
set -eu
: "${KENNEL:?Set KENNEL to the absolute path of ext/kennel}"
: "${TC:?Set TC to the absolute path of the Blackfin toolchain}"
export PATH="$TC/bin:$PATH"
cd "$(dirname "$0")"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
cp -R "$KENNEL/synth_sdk" "$temp/synth_sdk"
if [ "${1:-all}" = capture ]; then
    mkdir -p "$temp/synth_sdk/plugins/capture"
    cp -R src/plugins/capture/. "$temp/synth_sdk/plugins/capture/"
else
    cp -R src/. "$temp/synth_sdk/"
fi
mkdir -p dist
case "${1:-all}" in
    capture) set -- plugins/capture ;;
    all) set -- plugins/capture plugins/gestures plugins/fxpresets plugins/naming plugins/scale plugins/trigguard ;;
    gestures) set -- plugins/gestures ;;
    *) echo "Usage: ./build.sh [gestures|capture]" >&2; exit 2 ;;
esac
for folder do
    "${PYTHON:-python3}" "$KENNEL/tools/kennel/pack.py" "$temp/synth_sdk/$folder" -o "dist/${folder##*/}.knl" --toolchain "$TC"
done
