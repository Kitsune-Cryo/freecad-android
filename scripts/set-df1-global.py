#!/usr/bin/env python3
"""Set DF_1_GLOBAL in the DT_FLAGS_1 entry of ELF64 little-endian shared libraries, in place.

Why: C++ classes without a key function (inline-only classes, many exception types) get a
weak copy of their type_info in every library that uses them. glibc merges those copies at load
time; Android's linker only does so through libraries in its "global group". When the copies are
not merged, `catch` and `std::any_cast` fail across libraries. A library flagged DF_1_GLOBAL
joins that group, so every library loaded after it binds to the same copy.

usage: set-df1-global.py lib.so [lib.so ...]   (each must already have a DT_FLAGS_1 entry)
"""
import struct
import sys

DT_NULL, DT_FLAGS_1, DF_1_GLOBAL, PT_DYNAMIC = 0, 0x6FFFFFFB, 0x2, 2

for path in sys.argv[1:]:
    with open(path, "r+b") as f:
        data = bytearray(f.read())
        if data[:4] != b"\x7fELF" or data[4] != 2 or data[5] != 1:
            sys.exit(f"{path}: not an ELF64 little-endian file")
        e_phoff, = struct.unpack_from("<Q", data, 0x20)
        e_phentsize, e_phnum = struct.unpack_from("<HH", data, 0x36)
        done = False
        for i in range(e_phnum):
            p = e_phoff + i * e_phentsize
            p_type, = struct.unpack_from("<I", data, p)
            if p_type != PT_DYNAMIC:
                continue
            off, = struct.unpack_from("<Q", data, p + 8)
            size, = struct.unpack_from("<Q", data, p + 32)
            for e in range(off, off + size, 16):
                tag, val = struct.unpack_from("<qQ", data, e)
                if tag == DT_NULL:
                    break
                if tag == DT_FLAGS_1:
                    struct.pack_into("<Q", data, e + 8, val | DF_1_GLOBAL)
                    done = True
        if not done:
            sys.exit(f"{path}: no DT_FLAGS_1 entry")
        f.seek(0)
        f.write(data)
