#!/usr/bin/env python3
"""Pack loose asset files into TH_ns_assets.mor, the submod's own archive.

The game opens TH_ns_assets.mor (if it is there) next to TH4data.mor, with a higher
priority, so any file in it replaces or adds to the game's own data
(src/Windows.cpp, OpenGameArchives). The archive is a plain MPQ v1 like
TH4data.mor: files stored uncompressed, with a (listfile), so MPQ editors show the folders
and file names (the archive itself keeps only hashes of them).

Usage (from the repo root):
    python tools/pack_assets.py                      # assets/TH_ns_assets -> TH_ns_assets.mor
    python tools/pack_assets.py -o "C:/Games/TH4/TH_ns_assets.mor"
    python tools/pack_assets.py assets/TH_ns_assets my_own_assets -o TH_ns_assets.mor

Every input folder is walked and each file goes into the archive under its path
relative to that folder, with backslashes: assets/TH_ns_assets/PlrGFX/Warrior/x.CL2
becomes PlrGFX\\Warrior\\x.CL2. With several folders a later one wins when the same
name is in both, so your own files can override the ones from the repo.

Needs only Python 3 (no StormLib). The written archive is read back and checked
file by file before the script reports success.
"""
import argparse
import os
import struct
import sys

MPQ_FILE_EXISTS = 0x80000000
HASH_EMPTY = 0xFFFFFFFF
SECTOR_SHIFT = 3  # sectors of 512 << 3 = 4096 bytes, like StormLib's default
HEADER_SIZE = 32
LISTFILE = '(listfile)'


def _crypt_table():
    table = [0] * 0x500
    seed = 0x00100001
    for i in range(0x100):
        index = i
        for _ in range(5):
            seed = (seed * 125 + 3) % 0x2AAAAB
            hi = (seed & 0xFFFF) << 16
            seed = (seed * 125 + 3) % 0x2AAAAB
            lo = seed & 0xFFFF
            table[index] = hi | lo
            index += 0x100
    return table


CRYPT = _crypt_table()


def hash_string(name, hash_type):
    seed1, seed2 = 0x7FED7FED, 0xEEEEEEEE
    for ch in name.upper().encode('latin-1'):
        seed1 = (CRYPT[hash_type * 0x100 + ch] ^ (seed1 + seed2)) & 0xFFFFFFFF
        seed2 = (ch + seed1 + seed2 + (seed2 << 5) + 3) & 0xFFFFFFFF
    return seed1


def _crypt(words, key, decrypt):
    seed = 0xEEEEEEEE
    out = []
    for word in words:
        seed = (seed + CRYPT[0x400 + (key & 0xFF)]) & 0xFFFFFFFF
        value = (word ^ (key + seed)) & 0xFFFFFFFF
        plain = value if decrypt else word
        key = ((((~key) << 0x15) + 0x11111111) | (key >> 0x0B)) & 0xFFFFFFFF
        seed = (plain + seed + (seed << 5) + 3) & 0xFFFFFFFF
        out.append(value)
    return out


def _table_bytes(entries, key):
    words = [w for entry in entries for w in entry]
    return struct.pack('<%dI' % len(words), *_crypt(words, key, decrypt=False))


def _table_entries(data, offset, count, key):
    words = struct.unpack_from('<%dI' % (count * 4), data, offset)
    words = _crypt(words, key, decrypt=True)
    return [tuple(words[i:i + 4]) for i in range(0, len(words), 4)]


def collect(folders):
    files = {}  # upper-case archive name -> (archive name, local path)
    for folder in folders:
        if not os.path.isdir(folder):
            sys.exit('not a folder: %s' % folder)
        for root, _, names in os.walk(folder):
            for name in sorted(names):
                path = os.path.join(root, name)
                rel = os.path.relpath(path, folder).replace('/', '\\').replace(os.sep, '\\')
                files[rel.upper()] = (rel, path)
    return [files[k] for k in sorted(files)]


