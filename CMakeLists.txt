cmake_minimum_required(VERSION 3.22)

# macOS: Apple Silicon by default. For a universal build (Apple Silicon + Intel)
# configure with -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64".
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(PluginsAudio LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use a local checkout if JUCE_DIR is given, otherwise download it (once for all plug-ins).
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(BagarealPlugin)

# Offline DSP tests of every plug-in (ctest): cmake -DBUILD_TESTS=ON
option(BUILD_TESTS "Build the offline DSP test programs" OFF)
if(BUILD_TESTS)
    enable_testing()
endif()

# Every folder plugins/<id> that has a plugin.json is a plug-in. To build only some of them:
#   cmake -DPLUGINS="aireq;goldrack" ...
set(PLUGINS "" CACHE STRING "Plug-in ids to build (empty = all of plugins/*)")
file(GLOB plugin_manifests ${CMAKE_CURRENT_SOURCE_DIR}/plugins/*/plugin.json)
foreach(manifest ${plugin_manifests})
    get_filename_component(plugin_dir ${manifest} DIRECTORY)
    get_filename_component(plugin_id ${plugin_dir} NAME)
    if(NOT PLUGINS OR plugin_id IN_LIST PLUGINS)
        add_subdirectory(${plugin_dir})
    endif()
endforeach()
