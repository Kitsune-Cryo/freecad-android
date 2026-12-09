cmake_minimum_required(VERSION 3.22)
project(pyside_panel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGLWidgets)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(DEPS_PREFIX "" CACHE PATH "Android dependency prefix")
set(PY_SERIES "3.14" CACHE STRING "CPython series")
set(LIBDIR "${DEPS_PREFIX}/lib")
set(SITE "${DEPS_PREFIX}/site-packages")
set(TOOLS "${CMAKE_CURRENT_SOURCE_DIR}/../../scripts")

# Assets: stdlib zip, extension modules, and only the PySide6 modules this app uses.
set(PKG "${CMAKE_BINARY_DIR}/android-package")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${TOOLS}/make-python-assets.py" "${DEPS_PREFIX}" "${PY_SERIES}" "${PKG}/assets"
                        --site-packages "${SITE}" --pyside-modules QtCore,QtGui,QtWidgets
                COMMAND_ERROR_IS_FATAL ANY)
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/panel.py" DESTINATION "${PKG}/assets")
file(GLOB_RECURSE PYMODS "${PKG}/assets/python/*.so")

set(OCCT_LIBS TKernel TKMath TKG2d TKG3d TKGeomBase TKBRep TKGeomAlgo TKTopAlgo TKPrim TKBO TKBool TKFillet TKMesh TKShHealing)
set(direct "")
foreach(l ${OCCT_LIBS})
  list(APPEND direct "${LIBDIR}/lib${l}.so")
endforeach()
list(APPEND direct "${LIBDIR}/libCoin.so" "${LIBDIR}/libGL.so" "${LIBDIR}/libpython${PY_SERIES}.so")

set(READELF "${ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf")
set(roots "")
foreach(f ${direct})
  get_filename_component(n "${f}" NAME)
  list(APPEND roots "${n}")
endforeach()
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${TOOLS}/so-closure.py" "${READELF}" "${LIBDIR}" ${roots} ${PYMODS}
  OUTPUT_VARIABLE APK_LIBS COMMAND_ERROR_IS_FATAL ANY)
# Shiboken/PySide runtime libraries are NEEDED by the binding modules: they go in the APK lib dir.
list(APPEND APK_LIBS "${SITE}/shiboken6/libshiboken6.abi3.so" "${SITE}/PySide6/libpyside6.abi3.so")
message(STATUS "Packaging: ${APK_LIBS}")

qt_add_executable(pyside_panel main.cpp)
target_include_directories(pyside_panel PRIVATE "${DEPS_PREFIX}/include" "${DEPS_PREFIX}/include/opencascade"
                                                "${DEPS_PREFIX}/include/python${PY_SERIES}")
target_link_libraries(pyside_panel PRIVATE Qt6::Widgets Qt6::OpenGLWidgets ${direct})

set_target_properties(pyside_panel PROPERTIES
    QT_ANDROID_PACKAGE_NAME "org.freecadandroid.pysidepanel"
    QT_ANDROID_APP_NAME "PySide panel test"
    QT_ANDROID_MIN_SDK_VERSION 29
    QT_ANDROID_TARGET_SDK_VERSION 35
    QT_ANDROID_PACKAGE_SOURCE_DIR "${PKG}"
    QT_ANDROID_EXTRA_LIBS "${APK_LIBS}")
