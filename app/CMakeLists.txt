# SPDX-License-Identifier: MIT
# PodBerry (BB10 player for podcasts and audiobooks).
# Built in CI with ghcr.io/xiazy/blackberry10-toolchain (bb10-build, BB10_CONFIGURATION=Device-CMake).
cmake_minimum_required(VERSION 3.20)
project(podberry LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/arm/o.le-v7-g")
include(BB10Qt4)

qt4_wrap_cpp(MOC_SOURCES src/Player.h)
add_executable(podberry src/main.cpp src/Player.cpp src/PlayUtil.cpp ${MOC_SOURCES})
target_include_directories(podberry PRIVATE src)
target_link_libraries(podberry PRIVATE
    bbcascades bbmultimedia bbsystem bb QtDeclarative QtScript QtSvg QtSql QtXmlPatterns QtGui QtNetwork QtCore)
