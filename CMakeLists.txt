cmake_minimum_required(VERSION 3.22)
project(LeviBuildPlus LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT ANDROID)
    message(FATAL_ERROR "LeviBuild+ native mod must be built with the Android NDK toolchain.")
endif()

set(PRELOADER_ANDROID_ROOT
    "${CMAKE_CURRENT_LIST_DIR}/third_party/preloader-android"
    CACHE PATH "Path to LiteLDev/preloader-android")

if(NOT EXISTS "${PRELOADER_ANDROID_ROOT}/include/pl/Config.hpp")
    message(FATAL_ERROR
        "PRELOADER_ANDROID_ROOT must point to a preloader-android checkout. "
        "Missing: ${PRELOADER_ANDROID_ROOT}/include/pl/Config.hpp")
endif()

# Preloader exports these dependency targets for native mods.
add_subdirectory("${PRELOADER_ANDROID_ROOT}" "${CMAKE_BINARY_DIR}/_preloader_android")

add_library(levibuild_geometry STATIC
    core/src/ShapeGenerator.cpp)
target_include_directories(levibuild_geometry PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}/core/include")
target_compile_features(levibuild_geometry PUBLIC cxx_std_20)
set_target_properties(levibuild_geometry PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(ANDROID_ABI)
    set(LEVIBUILD_OUTPUT_ABI "${ANDROID_ABI}")
else()
    set(LEVIBUILD_OUTPUT_ABI "android")
endif()
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY
    "${CMAKE_BINARY_DIR}/out/${LEVIBUILD_OUTPUT_ABI}")

find_library(LEVIBUILD_ANDROID_LOG_LIB log REQUIRED)

add_library(levibuild_plus SHARED
    platform/android/src/LeviBuildMod.cpp
    platform/android/src/BuildMenuUi.cpp
    platform/android/src/WorldPreview.cpp)
set_target_properties(levibuild_plus PROPERTIES OUTPUT_NAME "levibuild_plus")

target_include_directories(levibuild_plus PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/platform/android/src"
    "${PRELOADER_ANDROID_ROOT}/include")
target_link_libraries(levibuild_plus PRIVATE
    levibuild_geometry
    preloader
    nlohmann_json::nlohmann_json
    Boost::pfr
    magic_enum::magic_enum
    fmt::fmt
    ${CMAKE_DL_LIBS}
    "${LEVIBUILD_ANDROID_LOG_LIB}")

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(levibuild_plus PRIVATE
        -Wall -Wextra -Wpedantic
        -fvisibility=hidden -fvisibility-inlines-hidden)
endif()
