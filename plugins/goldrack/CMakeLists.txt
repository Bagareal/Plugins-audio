cmake_minimum_required(VERSION 3.22)

# macOS: Apple Silicon by default. For a universal build (Apple Silicon + Intel)
# configure with -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64".
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

set(GOLDRACK_VERSION "0.1.1" CACHE STRING "Plugin version (major.minor.patch)")

project(goldRack VERSION ${GOLDRACK_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use a local checkout if JUCE_DIR is given, otherwise download it.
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

if(APPLE)
    set(GOLDRACK_FORMATS AU VST3 Standalone)
else()
    set(GOLDRACK_FORMATS VST3 Standalone)
endif()

# After building, copy the plugins to the user's plug-in folders (macOS, Linux).
# On Windows the VST3 folder needs administrator rights, so the installer does it.
if(WIN32)
    set(GOLDRACK_COPY_PLUGIN FALSE)
else()
    set(GOLDRACK_COPY_PLUGIN TRUE)
endif()

juce_add_plugin(goldRack
    COMPANY_NAME "Bagareal"
    PRODUCT_NAME "goldRack"
    BUNDLE_ID "com.bagareal.goldrack"
    PLUGIN_MANUFACTURER_CODE Bgrl
    PLUGIN_CODE GdRk
    FORMATS ${GOLDRACK_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics EQ
    COPY_PLUGIN_AFTER_BUILD ${GOLDRACK_COPY_PLUGIN})

target_sources(goldRack PRIVATE
    Source/PluginProcessor.cpp
    Source/PresetManager.cpp
    Source/Updater.cpp
    Source/PluginEditor.cpp
    Source/GUI/UpdateButton.cpp
    Source/GUI/PresetBar.cpp
    Source/GUI/Dialog.cpp
    Source/GUI/Widgets.cpp
    Source/GUI/Display.cpp
    Source/GUI/ChainStrip.cpp
    Source/GUI/ModulePanel.cpp)

target_include_directories(goldRack PRIVATE Source)

target_compile_definitions(goldRack PUBLIC
    GOLDRACK_VERSION_STRING="${GOLDRACK_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(goldRack
    PRIVATE
        juce::juce_audio_utils
        juce::juce_cryptography
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline DSP tests (optional): cmake -DGOLDRACK_BUILD_TESTS=ON
option(GOLDRACK_BUILD_TESTS "Build the offline DSP test program" OFF)
if(GOLDRACK_BUILD_TESTS)
    juce_add_console_app(goldRackTests PRODUCT_NAME "goldRackTests")
    target_sources(goldRackTests PRIVATE tests/DspTests.cpp)
    target_include_directories(goldRackTests PRIVATE Source)
    target_compile_definitions(goldRackTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(goldRackTests PRIVATE
        goldRack
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
