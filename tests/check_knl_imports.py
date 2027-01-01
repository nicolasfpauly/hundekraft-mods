"""Compare KNL import names with Workshop 3.4 core strings. No firmware writes."""
from argparse import ArgumentParser
from pathlib import Path
from struct import unpack_from


def imports(data):
    # Synths can embed a display before KNPL. Offsets are file-relative.
    start = data.index(b"KNPL")
    if len(data) - start < 144:
        raise ValueError("short KNL header")
    header = unpack_from("<36I", data, start)
    index, count, strings, size = header[28:32]
    if (header[1] != 0x00900001 or header[2] != len(data)
            or index + 4 * count > len(data) or strings + size > len(data)):
        raise ValueError("unknown KNL layout or truncated file")
    result = set()
    for offset in unpack_from(f"<{count}I", data, index):
        if offset >= size:
            raise ValueError("invalid KNL name offset")
        pos = strings + offset
        name = data[pos:data.index(b"\0", pos, strings + size)]
        if not name.startswith(b"_") or len(name) < 2:
            raise ValueError("invalid import")
        result.add(name.decode("ascii"))
    return result


def core_names(data):
    # Bound the name pool explicitly. Recheck anchors for future SDK layouts.
    start = data.index(b"_op1_input_observe\0")
    end = data.index(b"engine:\0plocctrl", start)
    pool = data[start:end].split(b"\0")
    return {s.decode("ascii") for s in pool if s.startswith(b"_")}


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("core", type=Path, help="Workshop beta/base/OP1_vdk.ldr.insert.bin")
    parser.add_argument("knls", type=Path, nargs="+")
    args = parser.parse_args()
    available = core_names(args.core.read_bytes())
    total = set()
    for path in args.knls:
        try:
            used = imports(path.read_bytes())
        except ValueError as exc:
            parser.error(f"{path}: {exc}")
        total.update(used)
        missing = sorted(used - available)
        print(f"{path}: {len(used)} imports, missing: {', '.join(missing) or 'none'}")
    print(f"{len(total)} distinct imports. Names only, not ABI or hardware validation.")
    raise SystemExit(int(bool(total - available)))
