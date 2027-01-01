#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -R "${KENNEL:?}/synth_sdk" "$tmp/sdk"
cp ../src/countin.c ../src/field.h "$tmp/sdk/tape/"
"${CC:-cc}" -I. -DOP1_HOST -O1 -g -fsanitize=address,undefined -I"$tmp/sdk" test.c "$tmp/sdk/kennel/kn_armkey.c" -o "$tmp/test"
UBSAN_OPTIONS=halt_on_error=1 "$tmp/test"
