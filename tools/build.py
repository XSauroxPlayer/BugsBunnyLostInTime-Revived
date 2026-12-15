"""Builds the game folder from the original PC disc, reading the ISO image directly (no mounting, no installer).

    python tools/build.py [--iso iso/bblit_2001.iso] [--out game]

The disc (volume label BBLIT) holds the game ready to run under Datas/: the installer only copied bin/ to the hard
disk and left the rest on the CD. We copy all of it, so the game never looks for the disc:
    game/bin/        bugs.exe (unchanged), config.pc, the saves; our ddraw.dll goes here (build.bat)
    game/bze/        levels, textures, texts of all six languages
    game/speeches/   Speech00..05.xa, the voices, one file per language
    game/track/      the music
    game/data/       default.bmp
The 3dfx Glide renderer (hv3dfx.dll) is copied too but never used: the port runs the OpenGL renderer.
"""
import argparse
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SECTOR = 2048
FOLDERS = ("bin/", "bze/", "speeches/", "track/", "data/")
LABEL = "BBLIT"


class Iso:
    """Minimal ISO 9660 reader with Joliet names when present."""

    def __init__(self, path):
        self.f = open(path, "rb")
        root = None
        for lba in range(16, 64):
            vd = self.read(lba, SECTOR)
            if vd[0] == 255:
                break
            if vd[1:6] != b"CD001":
                raise ValueError(f"{path}: not an ISO 9660 image")
            if vd[0] == 1:
                self.label = vd[40:72].decode("ascii", "replace").strip()
                if root is None:
                    root, self.joliet = vd[156:190], False
            elif vd[0] == 2 and vd[88:91] in (b"%/@", b"%/C", b"%/E"):
                root, self.joliet = vd[156:190], True
        if root is None:
            raise ValueError(f"{path}: no volume descriptor")
        self.files = {}
        self._walk(struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0], "")

    def read(self, lba, size):
        self.f.seek(lba * SECTOR)
        return self.f.read(size)

    def _walk(self, lba, size, prefix):
        data = self.read(lba, size)
        pos = 0
        while pos < len(data):
            n = data[pos]
            if n == 0:  # records do not cross sectors: skip to the next one
                pos = (pos // SECTOR + 1) * SECTOR
                continue
            rec = data[pos:pos + n]
            pos += n
            extent, length, flags, name_len = struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0], rec[25], rec[32]
            raw = rec[33:33 + name_len]
            if raw in (b"\0", b"\1"):
                continue
            name = raw.decode("utf-16-be") if self.joliet else raw.decode("ascii")
            name = name.split(";")[0].rstrip(".")
            if flags & 2:
                self._walk(extent, length, prefix + name + "/")
            else:
                self.files[(prefix + name).lower()] = (prefix + name, extent, length)

    def copy(self, key, dest):
        _, lba, length = self.files[key]
        self.f.seek(lba * SECTOR)
        with open(dest, "wb") as out:
            while length:
                chunk = self.f.read(min(length, 1 << 20))
                out.write(chunk)
                length -= len(chunk)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--iso", type=Path, default=ROOT / "iso" / "bblit_2001.iso")
    ap.add_argument("--out", type=Path, default=ROOT / "game")
    args = ap.parse_args()
    iso = Iso(args.iso)
    if iso.label.upper() != LABEL or "datas/bin/bugs.exe" not in iso.files:
        sys.exit(f"{args.iso}: not the Bugs Bunny Lost in Time PC disc (label {iso.label!r})")
    keep = (args.out / "bin" / name for name in ("config.pc", "Savedata.dat"))
    kept = {p.name: p.read_bytes() for p in keep if p.exists()}
    count = size = 0
    for key, (name, _, length) in sorted(iso.files.items()):
        if not key.startswith("datas/"):
            continue
        rel = name[len("Datas/"):]
        if not rel.lower().startswith(FOLDERS):
            continue
        dest = args.out / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        if dest.exists() and dest.stat().st_size == length and dest.name not in kept:
            continue
        iso.copy(key, dest)
        count += 1
        size += length
    # the player's settings and progress survive a rebuild
    for name, data in kept.items():
        (args.out / "bin" / name).write_bytes(data)
    print(f"{args.out}: {count} files written ({size / 2**20:.0f} MiB)")


if __name__ == "__main__":
    main()
