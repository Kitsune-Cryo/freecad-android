#!/usr/bin/env bash
# Build dependency recipes for Android in dependency order.
# Usage: ./build-deps.sh            build everything
#        ./build-deps.sh fmt occt   build only these recipes
set -euo pipefail
cd "$(dirname "$0")"

ORDER=(eigen fmt yaml-cpp freetype harfbuzz xerces occt boost gl4es coin python pyside icu freecad)

if [[ $# -gt 0 ]]; then
  todo=("$@")
else
  todo=("${ORDER[@]}")
fi

for r in "${todo[@]}"; do
  if [[ ! -f "deps/$r.sh" ]]; then
    echo "unknown recipe: $r (known: ${ORDER[*]})" >&2
    exit 1
  fi
  bash "deps/$r.sh"
done

echo
echo "Done. Prefix: build/prefix/${ABI:-arm64-v8a}"
