#!/usr/bin/env bash
# yaml-cpp: YAML parser, used by FreeCAD's materials.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch yaml-cpp "$YAMLCPP_URL" "${YAMLCPP_SHA256:-}")
cmake_build yaml-cpp "$YAMLCPP_VERSION" "$src" \
  -DYAML_CPP_BUILD_TESTS=OFF -DYAML_CPP_BUILD_TOOLS=OFF -DYAML_CPP_BUILD_CONTRIB=OFF \
  -DYAML_BUILD_SHARED_LIBS=ON
