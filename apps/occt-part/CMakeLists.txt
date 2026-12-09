cmake_minimum_required(VERSION 3.22)
project(occt_part LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Gui OpenGL)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(DEPS_PREFIX "" CACHE PATH "Android dependency prefix")
set(LIBDIR "${DEPS_PREFIX}/lib")

set(OCCT_LIBS TKernel TKMath TKG2d TKG3d TKGeomBase TKBRep TKGeomAlgo TKTopAlgo TKPrim TKBO TKBool TKFillet TKMesh TKShHealing)
set(direct "")
foreach(l ${OCCT_LIBS})
  list(APPEND direct "${LIBDIR}/lib${l}.so")
endforeach()
list(APPEND direct "${LIBDIR}/libCoin.so" "${LIBDIR}/libGL.so")

# Every library from the prefix that these need, recursively, goes into the APK.
set(READELF "${ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf")
set(roots "")
foreach(f ${direct})
  get_filename_component(n "${f}" NAME)
  list(APPEND roots "${n}")
endforeach()
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/so-closure.py" "${READELF}" "${LIBDIR}" ${roots}
  OUTPUT_VARIABLE APK_LIBS COMMAND_ERROR_IS_FATAL ANY)
message(STATUS "Packaging: ${APK_LIBS}")

qt_add_executable(occt_part main.cpp)
target_include_directories(occt_part PRIVATE "${DEPS_PREFIX}/include" "${DEPS_PREFIX}/include/opencascade")
target_link_libraries(occt_part PRIVATE Qt6::Gui Qt6::OpenGL ${direct})

set_target_properties(occt_part PROPERTIES
    QT_ANDROID_PACKAGE_NAME "org.freecadandroid.occtpart"
    QT_ANDROID_APP_NAME "OCCT part test"
    QT_ANDROID_MIN_SDK_VERSION 29
    QT_ANDROID_TARGET_SDK_VERSION 35
    QT_ANDROID_EXTRA_LIBS "${APK_LIBS}")
