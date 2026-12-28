#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cp -R "$KENNEL/synth_sdk" "$d/sdk"
cp src/plugins/trigguard/* "$d/sdk/plugins/trigguard/"
"${CC:-clang}" -DOP1_HOST -O1 -g -fsanitize=address,undefined -Itests -I"$d/sdk" tests/trigguard.c -o "$d/test"
(cd "$d"; ./test)
if [ -n "${GUARD_IMAGES:-}" ]; then cp "$d"/*.ppm "$d"/*.labels "$GUARD_IMAGES/"; fi
