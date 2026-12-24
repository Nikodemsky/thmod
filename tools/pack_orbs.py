#!/usr/bin/env python3
r"""Pack the animated life / mana orbs into one file per set.

The original data pack keeps them as 6000 loose PNG files, data\orbs_v1\<set>\0001.png .. 1500.png.
The game also reads data\orbs_v1\<set>.orb, the same 1500 PNGs behind an index (src/AnimOrbs.cpp,
LoadOrbPack), and uses it instead of the loose files when it is there.

Usage (from the repo root):
    python tools/pack_orbs.py "C:/Games/TH4/TH_base.mor" -o orbs    # frames from the data pack
    python tools/pack_orbs.py my_orbs -o orbs                       # from my_orbs/<set>/0001.png ...

This writes orbs/data/orbs_v1/<set>.orb. Put the .orb files into Sanctuary.mor under data\orbs_v1\
(any MPQ editor; the game looks in every archive, so TH_base.mor works too). The four folders with
the PNGs can then be deleted from TH_base.mor. The source archive is only read. Needs only Python 3.
"""
import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack_assets  # noqa: E402  (MPQ hashing)

SETS = ('Health_orb1', 'Health_orb_IA', 'Mana_orb1', 'Mana_orb2_black')
FRAMES, SIZE = 1500, 88  # ANIMORBS_FRAME_COUNT, ANIMORBS_SIZE in src/AnimOrbs.h
PNG_START = b'\x89PNG\r\n\x1a\n\0\0\0\rIHDR'


def archive_reader(path):
    """Returns read(name) for an MPQ v1 archive; only stored files, the way the orbs are kept."""
    archive = open(path, 'rb')
    header = archive.read(32)
    if header[:4] != b'MPQ\x1a':
        sys.exit('not an MPQ archive: %s' % path)
    _, _, _, _, _, hash_offset, block_offset, hash_size, block_count = struct.unpack('<4sIIHHIIII', header)

    def table(offset, count, name):
        archive.seek(offset)
        return pack_assets._table_entries(archive.read(count * 16), 0, count, pack_assets.hash_string(name, 3))

    files = {(e[0], e[1]): e[3] for e in table(hash_offset, hash_size, '(hash table)') if e[3] < block_count}
    blocks = table(block_offset, block_count, '(block table)')

    def read(name):
        index = files.get((pack_assets.hash_string(name, 1), pack_assets.hash_string(name, 2)))
        if index is None:
            return None
        offset, packed, size, flags = blocks[index]
        if packed != size or flags & 0x00010300:
            sys.exit('%s is compressed or encrypted in the archive; extract the folders and pack those' % name)
        archive.seek(offset)
        return archive.read(size)
    return read


def folder_reader(path):
    def read(name):
        local = os.path.join(path, *name.split('\\')[2:])  # without data\orbs_v1
        if not os.path.isfile(local):
            return None
        with open(local, 'rb') as f:
            return f.read()
    return read


def pack(name, read):
    frames = []
    for i in range(1, FRAMES + 1):
        png = read('data\\orbs_v1\\%s\\%04d.png' % (name, i))
        if png is None:
            if i == 1:
                return None
            sys.exit('%s: frame %04d.png is missing' % (name, i))
        if png[:16] != PNG_START or struct.unpack('>II', png[16:24]) != (SIZE, SIZE):
            sys.exit('%s: %04d.png is not a %dx%d PNG' % (name, i, SIZE, SIZE))
        frames.append(png)
    offsets = [16 + 4 * (FRAMES + 1)]
    for png in frames:
        offsets.append(offsets[-1] + len(png))
    return b''.join([struct.pack('<4s3I', b'ORB1', FRAMES, SIZE, SIZE), struct.pack('<%dI' % len(offsets), *offsets)] + frames)


def main():
    parser = argparse.ArgumentParser(description='Pack the animated life / mana orbs into one .orb file per set.')
    parser.add_argument('source', help='TH_base.mor / TH4data.mor, or a folder with the set folders in it')
    parser.add_argument('-o', '--output', default='.', help='folder to write data/orbs_v1/<set>.orb to (default: .)')
    args = parser.parse_args()

    read = folder_reader(args.source) if os.path.isdir(args.source) else archive_reader(args.source)
    out = os.path.join(args.output, 'data', 'orbs_v1')
    written = 0
    for name in SETS:
        data = pack(name, read)
        if data is None:
            print('%s: not in the source, skipped' % name)
            continue
        os.makedirs(out, exist_ok=True)
        path = os.path.join(out, name + '.orb')
        with open(path, 'wb') as f:
            f.write(data)
        print('%s: %d frames, %.1f MB' % (path, FRAMES, len(data) / 1048576.0))
        written += 1
    if not written:
        sys.exit('no orb frames found in: %s' % args.source)


if __name__ == '__main__':
    main()
