#!/usr/bin/env bash
# Eigen: header-only linear algebra, used by FreeCAD's sketch solver.
source "$(dirname "$0")/../scripts/env.sh"
src=$(fetch eigen "$EIGEN_URL" "${EIGEN_SHA256:-}")
cmake_build eigen "$EIGEN_VERSION" "$src" \
  -DBUILD_TESTING=OFF -DEIGEN_BUILD_DOC=OFF -DEIGEN_BUILD_PKGCONFIG=ON
