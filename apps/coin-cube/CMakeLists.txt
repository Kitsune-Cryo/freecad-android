cmake_minimum_required(VERSION 3.22)
project(coin_cube LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Gui OpenGL)

# DEPS_PREFIX: the prefix produced by ../../build-deps.sh (build/prefix/arm64-v8a)
set(DEPS_PREFIX "" CACHE PATH "Android dependency prefix")

qt_add_executable(coin_cube main.cpp)
target_include_directories(coin_cube PRIVATE "${DEPS_PREFIX}/include")
target_link_libraries(coin_cube PRIVATE
    Qt6::Gui Qt6::OpenGL
    "${DEPS_PREFIX}/lib/libCoin.so"
    "${DEPS_PREFIX}/lib/libGL.so"
    "${DEPS_PREFIX}/lib/libfreetype.so")

set_target_properties(coin_cube PROPERTIES
    QT_ANDROID_PACKAGE_NAME "org.freecadandroid.coincube"
    QT_ANDROID_APP_NAME "Coin3D test"
    QT_ANDROID_MIN_SDK_VERSION 29
    QT_ANDROID_TARGET_SDK_VERSION 35
    QT_ANDROID_EXTRA_LIBS "${DEPS_PREFIX}/lib/libCoin.so;${DEPS_PREFIX}/lib/libGL.so;${DEPS_PREFIX}/lib/libfreetype.so")
