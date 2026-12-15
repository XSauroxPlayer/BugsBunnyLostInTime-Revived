"""Lists or unpacks an InstallShield 5 cabinet (data1.hdr + data1.cab), the format of the Bugs Bunny disc's installer.

    python tools/is5cab.py <data1.hdr> [<out dir>]

Layout (as unshield reads it): the .hdr starts with a common header; its cabinet descriptor holds a table of offsets,
directories first, then file descriptors. A compressed file is a run of raw-deflate chunks, each after a 16-bit size.
"""
import struct
import sys
import zlib
from pathlib import Path

FILE_SPLIT, FILE_OBFUSCATED, FILE_COMPRESSED, FILE_INVALID = 1, 2, 4, 8


def cstr(data, off):
    return data[off:data.index(b"\0", off)].decode("latin1")


def entries(hdr):
    sig, version, _, desc_off, _ = struct.unpack_from("<5I", hdr, 0)
    if sig != 0x28635349:  # "ISc("
        raise SystemExit("not an InstallShield cabinet header")
    d = desc_off
    table_off = struct.unpack_from("<I", hdr, d + 0x0C)[0]
    dir_count = struct.unpack_from("<I", hdr, d + 0x1C)[0]
    file_count = struct.unpack_from("<I", hdr, d + 0x28)[0]
    base = d + table_off
    table = struct.unpack_from(f"<{dir_count + file_count}I", hdr, base)
    dirs = [cstr(hdr, base + o) for o in table[:dir_count]]
    for i in range(file_count):
        p = base + table[dir_count + i]
        name_off, dir_index, flags, size, csize = struct.unpack_from("<IIHII", hdr, p)
        data_off = struct.unpack_from("<I", hdr, p + 18 + 0x14)[0]
        if flags & FILE_INVALID or not name_off:
            continue
        yield dirs[dir_index] if dir_index < len(dirs) else "", cstr(hdr, base + name_off), flags, size, csize, data_off


def unpack(cab, flags, size, csize, off):
    raw = cab[off:off + csize]
    if not flags & FILE_COMPRESSED:
        return raw[:size]
    out, p = bytearray(), 0
    while p < len(raw) and len(out) < size:
        n = struct.unpack_from("<H", raw, p)[0]
        out += zlib.decompressobj(-15).decompress(raw[p + 2:p + 2 + n])
        p += 2 + n
    return bytes(out)


def main():
    hdr_path = Path(sys.argv[1])
    hdr = hdr_path.read_bytes()
    cab = hdr_path.with_suffix(".cab").read_bytes()
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else None
    for d, name, flags, size, csize, off in entries(hdr):
        print(f"{size:9} {flags:#06x} {d}\\{name}")
        if out:
            dest = out / d.replace("\\", "/") / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            data = unpack(cab, flags, size, csize, off)
            if len(data) != size:
                print(f"  {name}: {len(data)} bytes unpacked, {size} expected")
            dest.write_bytes(data)


if __name__ == "__main__":
    main()
