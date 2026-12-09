#!/usr/bin/env python3
"""Pack an Android CPython install for an APK's assets.

usage: make-python-assets.py PREFIX SERIES OUTDIR
Writes OUTDIR/python/stdlib.zip (pure-Python stdlib, stored uncompressed so zipimport
needs no zlib at start-up) and OUTDIR/python/lib-dynload/*.so (extension modules).
"""
import os, shutil, sys, zipfile

prefix, series, out = sys.argv[1], sys.argv[2], sys.argv[3]
lib = os.path.join(prefix, "lib", f"python{series}")
SKIP = {"test", "tests", "idlelib", "tkinter", "turtledemo", "ensurepip", "lib2to3",
        "pydoc_data", "__pycache__", "site-packages", "lib-dynload", "venv"}
dst = os.path.join(out, "python")
shutil.rmtree(dst, ignore_errors=True)
os.makedirs(os.path.join(dst, "lib-dynload"))

n = 0
with zipfile.ZipFile(os.path.join(dst, "stdlib.zip"), "w", zipfile.ZIP_STORED) as z:
    for root, dirs, files in os.walk(lib):
        dirs[:] = [d for d in dirs if d not in SKIP and not d.startswith("config-")]
        for f in files:
            if f.endswith((".pyc", ".exe")):
                continue
            full = os.path.join(root, f)
            z.write(full, os.path.relpath(full, lib))
            n += 1
mods = 0
for f in os.listdir(os.path.join(lib, "lib-dynload")):
    if f.endswith(".so"):
        shutil.copy(os.path.join(lib, "lib-dynload", f), os.path.join(dst, "lib-dynload", f))
        mods += 1
print(f"stdlib.zip: {n} files, lib-dynload: {mods} modules")
