cmake_minimum_required(VERSION 3.22)
project(py_part LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Gui OpenGL)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(DEPS_PREFIX "" CACHE PATH "Android dependency prefix")
set(PY_SERIES "3.14" CACHE STRING "CPython series")
set(LIBDIR "${DEPS_PREFIX}/lib")
set(TOOLS "${CMAKE_CURRENT_SOURCE_DIR}/../../scripts")

# APK assets: Python stdlib zip + extension modules + the script.
set(PKG "${CMAKE_BINARY_DIR}/android-package")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${TOOLS}/make-python-assets.py" "${DEPS_PREFIX}" "${PY_SERIES}" "${PKG}/assets"
                COMMAND_ERROR_IS_FATAL ANY)
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/part.py" DESTINATION "${PKG}/assets")
file(GLOB DYNLOAD "${PKG}/assets/python/lib-dynload/*.so")

set(OCCT_LIBS TKernel TKMath TKG2d TKG3d TKGeomBase TKBRep TKGeomAlgo TKTopAlgo TKPrim TKBO TKBool TKFillet TKMesh TKShHealing)
set(direct "")
foreach(l ${OCCT_LIBS})
  list(APPEND direct "${LIBDIR}/lib${l}.so")
endforeach()
string(REPLACE "." "" PYV "${PY_SERIES}")
list(APPEND direct "${LIBDIR}/libCoin.so" "${LIBDIR}/libGL.so" "${LIBDIR}/libpython${PY_SERIES}.so")

set(READELF "${ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf")
set(roots "")
foreach(f ${direct})
  get_filename_component(n "${f}" NAME)
  list(APPEND roots "${n}")
endforeach()
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${TOOLS}/so-closure.py" "${READELF}" "${LIBDIR}" ${roots} ${DYNLOAD}
  OUTPUT_VARIABLE APK_LIBS COMMAND_ERROR_IS_FATAL ANY)
message(STATUS "Packaging: ${APK_LIBS}")

qt_add_executable(py_part main.cpp)
target_include_directories(py_part PRIVATE "${DEPS_PREFIX}/include" "${DEPS_PREFIX}/include/opencascade"
                                           "${DEPS_PREFIX}/include/python${PY_SERIES}")
target_link_libraries(py_part PRIVATE Qt6::Gui Qt6::OpenGL ${direct})

set_target_properties(py_part PROPERTIES
    QT_ANDROID_PACKAGE_NAME "org.freecadandroid.pypart"
    QT_ANDROID_APP_NAME "Python part test"
    QT_ANDROID_MIN_SDK_VERSION 29
    QT_ANDROID_TARGET_SDK_VERSION 35
    QT_ANDROID_PACKAGE_SOURCE_DIR "${PKG}"
    QT_ANDROID_EXTRA_LIBS "${APK_LIBS}")
