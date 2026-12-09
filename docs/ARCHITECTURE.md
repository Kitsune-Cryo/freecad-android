# Architecture and decisions

## Target

- ABI: `arm64-v8a` only (almost every current tablet)
- Minimum Android API: **29** (Android 10). Coin3D's EGL backend needs the EGL 1.5 entry points (`eglGetPlatformDisplay`…) that Android exports from API 29. Bionic also has `iconv` from API 28.
- NDK: r26 or newer. CI uses the latest NDK on GitHub's `ubuntu-24.04` runners (r30 as of December 2026)
- STL: `c++_shared` (Qt for Android uses it, every library must agree)
- Upstream target: FreeCAD 1.1 / 26.x with Qt 6

## Layout

```
scripts/env.sh        toolchain variables and helpers, sourced by every recipe
scripts/fetch.sh      download + extract a source archive (optional SHA-256)
deps/versions.env     one place for all versions and URLs
deps/<name>.sh        one recipe per library, idempotent
build-deps.sh         runs recipes in dependency order
build/src/            downloaded sources (ignored by git)
build/work/<name>/    build trees (ignored)
build/prefix/<abi>/   install prefix shared by all recipes (ignored)
```

A recipe must:

1. `source scripts/env.sh`
2. fetch its source with `fetch`
3. configure with `"${CMAKE_ANDROID[@]}"` so every library gets the same ABI, API, STL and prefix
4. install into `$PREFIX`
5. write a stamp file so a second run is skipped

## Graphics strategy

Coin3D uses the desktop OpenGL API (immediate mode, fixed function in places). Android only provides OpenGL ES and Vulkan. Options:

| Option | How | Pros | Cons |
|---|---|---|---|
| gl4es | Library that implements desktop GL 2.1 on top of GLES 2/3 | Proven on Android (used to run Minecraft Java Edition), small | Not every GL path is covered, some overhead |
| Mesa Zink | Desktop GL implemented on Vulkan | Wide GL coverage | Larger, depends on the device's Vulkan driver quality |
| Port Coin3D to GLES | Rewrite rendering paths | Best long-term | Large effort, affects upstream Coin3D |

Start with gl4es because it is the smallest step to a first image.

## Python

CPython 3.13 lists Android as a supported platform (PEP 738), with an official build script for the NDK. FreeCAD embeds Python and many workbenches are Python. PySide6 is required by large parts of the GUI and is the riskiest Python piece.

## Licenses

FreeCAD is LGPL-2.1-or-later. Qt is used under LGPL-3 (dynamic linking, which `androiddeployqt` does). OCCT is LGPL-2.1 with exception. Coin3D is BSD-3. gl4es is MIT. Each release APK must ship the license texts and point to the exact sources.

## Android pitfalls found on devices

- **Tagged heap pointers.** Android 11+ tags native heap pointers in the top byte (`0xB4…`). An address passed to Python as an integer overflows `shiboken6.wrapInstance` whether it is sent signed or unsigned. Look objects up through Qt instead (`QApplication.allWidgets()`, `findChild`), or set `android:allowNativeHeapPointerTagging="false"` in the manifest. FreeCAD's own C++ wrappers (`Gui/PythonWrapper`) build PySide objects from C++ pointers directly and are not affected, but Python scripts that round-trip addresses through `int` are.
- **Uncompressed native libraries.** Recent Android Gradle plugins store `lib/*.so` uncompressed (`extractNativeLibs=false`): APKs are 2–3× larger but install without extracting.
- **OpenGL views in widget apps.** A `QOpenGLWindow` embedded with `QWidget::createWindowContainer` works with Coin3D over gl4es; `QOpenGLWidget` is still being tested.

## FreeCAD 26.3 build notes (no GUI)

- `find_package(ICU uc i18n)` is unconditional: ICU is built from source (`deps/icu.sh`), its libraries renamed to unversioned sonames.
- Qt LinguistTools is only looked up with `BUILD_GUI=ON`, but `src/App` calls `qt_add_translation()`: loaded through `CMAKE_PROJECT_INCLUDE` (`patches/freecad/project-include.cmake`).
- Qt for Android's `rcc` has no zstd: `-DFREECAD_RCC_COMPRESSION_ALGO=zlib`.
- `-lpthread` is linked on Unix; Android has pthreads in libc: an empty `libpthread.a` stub.
- Spreadsheet requires Draft in 26.x; left out of the first build.
- Part includes FreeType and HarfBuzz headers even with `FREECAD_USE_FREETYPE=OFF`: HarfBuzz is built (amalgamated, `deps/harfbuzz.sh`) and FreeType support turned on.
