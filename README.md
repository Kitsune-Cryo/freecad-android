# freecad-android

**Unofficial** effort to build [FreeCAD](https://www.freecad.org) natively for Android tablets (arm64-v8a).

> This project is not affiliated with or endorsed by the FreeCAD project. It is a community experiment.
> Goal: let people with an Android tablet model with the same software, and the same `.FCStd` files, as people on a PC.

**Status: Phase 1, cross-compiling dependencies.** FreeType, Xerces-C, OpenCASCADE, Eigen, fmt, yaml-cpp, Boost, gl4es and Coin3D build for arm64-v8a in CI. **The FreeCAD geometry → display chain runs on Android.** Tested on an Oppo Find N5 (Snapdragon 8 Elite) and a Galaxy Tab S8+ (Snapdragon 8 Gen 1, also in Samsung DeX):

- `apps/coin-cube`: Coin3D renders through gl4es, smoothly
- `apps/occt-part`: a plate built with OpenCASCADE (box, fillets, boolean cut), meshed, and shown with Coin3D
- `apps/py-part`: embedded CPython runs a script that builds the part through a small C++ module calling OpenCASCADE, the way FreeCAD's Part module works
- `apps/pyside-panel`: a task panel written in Python with **PySide6** drives the part live (official Qt for Python Android wheels, CPython 3.14, Qt 6.12)

<img src="docs/img/coin-cube-find-n5.jpg" alt="Coin3D scene running on an Android phone" height="220"> <img src="docs/img/occt-part-find-n5.jpg" alt="OpenCASCADE plate with fillets and holes rendered by Coin3D on Android" height="220"> <img src="docs/img/pyside-panel-find-n5.jpg" alt="PySide6 task panel driving an OpenCASCADE part on Android" height="220"> See the [roadmap](docs/ROADMAP.md).

## Why this is hard (and why it might work)

FreeCAD is C++ and Python on top of Qt, OpenCASCADE and Coin3D. Most of the stack can be cross-compiled with the Android NDK. The known hard parts:

| Component | Role | Android status |
|---|---|---|
| Qt 6 | GUI | Officially supported on Android |
| OpenCASCADE | Geometry kernel | Builds for Android (OCCT ships GLES2 support) |
| Xerces-C, FreeType, Eigen, fmt, yaml-cpp | Support libraries | Plain CMake, expected to cross-compile |
| Boost | Support library | Needs a recipe ([help wanted](docs/ROADMAP.md)) |
| **Coin3D** | 3D scene graph | **Needs desktop OpenGL. Android only has OpenGL ES.** Plan: run it on top of [gl4es](https://github.com/ptitSeb/gl4es) or Mesa Zink |
| CPython | Scripting, many workbenches | Android is a supported platform since CPython 3.13 (PEP 738) |
| PySide6 / Shiboken6 | Python ↔ Qt | Qt for Python has Android deployment, needs evaluation |
| pivy | Python ↔ Coin3D | SWIG bindings, to port after Coin3D |

Details in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Building the dependencies

Requirements: Linux x86_64 host, Android NDK r26+ (r27 recommended), CMake ≥ 3.22, Ninja, curl, tar.

```bash
export ANDROID_NDK_ROOT=/path/to/android-ndk
./build-deps.sh                 # everything, in order
./build-deps.sh freetype occt   # or only some recipes
```

Output goes to `build/prefix/arm64-v8a/` (headers, libraries, CMake config files). The same script runs in GitHub Actions on every push, see [.github/workflows/deps.yml](.github/workflows/deps.yml).

## Contributing

Every phase is split into small issues. Porting one library is a good first contribution. Read [CONTRIBUTING.md](CONTRIBUTING.md).

## License

LGPL-2.1-or-later, like FreeCAD. Each dependency keeps its own license.

---

## Résumé en français

Projet **non officiel** pour faire tourner FreeCAD **en natif** sur les tablettes Android (ARM 64 bits), afin que ceux qui ont une tablette puissent modéliser avec le même logiciel et les mêmes fichiers que sur PC.

**Où on en est :** phase 1, compilation croisée des bibliothèques dont FreeCAD dépend. FreeType, Xerces-C, OpenCASCADE, Eigen, fmt, yaml-cpp, Boost, gl4es et Coin3D compilent pour Android ARM64 dans la CI. **La chaîne géométrie → affichage de FreeCAD tourne sur Android** : testé sur un Oppo Find N5 et une Galaxy Tab S8+ (y compris en mode DeX), Coin3D affiche sa 3D via gl4es, et une plaque construite par OpenCASCADE (congés, perçages) s'affiche de façon fluide, Python embarqué construit une pièce par script, et un panneau PySide6 écrit en Python la modifie en direct.

**Le point dur :** Coin3D, la bibliothèque d'affichage 3D, exige l'OpenGL des PC alors qu'Android n'a que l'OpenGL ES. La piste principale est une couche de traduction (gl4es ou Mesa Zink).

**Contribuer :** chaque phase est découpée en petits tickets. Porter une bibliothèque est une bonne première contribution. Les échanges se font en anglais pour toucher la communauté FreeCAD, mais les questions en français sont bienvenues.
