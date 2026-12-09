# Roadmap

Each phase ends with something that can be checked by CI or on a device. Items marked **good first issue** are self-contained.

## Phase 0: Infrastructure ✅

- [x] NDK toolchain setup (`scripts/env.sh`), arm64-v8a, API 29
- [x] Recipe system (`deps/*.sh`, `build-deps.sh`)
- [x] GitHub Actions workflow building all recipes and publishing the prefix as an artifact
- [x] Cache the prefix between CI runs (kept even when a recipe fails)
- [ ] Pin SHA-256 checksums for every source archive (**good first issue**)

## Phase 1: C/C++ dependencies (in progress)

Goal: every non-graphical library FreeCAD links to, built for arm64-v8a.

- [x] FreeType 2.13.x
- [x] Xerces-C 3.2.x (no network, in-memory messages)
- [x] OpenCASCADE 7.8.x (no Draw/Tcl, GLES2, one-line fix for FreeType 2.13.3)
- [x] Eigen 3.4 (headers)
- [x] fmt 11
- [x] yaml-cpp 0.8
- [x] Boost 1.86: compiled `program_options`, `regex`, `thread`, `date_time` (from FreeCAD's `SetupBoost.cmake`) plus header-only libraries
- [ ] Check the header-only Boost list against every `#include <boost/...>` in FreeCAD (**good first issue**)
- [ ] ICU or confirm it is not needed
- [x] Smoke test on a device: `apps/occt-part` builds the tutorial plate with OCCT (box, fillets, boolean cut), meshes it and shows it with Coin3D, smoothly on an Oppo Find N5

## Phase 2: Graphics (the hard part)

Goal: Coin3D renders a scene in an Android window.

- [x] Build gl4es for Android and expose desktop GL 2.1 headers
- [x] Build Coin3D (master, EGL backend) against gl4es
- [x] `apps/coin-cube`: Qt test app rendering a Coin3D scene, built and signed as an APK by CI (latest on the `builds` branch)
- [x] First device run of `coin-cube`: renders and animates smoothly on an Oppo Find N5 (Snapdragon 8 Elite, Adreno 830), 9 December 2026
- [x] Same tests on a Galaxy Tab S8+ (Snapdragon 8 Gen 1, Adreno 730), including Samsung DeX desktop mode
- [ ] Tests on non-Qualcomm GPUs (Mali, PowerVR) (**help wanted**)
- [ ] Coin3D extensions: make Coin resolve GL functions through gl4es, not EGL (likely needed at runtime)
- [ ] Alternative track: Mesa Zink (OpenGL over Vulkan), compare stability and speed
- [ ] Minimal Qt 6 app showing a Coin3D scene through Quarter (FreeCAD bundles Quarter)
- [ ] Decision record: gl4es vs Zink

## Phase 3: Python

- [x] CPython 3.13.18 for Android, built with CPython's own `Android/android.py`
- [x] Embed CPython in a Qt Android app, run a script: `apps/py-part` (stdlib as a zip in the APK assets, a C++ `part` module calling OCCT, the script builds and shows a part). Works on Oppo Find N5
- [x] Shiboken6 / PySide6 for Android: the official 6.12.1 Android wheels (abi3, linked to CPython 3.14) work. `apps/pyside-panel`: a Python task panel with PySide6 widgets rebuilds an OCCT part live, on an Oppo Find N5 folded and unfolded (touch sliders, compact layout for narrow screens)
- [ ] `QOpenGLWidget` with Coin3D over gl4es (the `QOpenGLWindow` + `createWindowContainer` path works)
- [ ] pivy (SWIG bindings for Coin3D)

## Phase 4: Minimal FreeCAD

Goal: FreeCAD starts on a tablet with Part, Part Design, Sketcher and Spreadsheet.

- [ ] CMake toolchain wrapper for FreeCAD with `BUILD_FEM=OFF`, `BUILD_CAM=OFF`, `BUILD_BIM=OFF`, `BUILD_TECHDRAW=OFF` and the rest of the optional workbenches off
- [ ] Patches needed in FreeCAD sources, kept small and upstreamable
- [ ] Package with `androiddeployqt`: Python stdlib, `Mod/` files and resources as assets
- [ ] First launch on a real device

## Phase 5: Tablet usability

- [ ] Open and save through the Android file picker (Storage Access Framework)
- [ ] Default to the Gesture navigation style (touch gestures)
- [ ] UI scale and toolbar size for touch, stylus support
- [ ] Performance pass on mid-range tablets

## Phase 6: Distribution

- [ ] Signed release APKs on GitHub Releases
- [ ] F-Droid / IzzyOnDroid submission
- [ ] Track upstream releases (three per year)

## Coordination

Before Phase 4, present the project on the FreeCAD forum to align with upstream and avoid divergent patches.
