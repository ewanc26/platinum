#!/usr/bin/env python3
"""Check the memory partition in a built application.

    tools/check-partition.py APP.bin PREFERRED_KIB MINIMUM_KIB

APP.bin is a MacBinary file. Its resource fork must hold exactly one 'SIZE'
resource, ID -1, with those two numbers (docs/adr/0014-application-partition.md).
"""

import struct
import sys


def size_resources(path):
    with open(path, "rb") as handle:
        data = handle.read()
    data_length = struct.unpack(">I", data[83:87])[0]
    fork = data[128 + (data_length + 127) // 128 * 128:]
    data_offset, map_offset = struct.unpack(">II", fork[:8])
    resource_map = fork[map_offset:]
    types = resource_map[struct.unpack(">H", resource_map[24:26])[0]:]
    found = []
    for index in range(struct.unpack(">H", types[:2])[0] + 1):
        kind, count, refs = struct.unpack(">4sHH", types[2 + 8 * index:10 + 8 * index])
        if kind != b"SIZE":
            continue
        for item in range(count + 1):
            entry = types[refs + 12 * item:refs + 12 * item + 12]
            resource_id = struct.unpack(">h", entry[:2])[0]
            body = data_offset + int.from_bytes(entry[5:8], "big") + 4
            preferred, minimum = struct.unpack(">II", fork[body + 2:body + 10])
            found.append((resource_id, preferred, minimum))
    return found


def main(argv):
    if len(argv) != 4:
        sys.exit(__doc__)
    wanted = [(-1, int(argv[2]) * 1024, int(argv[3]) * 1024)]
    found = size_resources(argv[1])
    if found != wanted:
        sys.exit("%s: SIZE is %s, expected %s (id, preferred, minimum)" % (argv[1], found, wanted))
    print("ok: %s asks for %s KiB, at least %s KiB" % (argv[1], argv[2], argv[3]))


if __name__ == "__main__":
    main(sys.argv)
