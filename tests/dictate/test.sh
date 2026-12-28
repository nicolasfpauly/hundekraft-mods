#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -R "$KENNEL/synth_sdk" "$tmp/sdk"
cp -R src/plugins/dictate "$tmp/sdk/plugins/"
cp -R src/plugins/dictate "$tmp/"
cp tests/dictate/model.c tests/dictate/generate.py "$tmp/"
cc -I modules/dictate-fr/library/tests -DOP1_HOST -I "$tmp/sdk" -fsanitize=undefined,address -O1 -g tests/dictate/test.c -o "$tmp/test"
cd "$tmp"
"${VOICE_PYTHON:-python3}" generate.py
# eSpeak varies between runs. The test executable uses the shipped templates.
cmp dictate/tables.h "$root/src/plugins/dictate/tables.h"
cd samples
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ../test
