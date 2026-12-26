#!/bin/sh
set -eu
: "${KENNEL:?Set KENNEL to the absolute path of ext/kennel}"
: "${TC:?Set TC to the absolute path of the Blackfin toolchain}"
export PATH="$TC/bin:$PATH"
cd "$(dirname "$0")"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
cp -R "$KENNEL/synth_sdk" "$temp/synth_sdk"
cp -R src/. "$temp/synth_sdk/"
mkdir -p "$temp/synth_sdk/plugins/gestures"
cp ../../src/plugins/gestures/*.h "$temp/synth_sdk/plugins/gestures/"
folder="$temp/synth_sdk/pair/clipeditor"
case "${1:-standard}" in
  standard) out=dist ;;
  nfp)
    out=dist/nfp
    { echo '#define CLIPEDITOR_NFP 1'; cat src/pair/clipeditor/clipeditor.c; } > "$folder/clipeditor.c"
    ;;
  *) echo 'Usage: ./build.sh [standard|nfp]' >&2; exit 2 ;;
esac
mkdir -p "$out"
"${PYTHON:-python3}" "$KENNEL/tools/kennel/pack.py" "$folder" -o "$temp/clipeditor.knl" --toolchain "$TC"
"${PYTHON:-python3}" - "$temp/clipeditor.knl" "$KENNEL/synth_sdk/kennel/kn_exports.c" "$out" <<'PYTHON'
import pathlib, re, sys
source = pathlib.Path(sys.argv[2])
sdk = source.parents[1]
sys.path.insert(0, str(sdk.parent / 'tools' / 'kennel'))
import reloc
api = int(re.search(r'^#define\s+OP1_PLUGIN_API\s+(\d+)', (sdk / 'op1_plugin.h').read_text(), re.M)[1])
plugin = reloc.parse(pathlib.Path(sys.argv[1]).read_bytes(), api)
imports = set(plugin['imports'])
exports = set(re.findall(r'\{\s*"(_\w+)"', source.read_text()))
hooks = {'_kn_bank_busy', '_kn_nfp_register'}
if imports - exports:
    sys.exit('Missing firmware exports: ' + str(sorted(imports - exports)))
if imports & hooks != (hooks if sys.argv[3] == 'dist/nfp' else set()):
    sys.exit('Unexpected NFP imports')
# Test addresses only. The OP-1 resolves the actual addresses at load time.
addresses = {name: 0x01E00100 + 64*i for i, name in enumerate(sorted(imports))}
for base in (0x01000000, 0x01400000):
    reloc.relocate(plugin, base, addresses)
print(sys.argv[3], 'API', plugin['api_version'], len(imports), 'imports checked')
PYTHON
cp "$temp/clipeditor.knl" "$out/clipeditor.knl"
