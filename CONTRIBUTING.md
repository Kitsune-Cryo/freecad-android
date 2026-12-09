# Contributing

Thanks for helping! This is a long project; small, focused contributions move it forward.

## Where to start

1. Pick an unchecked item in [docs/ROADMAP.md](docs/ROADMAP.md), or an issue labelled `good first issue`.
2. Comment on the issue so nobody works on the same thing twice.
3. Open a pull request early, even as a draft.

## Adding a dependency recipe

1. Add the version and URL to `deps/versions.env`.
2. Copy an existing recipe (`deps/fmt.sh` is the simplest) to `deps/<name>.sh`.
3. Use `"${CMAKE_ANDROID[@]}"` for CMake projects so ABI, API level, STL and prefix stay consistent.
4. Add the recipe name to the `ORDER` list in `build-deps.sh`, after its own dependencies.
5. Run `./build-deps.sh <name>` locally, or push and let CI build it.
6. In the pull request, note the options you disabled and why.

## Patches to upstream projects

Keep them in `patches/<name>/NNNN-description.patch`, as small as possible, and tell us whether they could go upstream. The goal is to need as few patches as possible.

## Testing on a device

Anything that runs on hardware should say which device, Android version and GPU it was tested on.

## Language

Issues and code in English so the wider FreeCAD community can follow. Questions in French are welcome too.
