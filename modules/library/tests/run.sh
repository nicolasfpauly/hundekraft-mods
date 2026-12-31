#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -R "${KENNEL:?}/synth_sdk" "$tmp/sdk"
cp -R ../src/. "$tmp/sdk/"
mkdir -p "$tmp/sdk/plugins/gestures"
cp ../src/plugins/gestures/*.h "$tmp/sdk/plugins/gestures/"
"${CC:-clang}" -O1 -g -DOP1_HOST -I "$tmp/sdk" -I . -fsanitize=address,undefined -Wno-macro-redefined loops.c "$tmp/sdk/kennel/kn_link.c" "$tmp/sdk/kennel/kn_fat.c" -o "$tmp/test"
"$tmp/test"
case "$(uname)" in Darwin) gc=-Wl,-dead_strip;; *) gc=-Wl,--gc-sections;; esac
"${CC:-clang}" -O1 -g -fsanitize=address,undefined -DOP1_HOST -I "$tmp/sdk" -I . -ffunction-sections -fdata-sections "$gc" disk.c "$tmp/sdk/kennel/kn_fat.c" -o "$tmp/disk"
"$tmp/disk"
