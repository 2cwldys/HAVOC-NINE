#!/usr/bin/env python
"""amxx_same.py -- whether two compiled AMX Mod X plugins hold the same program.

    python amxx_same.py <old.amxx> <new.amxx>      exit 0: the same program; 1: different; 2: a file could not be read

amxxpc writes the same bytes for the same source and includes, but an edit to any include the plugin reads (a line added to
ApolloRP_H9Cfg.inc, say) moves the line numbers in its debug information, so a plugin whose program did not change still comes
out as a new file. This compares what runs: each section of the .amxx (one per cell size) is unpacked (zlib) and only the AMX
image is compared, the header, the code, the data and the tables of publics, natives and names, up to the image's own size; the
debug information after it (file names, line numbers, symbols) is left out. build.bat keeps the old binary when they are the same
(docs/SHIP_A_VERSION.txt, "amxxpc and unchanged plugins").
"""
import struct
import sys
import zlib


def images(path):
    data = open(path, 'rb').read()
    magic, version, count = struct.unpack_from('<IHB', data, 0)
    if magic != 0x414D5858:  # 'AMXX'
        raise ValueError('not an .amxx file: ' + path)
    out = []
    at = 7
    for _ in range(count):
        cellsize, disksize, imagesize, memsize, offset = struct.unpack_from('<BIIII', data, at)
        at += 17
        raw = zlib.decompress(data[offset:offset + disksize])
        size = struct.unpack_from('<I', raw, 0)[0]  # the AMX header's own size: the image without the debug information
        out.append((cellsize, raw[:size]))
    return out


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    try:
        a, b = images(sys.argv[1]), images(sys.argv[2])
    except Exception as e:
        print('amxx_same: %s' % e)
        return 2
    if a == b:
        print('amxx_same: the same program')
        return 0
    print('amxx_same: different programs')
    return 1


if __name__ == '__main__':
    sys.exit(main())
