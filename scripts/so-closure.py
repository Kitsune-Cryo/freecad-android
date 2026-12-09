#!/usr/bin/env python3
"""Print the ';'-separated list of shared libraries from LIBDIR needed by the given ones (recursive).

usage: so-closure.py READELF LIBDIR libA.so [libB.so ...]
Used by the test apps to package every dependency into the APK.
"""
import os, re, subprocess, sys

readelf, libdir, roots = sys.argv[1], sys.argv[2], sys.argv[3:]
seen, todo = [], list(roots)
extra = []  # roots given as paths outside LIBDIR: scanned for NEEDED, not listed themselves
for r in list(todo):
    if "/" in r:
        todo.remove(r)
        out = subprocess.run([readelf, "-d", r], capture_output=True, text=True, check=True).stdout
        todo += re.findall(r"\(NEEDED\)\s+Shared library: \[([^\]]+)\]", out)
while todo:
    name = todo.pop(0)
    path = os.path.join(libdir, name)
    if name in seen or not os.path.exists(path):
        continue
    seen.append(name)
    out = subprocess.run([readelf, "-d", path], capture_output=True, text=True, check=True).stdout
    todo += re.findall(r"\(NEEDED\)\s+Shared library: \[([^\]]+)\]", out)
print(";".join(os.path.join(libdir, n) for n in seen), end="")
