#!/usr/bin/env python3
"""Rewrite an APK with native libraries and assets deflate-compressed.

usage: compress-apk.py IN.apk OUT.apk
Recent Android Gradle plugins store lib/*.so uncompressed. That only works when the manifest
allows it; with android:extractNativeLibs="true" compressed libraries are fine and the APK is
much smaller. resources.arsc stays stored (Android 11+ requires it). Zipalign and sign after.
"""
import sys, zipfile

src, dst = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(src) as zin, zipfile.ZipFile(dst, "w") as zout:
    for info in zin.infolist():
        data = zin.read(info.filename)
        if info.filename.startswith("META-INF/"):
            continue  # old signature, re-signed afterwards
        keep_stored = info.filename == "resources.arsc"
        ct = zipfile.ZIP_STORED if keep_stored else zipfile.ZIP_DEFLATED
        zi = zipfile.ZipInfo(info.filename, date_time=info.date_time)
        zi.compress_type = ct
        zi.external_attr = info.external_attr
        zout.writestr(zi, data, compresslevel=9 if ct == zipfile.ZIP_DEFLATED else None)