def with_listfile(files):
    """Add the (listfile): one name per line. The game does not need it, MPQ editors do."""
    files = [f for f in files if f[0].lower() != LISTFILE]
    names = sorted((name for name, _ in files), key=str.upper)
    return files + [(LISTFILE, ''.join(name + '\r\n' for name in names).encode('latin-1'))]


def write_archive(out_path, files):
    files = with_listfile(files)
    hash_size = 16
    while hash_size < len(files) * 2:
        hash_size *= 2
    hash_table = [(HASH_EMPTY, HASH_EMPTY, HASH_EMPTY, HASH_EMPTY)] * hash_size
    block_table = []

    tmp_path = out_path + '.tmp'
    with open(tmp_path, 'wb') as out:
        out.write(b'\0' * HEADER_SIZE)
        for index, (name, path) in enumerate(files):
            if isinstance(path, bytes):  # build_lang.py hands over the content itself
                data = path
            else:
                with open(path, 'rb') as src:
                    data = src.read()
            offset = out.tell()
            out.write(data)
            block_table.append((offset, len(data), len(data), MPQ_FILE_EXISTS))
            slot = hash_string(name, 0) % hash_size
            while hash_table[slot][3] != HASH_EMPTY:
                slot = (slot + 1) % hash_size
            # name1, name2, locale (0) | platform (0) << 16, block index
            hash_table[slot] = (hash_string(name, 1), hash_string(name, 2), 0, index)
        hash_offset = out.tell()
        out.write(_table_bytes(hash_table, hash_string('(hash table)', 3)))
        block_offset = out.tell()
        out.write(_table_bytes(block_table, hash_string('(block table)', 3)))
        archive_size = out.tell()
        out.seek(0)
        out.write(struct.pack('<4sIIHHIIII', b'MPQ\x1a', HEADER_SIZE, archive_size, 0, SECTOR_SHIFT,
                              hash_offset, block_offset, hash_size, len(block_table)))
    os.replace(tmp_path, out_path)
    return archive_size


def read_file(archive, name):
    """Look a file up the way Storm does; returns its bytes or None."""
    magic, _, _, _, _, hash_offset, block_offset, hash_size, block_count = struct.unpack_from('<4sIIHHIIII', archive, 0)
    if magic != b'MPQ\x1a':
        raise ValueError('not an MPQ archive')
    hashes = _table_entries(archive, hash_offset, hash_size, hash_string('(hash table)', 3))
    blocks = _table_entries(archive, block_offset, block_count, hash_string('(block table)', 3))
    name1, name2 = hash_string(name, 1), hash_string(name, 2)
    slot = hash_string(name, 0) % hash_size
    for _ in range(hash_size):
        entry = hashes[slot]
        if entry[3] == HASH_EMPTY:
            return None
        if entry[0] == name1 and entry[1] == name2:
            offset, packed, size, flags = blocks[entry[3]]
            if flags != MPQ_FILE_EXISTS or packed != size:
                raise ValueError('%s: unexpected block flags %08x' % (name, flags))
            return archive[offset:offset + size]
        slot = (slot + 1) % hash_size
    return None


def main():
    repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    parser = argparse.ArgumentParser(description='Pack loose files into TH_ns_assets.mor (MPQ v1, uncompressed).')
    parser.add_argument('folders', nargs='*', default=[os.path.join(repo, 'assets', 'TH_ns_assets')],
                        help='folders whose content goes into the archive (default: assets/TH_ns_assets)')
    parser.add_argument('-o', '--output', default='TH_ns_assets.mor', help='archive to write (default: ./TH_ns_assets.mor)')
    args = parser.parse_args()

    files = collect(args.folders)
    if not files:
        sys.exit('no files found in: %s' % ', '.join(args.folders))
    size = write_archive(args.output, files)

    with open(args.output, 'rb') as f:
        archive = f.read()
    for name, path in files:
        with open(path, 'rb') as src:
            if read_file(archive, name) != src.read():
                sys.exit('check failed for %s -- archive is broken' % name)
    print('%s: %d files, %.1f MB, checked OK' % (args.output, len(files), size / 1048576.0))


if __name__ == '__main__':
    main()
