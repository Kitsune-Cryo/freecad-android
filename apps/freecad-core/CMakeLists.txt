cmake_minimum_required(VERSION 3.22)
project(freecad_core LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# FreeCAD's libraries need Qt Core, Xml, Network and Concurrent: linking them gets them deployed.
find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGL Xml Network Concurrent)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(DEPS_PREFIX "" CACHE PATH "Android dependency prefix")
set(PY_SERIES "3.14" CACHE STRING "CPython series")
set(LIBDIR "${DEPS_PREFIX}/lib")
set(FCDIR "${DEPS_PREFIX}/freecad")
set(TOOLS "${CMAKE_CURRENT_SOURCE_DIR}/../../scripts")

set(PKG "${CMAKE_BINARY_DIR}/android-package")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${TOOLS}/make-python-assets.py" "${DEPS_PREFIX}" "${PY_SERIES}" "${PKG}/assets"
                        --freecad "${FCDIR}"
                COMMAND_ERROR_IS_FATAL ANY)
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/fc.py" DESTINATION "${PKG}/assets")
file(GLOB_RECURSE PYMODS "${PKG}/assets/python/*.so" "${PKG}/assets/freecad/lib/*.so")

set(OCCT_LIBS TKernel TKMath TKG2d TKG3d TKGeomBase TKBRep TKGeomAlgo TKTopAlgo TKPrim TKBO TKBool TKFillet TKMesh TKShHealing)
set(direct "")
foreach(l ${OCCT_LIBS})
  list(APPEND direct "${LIBDIR}/lib${l}.so")
endforeach()
list(APPEND direct "${LIBDIR}/libCoin.so" "${LIBDIR}/libGL.so" "${LIBDIR}/libpython${PY_SERIES}.so")

set(READELF "${ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf")
# Qt loads every QT_ANDROID_EXTRA_LIBS entry before main(); if one fails the user only gets
# "fatal error". So Qt preloads only what main() links; FreeCAD and its dependencies go in the
# APK lib dir unlisted and main() dlopens them itself, showing any linker error on screen.
set(roots "")
foreach(f ${direct})
  get_filename_component(n "${f}" NAME)
  list(APPEND roots "${n}")
endforeach()
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${TOOLS}/so-closure.py" "${READELF}" "${LIBDIR}" ${roots}
  OUTPUT_VARIABLE APK_LIBS COMMAND_ERROR_IS_FATAL ANY)
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${TOOLS}/so-closure.py" "${READELF}" "${LIBDIR}:${FCDIR}/lib"
          libFreeCADBase.so libFreeCADApp.so ${PYMODS}
  OUTPUT_VARIABLE LATE_LIBS COMMAND_ERROR_IS_FATAL ANY)
# FreeCAD's Python modules (Part.so, ...) ship as assets; only real lib*.so go in the lib dir.
list(FILTER LATE_LIBS EXCLUDE REGEX "/freecad/lib/[^l/][^/]*\\.so$")
list(REMOVE_ITEM LATE_LIBS ${APK_LIBS})
file(REMOVE_RECURSE "${PKG}/libs")
file(COPY ${LATE_LIBS} DESTINATION "${PKG}/libs/${ANDROID_ABI}")
message(STATUS "Loaded by main(): ${LATE_LIBS}")

# Give the C++ libraries (OCCT, Coin, Boost, Xerces, yaml-cpp, ICU, FreeCAD) DF_1_GLOBAL, so that
# Android merges their weak type_info copies like glibc does (see scripts/set-df1-global.py).
# Not libGL (gl4es exports gl* names that Qt must keep resolving to the system GLES), nor the
# C libraries. Copies are patched; the shared prefix stays untouched.
set(GLOBAL_RE "/lib(TK|FreeCAD|boost_|xerces|yaml-cpp|icu|Coin)[^/]*\\.so$")
set(PATCH "")
set(GDIR "${CMAKE_BINARY_DIR}/global-libs")
file(REMOVE_RECURSE "${GDIR}")
set(apk "")
foreach(f ${APK_LIBS})
  if(f MATCHES "${GLOBAL_RE}")
    file(COPY "${f}" DESTINATION "${GDIR}")
    get_filename_component(n "${f}" NAME)
    list(APPEND apk "${GDIR}/${n}")
    list(APPEND PATCH "${GDIR}/${n}")
  else()
    list(APPEND apk "${f}")
  endif()
endforeach()
set(APK_LIBS ${apk})
foreach(f ${LATE_LIBS})
  if(f MATCHES "${GLOBAL_RE}")
    get_filename_component(n "${f}" NAME)
    list(APPEND PATCH "${PKG}/libs/${ANDROID_ABI}/${n}")
  endif()
endforeach()
file(GLOB fcmods "${PKG}/assets/freecad/lib/*.so")
list(APPEND PATCH ${fcmods})
execute_process(COMMAND "${Python3_EXECUTABLE}" "${TOOLS}/set-df1-global.py" ${PATCH} COMMAND_ERROR_IS_FATAL ANY)
list(LENGTH PATCH npatch)
message(STATUS "DF_1_GLOBAL set on ${npatch} libraries")
message(STATUS "Packaging: ${APK_LIBS}")

add_library(throwtrace SHARED throwtrace.cpp)
target_link_options(throwtrace PRIVATE "LINKER:-z,global")
set_target_properties(throwtrace PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tracer")
target_link_libraries(throwtrace PRIVATE dl)

qt_add_executable(freecad_core main.cpp)
target_include_directories(freecad_core PRIVATE "${DEPS_PREFIX}/include" "${DEPS_PREFIX}/include/opencascade"
                                                "${DEPS_PREFIX}/include/python${PY_SERIES}")
add_dependencies(freecad_core throwtrace)
target_link_libraries(freecad_core PRIVATE Qt6::Widgets Qt6::OpenGL Qt6::Xml Qt6::Network Qt6::Concurrent ${direct})

set_target_properties(freecad_core PROPERTIES
    QT_ANDROID_PACKAGE_NAME "org.freecadandroid.core"
    QT_ANDROID_APP_NAME "FreeCAD core test"
    QT_ANDROID_MIN_SDK_VERSION 29
    QT_ANDROID_TARGET_SDK_VERSION 35
    QT_ANDROID_PACKAGE_SOURCE_DIR "${PKG}"
    QT_ANDROID_EXTRA_LIBS "${CMAKE_BINARY_DIR}/tracer/libthrowtrace.so;${APK_LIBS}")
