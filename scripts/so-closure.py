#!/usr/bin/env python3
"""Print the ';'-separated list of shared libraries from LIBDIR needed by the given ones (recursive).

usage: so-closure.py READELF LIBDIR[:LIBDIR...] libA.so [libB.so ...]
Used by the test apps to package every dependency into the APK.
"""
import os, re, subprocess, sys

readelf, libdirs, roots = sys.argv[1], sys.argv[2].split(":"), sys.argv[3:]


def find(name):
    for d in libdirs:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return p
    return None

seen, todo = [], list(roots)
extra = []  # roots given as paths outside LIBDIR: scanned for NEEDED, not listed themselves
for r in list(todo):
    if "/" in r:
        todo.remove(r)
        out = subprocess.run([readelf, "-d", r], capture_output=True, text=True, check=True).stdout
        todo += re.findall(r"\(NEEDED\)\s+Shared library: \[([^\]]+)\]", out)
while todo:
    name = todo.pop(0)
    path = find(name)
    if name in seen or path is None:
        continue
    seen.append(name)
    out = subprocess.run([readelf, "-d", path], capture_output=True, text=True, check=True).stdout
    todo += re.findall(r"\(NEEDED\)\s+Shared library: \[([^\]]+)\]", out)
print(";".join(find(n) for n in seen), end="")
