#!/usr/bin/env bash
# Boost: FreeCAD needs the compiled components program_options, regex, thread, date_time
# (cMake/FreeCAD_Helpers/SetupBoost.cmake) plus many header-only libraries.
# Built with Boost's own CMake support. Header-only libraries are listed so their headers are installed.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch boost "$BOOST_URL" "${BOOST_SHA256:-}")
LIBS="program_options;regex;thread;date_time"
LIBS+=";algorithm;any;bimap;core;dynamic_bitset;format;functional;geometry;graph;interprocess"
LIBS+=";lexical_cast;math;multi_index;optional;polygon;property_tree;ptr_container;range"
LIBS+=";signals2;smart_ptr;tokenizer;tuple;uuid;variant;unordered;lambda;logic;foreach;scope_exit"
cmake_build boost "$BOOST_VERSION" "$src" \
  -DBOOST_INCLUDE_LIBRARIES="$LIBS" \
  -DBOOST_INSTALL_LAYOUT=system \
  -DBOOST_ENABLE_PYTHON=OFF -DBOOST_ENABLE_MPI=OFF \
  -DBUILD_TESTING=OFF

# FreeCAD includes many header-only Boost libraries (iostreams filters, etc.) beyond the list above.
# Install every library's headers so nothing is missing; only the compiled ones above are built.
if [[ ! -f "$PREFIX/include/boost/.all-headers" ]]; then
  for inc in "$src"/libs/*/include "$src"/libs/numeric/*/include; do
    if [[ -d "$inc/boost" ]]; then cp -rn "$inc/boost" "$PREFIX/include/"; fi
  done
  touch "$PREFIX/include/boost/.all-headers"
fi
