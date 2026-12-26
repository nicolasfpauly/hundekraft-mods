#!/bin/sh
# Supply the local design font separately. The plugin uses R246 text directly.
set -eu
: "${OG_FONT:?Set OG_FONT to the path of OG UI Rounded Original}"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
GUARD_IMAGES="$d" sh tests/guard.sh
for panel in map test; do
    set -- "$d/$panel-320.ppm" -sample 200% -font "$OG_FONT"
    while read -r x y size right rgb line; do
        gravity=NorthWest
        if [ "$right" = 1 ]; then gravity=NorthEast; x=$((320-x)); fi
        set -- "$@" -gravity "$gravity" -pointsize "$((size*5/2))" -stroke "$rgb" -strokewidth 1.6 -fill "$rgb" -annotate "+$((2*x))+$((2*y))" "$line"
    done < "$d/$panel-320.labels"
    magick "$@" -strip "images/trigguard-$panel.png"
done
