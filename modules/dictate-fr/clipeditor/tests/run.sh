#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -R "${KENNEL:?}/synth_sdk" "$tmp/sdk"
cp -R ../src/. "$tmp/sdk/"
mkdir -p "$tmp/sdk/plugins/gestures"
cp ../src/plugins/gestures/*.h "$tmp/sdk/plugins/gestures/"
"${CC:-clang}" -O1 -g -DOP1_HOST -I "$tmp/sdk" -I . -fsanitize=address,undefined -Wno-macro-redefined save.c "$tmp/sdk/kennel/kn_link.c" "$tmp/sdk/kennel/kn_fat.c" -lm -o "$tmp/test"
(cd "$tmp" && UBSAN_OPTIONS=halt_on_error=1 ./test)
