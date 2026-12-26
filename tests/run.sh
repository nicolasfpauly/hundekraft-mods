#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
python3 tests/feedback.py
"${CC:-clang}" -Wall -Werror tests/capture.c -o "$t/capture"
"$t/capture"
cp -R "$KENNEL/synth_sdk" "$t/"
cp -R src/. "$t/synth_sdk/"
cp -R modules/clipeditor/src/pair "$t/synth_sdk/"
"${CC:-clang}" -Wall -Werror -I"$t/synth_sdk" -Imodules/clipeditor/src tests/inline.c -o "$t/inline"
"$t/inline"
"${CC:-clang}" -Wall -Werror tests/gestures.c -o "$t/unit"
"$t/unit"
case "$(uname)" in Darwin) gc=-Wl,-dead_strip;; *) gc=-Wl,--gc-sections;; esac
"${CC:-clang}" -DOP1_HOST -O2 -ffunction-sections -fdata-sections "$gc" -Itests -I"$t/synth_sdk" tests/browser.c -o "$t/browser"
"$t/browser"
echo 'Rename, sound save, fallback and delete tests passed'
python3 tests/fx.py > "$t/fx.c"
for p in 2 3; do
  "${CC:-clang}" -O1 -DPRESET="$p" -DOP1_HOST -Wno-macro-redefined -I"$t/synth_sdk" -I"$t/synth_sdk/kennel" "$t/fx.c" "$t/synth_sdk/kennel/kn_fat.c" -lsqlite3 -o "$t/fx"
  "$t/fx"
done
sh tests/guard.sh
