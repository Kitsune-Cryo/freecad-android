---
name: Port a dependency
about: Cross-compile one library for Android arm64
labels: dependency
---

**Library and version:**

**Needed by:** (FreeCAD module or another dependency)

**Build system:** CMake / autotools / b2 / other

**Known Android issues:**

**Done when:**
- [ ] `deps/<name>.sh` recipe added and listed in `build-deps.sh`
- [ ] CI builds it for arm64-v8a
- [ ] Disabled options documented in the recipe
