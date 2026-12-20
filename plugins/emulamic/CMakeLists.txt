# emulamic: see plugin.json for name, version and codes. Built from the CMakeLists.txt in the repository root.
bagareal_plugin_info(EMULAMIC)

if(APPLE)
    set(EMULAMIC_FORMATS AU VST3 Standalone)
else()
    set(EMULAMIC_FORMATS VST3 Standalone)
endif()

# After building, copy the plugins to the user's plug-in folders (macOS, Linux).
# On Windows the VST3 folder needs administrator rights, so the installer does it.
if(WIN32)
    set(EMULAMIC_COPY_PLUGIN FALSE)
else()
    set(EMULAMIC_COPY_PLUGIN TRUE)
endif()

# The microphone picture shown in the editor.
juce_add_binary_data(EmulamicAssets SOURCES Assets/mic.png)
set_target_properties(EmulamicAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_plugin(Emulamic
    VERSION ${EMULAMIC_VERSION}
    COMPANY_NAME "Bagareal"
    PRODUCT_NAME "${EMULAMIC_PRODUCT}"
    BUNDLE_ID "${EMULAMIC_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE ${EMULAMIC_MANUFACTURER_CODE}
    PLUGIN_CODE ${EMULAMIC_PLUGIN_CODE}
    FORMATS ${EMULAMIC_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD ${EMULAMIC_COPY_PLUGIN})

target_sources(Emulamic PRIVATE
    Source/PluginProcessor.cpp
    Source/PresetManager.cpp
    Source/PluginEditor.cpp
    Source/GUI/PresetBar.cpp
    Source/DSP/Reference.cpp
    Source/DSP/Mics.cpp
    Source/DSP/VoicingDesign.cpp
    Source/DSP/TubeModel.cpp
    Source/DSP/MicEngine.cpp)

target_link_libraries(Emulamic PRIVATE EmulamicAssets)

bagareal_plugin_common(Emulamic EMULAMIC)
bagareal_plugin_tests(Emulamic EMULAMIC ${CMAKE_CURRENT_SOURCE_DIR}/tests/DspTests.cpp)
