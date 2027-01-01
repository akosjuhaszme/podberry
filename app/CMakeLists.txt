# SPDX-License-Identifier: MIT
# PodBerry (BB10 player for podcasts and audiobooks).
# Built in CI with ghcr.io/xiazy/blackberry10-toolchain (bb10-build, BB10_CONFIGURATION=Device-CMake).
cmake_minimum_required(VERSION 3.20)
project(podberry LANGUAGES C CXX)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/arm/o.le-v7-g")
include(BB10Qt4)

# Mbed TLS (Apache-2.0), fetched by .github/scripts/fetch-mbedtls.sh into 3rdparty/mbedtls (pinned tag).
# BB10's system TLS cannot talk to many current servers; this gives TLS 1.2 + 1.3.
set(MBEDTLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/mbedtls")
if(NOT EXISTS "${MBEDTLS_DIR}/library/ssl_tls.c")
    message(FATAL_ERROR "Mbed TLS missing: run .github/scripts/fetch-mbedtls.sh")
endif()
file(GLOB MBEDTLS_SOURCES "${MBEDTLS_DIR}/library/*.c")
add_library(mbedtls_bundled STATIC ${MBEDTLS_SOURCES})
# Feeds and downloads run in two threads: Mbed TLS then needs its own locks.
target_compile_definitions(mbedtls_bundled PUBLIC MBEDTLS_THREADING_C MBEDTLS_THREADING_PTHREAD)
target_include_directories(mbedtls_bundled PUBLIC "${MBEDTLS_DIR}/include" PRIVATE "${MBEDTLS_DIR}/library")

qt4_wrap_cpp(MOC_SOURCES src/Player.h src/Podcasts.h src/NetWorker.h src/BackgroundTimer.h src/Importer.h src/Feedback.h)
# Shared by the app and its background program.
add_library(feedcore STATIC src/Feed.cpp src/Http.cpp src/SocketConnect.cpp src/HttpUtil.cpp src/PlayUtil.cpp)
target_include_directories(feedcore PUBLIC src)
target_link_libraries(feedcore PUBLIC mbedtls_bundled)

add_executable(podberry src/main.cpp src/Player.cpp src/Podcasts.cpp src/NetWorker.cpp src/Cover.cpp
    src/BackgroundTimer.cpp src/DownloadRules.cpp src/Importer.cpp src/Feedback.cpp src/LogScrub.cpp src/Network.cpp src/Shuffle.cpp src/Opml.cpp ${MOC_SOURCES})
target_link_libraries(podberry PRIVATE feedcore
    bbcascades bbcascadespickers bbmultimedia bbdevice bbplatform bbsystem bbdata bb QtDeclarative QtScript QtSvg QtSql QtXmlPatterns QtGui QtNetwork bps socket QtCore)

qt4_wrap_cpp(HEADLESS_MOC src/HeadlessRunner.h src/EpisodeCheck.h)
add_executable(podberry-headless src/headless.cpp src/HeadlessRunner.cpp src/EpisodeCheck.cpp src/NewEpisodes.cpp ${HEADLESS_MOC})
target_link_libraries(podberry-headless PRIVATE feedcore
    bbplatform bbsystem bbdata bb QtDeclarative QtScript QtSvg QtSql QtXmlPatterns QtGui QtNetwork socket QtCore)
