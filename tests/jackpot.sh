#!/bin/sh
set -eu
: "${KENNEL:?Set KENNEL to the beta 27 ext/kennel directory}"
cd "$(dirname "$0")/.."
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
"${CC:-clang}" -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Itests -I"$KENNEL/synth_sdk" tests/jackpot.c -o "$t/check"
if [ "${1:-}" = preview ]; then
    root="$PWD"
    cd "$t"
    ./check preview
    magick -delay 4 -loop 0 reel*.ppm -layers Optimize "$root/images/jackpot.gif"
    magick play.ppm "$root/images/jackpot.png"
    magick shift.ppm "$root/images/jackpot-shift.png"
else
    (cd "$t" && ./check)
fi
