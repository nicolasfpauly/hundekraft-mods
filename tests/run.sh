#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
python3 tests/feedback.py
clang -Wall -Werror tests/capture.c -o "$t/capture"
"$t/capture"
cp -R "$KENNEL/synth_sdk" "$t/"
cp -R src/. "$t/synth_sdk/"
clang -Wall -Werror tests/gestures.c -o "$t/unit"
"$t/unit"
clang -DOP1_HOST -O2 -Wl,-dead_strip -Itests -I"$t/synth_sdk" tests/browser.c -o "$t/browser"
"$t/browser"
echo 'Rename, profile switching, fallback and delete tests passed'
python3 tests/fx.py > "$t/fx.c"
for p in 0 1 2 3; do
  clang -O1 -DPRESET="$p" -DOP1_HOST -Wno-macro-redefined -I"$t/synth_sdk" -I"$t/synth_sdk/kennel" "$t/fx.c" "$t/synth_sdk/kennel/kn_fat.c" -lsqlite3 -o "$t/fx"
  "$t/fx"
done
