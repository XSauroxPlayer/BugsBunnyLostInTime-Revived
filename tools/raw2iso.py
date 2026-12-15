"""Converts a raw CD image (.mdf/.bin/.img: 2352-byte sectors, optionally followed by 96 bytes of subchannel) to a
plain 2048-byte-sector ISO. Mode 1 and mode 2 form 1 data sectors are supported; the first data track is assumed to
start at sector 0 (as on the Bugs Bunny 1999 disc).

Usage: python tools/raw2iso.py <image> <out.iso>"""
import sys

SYNC = b'\x00' + b'\xff' * 10 + b'\x00'


def sector_size(f):
    head = f.read(2448 * 2 + 12)
    for size in (2448, 2352):
        if head[:12] == SYNC and head[size:size + 12] == SYNC:
            return size
    raise SystemExit('not a raw 2352/2448 image')


def main():
    src, dst = sys.argv[1], sys.argv[2]
    with open(src, 'rb') as f, open(dst, 'wb') as out:
        size = sector_size(f)
        f.seek(0)
        n = 0
        while sec := f.read(size):
            if len(sec) < 2352 or sec[:12] != SYNC:
                break
            mode = sec[15]
            out.write(sec[16:16 + 2048] if mode == 1 else sec[24:24 + 2048])
            n += 1
    print(f'{n} sectors of {size} bytes -> {dst}')


if __name__ == '__main__':
    main()
