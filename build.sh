#!/bin/sh
set -eu
: "${KENNEL:?Set KENNEL to the absolute path of ext/kennel}"
: "${TC:?Set TC to the absolute path of the Blackfin toolchain}"
export PATH="$TC/bin:$PATH"
cd "$(dirname "$0")"
mkdir -p dist
case "${1:-all}" in
    keyvel|expression|library|clipeditor)
        sh "modules/$1/build.sh"
        cp "modules/$1/dist/$1.knl" dist/
        exit ;;
    dictate-fr)
        sh build.sh dictate
        mkdir -p dist/dictate-fr
        for m in library clipeditor; do
            sh "modules/dictate-fr/$m/build.sh"
            cp "modules/dictate-fr/$m/dist/$m.knl" dist/dictate-fr/
        done
        "${PYTHON:-python3}" tests/dictate/check.py
        exit ;;
    clipeditor-nfp)
        sh modules/clipeditor-nfp/build.sh nfp
        mkdir -p dist/nfp
        cp modules/clipeditor-nfp/dist/nfp/clipeditor.knl dist/nfp/
        exit ;;
    jackpot)
        "${PYTHON:-python3}" "$KENNEL/tools/kennel/pack.py" src/plugins/jackpot -o dist/jackpot.knl --toolchain "$TC"
        exit ;;
    devices)
        "${PYTHON:-python3}" "$KENNEL/tools/kennel/pack.py" modules/devices -o dist/devices.knl --toolchain "$TC"
        exit ;;
    all)
        for m in keyvel expression library clipeditor devices; do sh build.sh "$m"; done ;;
esac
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
    all) set -- plugins/capture plugins/gestures plugins/fxpresets plugins/browser plugins/scale plugins/trigguard plugins/jackpot plugins/dictate plugins/notifications ;;
    gestures|browser|fxpresets|scale|trigguard|dictate|notifications) set -- "plugins/$1" ;;
    *) echo "Usage: ./build.sh [all|keyvel|expression|library|clipeditor|clipeditor-nfp|devices|gestures|browser|fxpresets|scale|trigguard|jackpot|capture|dictate|dictate-fr|notifications]" >&2; exit 2 ;;
esac
for folder do
    "${PYTHON:-python3}" "$KENNEL/tools/kennel/pack.py" "$temp/synth_sdk/$folder" -o "dist/${folder##*/}.knl" --toolchain "$TC"
done
