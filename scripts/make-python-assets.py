#!/usr/bin/env python3
"""Pack an Android CPython install for an APK's assets.

usage: make-python-assets.py PREFIX SERIES OUTDIR [--site-packages DIR --pyside-modules QtCore,QtGui,...]
Writes OUTDIR/python/stdlib.zip (pure-Python stdlib, stored uncompressed so zipimport
needs no zlib at start-up) and OUTDIR/python/lib-dynload/*.so (extension modules).
With --site-packages, also copies shiboken6 and the listed PySide6 modules to
OUTDIR/python/site-packages (the full PySide6 wheel is ~240 MB, most apps need a few modules).
"""
import argparse, os, shutil, sys, zipfile

ap = argparse.ArgumentParser()
ap.add_argument("prefix"); ap.add_argument("series"); ap.add_argument("out")
ap.add_argument("--site-packages"); ap.add_argument("--pyside-modules", default="QtCore")
ap.add_argument("--freecad", help="FreeCAD install prefix: copies its Python modules and data to OUT/freecad")
a = ap.parse_args()
prefix, series, out = a.prefix, a.series, a.out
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

if a.site_packages:
    site = os.path.join(dst, "site-packages")
    shutil.copytree(os.path.join(a.site_packages, "shiboken6"), os.path.join(site, "shiboken6"),
                    ignore=shutil.ignore_patterns("*.pyi", "__pycache__"))
    src, pdst = os.path.join(a.site_packages, "PySide6"), os.path.join(site, "PySide6")
    os.makedirs(pdst)
    keep = {f"{m}.abi3.so" for m in a.pyside_modules.split(",")}
    for f in os.listdir(src):
        full = os.path.join(src, f)
        if f.endswith(".py") or f in keep:
            shutil.copy(full, pdst)
    if os.path.isdir(os.path.join(src, "support")):
        shutil.copytree(os.path.join(src, "support"), os.path.join(pdst, "support"),
                        ignore=shutil.ignore_patterns("*.pyi", "__pycache__"))
    size = sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(site) for f in fs)
    print(f"site-packages: shiboken6 + PySide6 {a.pyside_modules} ({size // 1024 // 1024} MB)")

if a.freecad:
    fc, fdst = a.freecad, os.path.join(out, "freecad")
    shutil.rmtree(fdst, ignore_errors=True)
    os.makedirs(os.path.join(fdst, "lib"))
    # Python extension modules (FreeCAD.so, Part.so, ...). lib*.so go in the APK lib dir instead.
    for f in os.listdir(os.path.join(fc, "lib")):
        if f.endswith(".so") and not f.startswith("lib"):
            shutil.copy(os.path.join(fc, "lib", f), os.path.join(fdst, "lib", f))
    skip = shutil.ignore_patterns("__pycache__", "Test*", "*Gui*")
    for d in ("Mod", "Ext", os.path.join("share", "Mod")):
        if os.path.isdir(os.path.join(fc, d)):
            shutil.copytree(os.path.join(fc, d), os.path.join(fdst, d), ignore=skip)
    size = sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(fdst) for f in fs)
    print(f"freecad: modules + Mod/Ext/share ({size // 1024 // 1024} MB)")
