cmake_minimum_required(VERSION 3.22)

# macOS: Apple Silicon by default. For a universal build (Apple Silicon + Intel)
# configure with -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64".
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

set(AIREQ_VERSION "0.3.1" CACHE STRING "Plugin version (major.minor.patch)")

project(AirEQ VERSION ${AIREQ_VERSION} LANGUAGES C CXX)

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
    set(AIREQ_FORMATS AU VST3 Standalone)
else()
    set(AIREQ_FORMATS VST3 Standalone)
endif()

# After building, copy the plugins to the user's plug-in folders (macOS, Linux).
# On Windows the VST3 folder needs administrator rights, so the installer does it.
if(WIN32)
    set(AIREQ_COPY_PLUGIN FALSE)
else()
    set(AIREQ_COPY_PLUGIN TRUE)
endif()

juce_add_plugin(AirEQ
    COMPANY_NAME "Bagareal"
    PRODUCT_NAME "Air EQ"
    BUNDLE_ID "com.bagareal.aireq"
    PLUGIN_MANUFACTURER_CODE Bgrl
    PLUGIN_CODE AiEq
    FORMATS ${AIREQ_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx EQ
    COPY_PLUGIN_AFTER_BUILD ${AIREQ_COPY_PLUGIN})

target_sources(AirEQ PRIVATE
    Source/PluginProcessor.cpp
    Source/PresetManager.cpp
    Source/Updater.cpp
    Source/GUI/UpdateButton.cpp
    Source/GUI/PresetBar.cpp
    Source/GUI/Dialog.cpp
    Source/PluginEditor.cpp
    Source/GUI/ResponseDisplay.cpp
    Source/GUI/BandPopup.cpp
    Source/GUI/BandTable.cpp
    Source/GUI/Panels.cpp)

target_include_directories(AirEQ PRIVATE Source)

target_compile_definitions(AirEQ PUBLIC
    AIREQ_VERSION_STRING="${AIREQ_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AirEQ
    PRIVATE
        juce::juce_audio_utils
        juce::juce_cryptography
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline DSP tests (optional): cmake -DAIREQ_BUILD_TESTS=ON
option(AIREQ_BUILD_TESTS "Build the offline DSP test program" OFF)
if(AIREQ_BUILD_TESTS)
    juce_add_console_app(AirEQTests PRODUCT_NAME "AirEQTests")
    target_sources(AirEQTests PRIVATE tests/DspTests.cpp)
    target_include_directories(AirEQTests PRIVATE Source)
    target_compile_definitions(AirEQTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AirEQTests PRIVATE
        AirEQ
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
