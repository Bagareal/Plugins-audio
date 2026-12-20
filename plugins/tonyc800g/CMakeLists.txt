# tonyc800g: see plugin.json for name, version and codes. Built from the CMakeLists.txt in the repository root.
bagareal_plugin_info(TONYC800G)

if(APPLE)
    set(TONYC800G_FORMATS AU VST3 Standalone)
else()
    set(TONYC800G_FORMATS VST3 Standalone)
endif()

# After building, copy the plugins to the user's plug-in folders (macOS, Linux).
# On Windows the VST3 folder needs administrator rights, so the installer does it.
if(WIN32)
    set(TONYC800G_COPY_PLUGIN FALSE)
else()
    set(TONYC800G_COPY_PLUGIN TRUE)
endif()

# The microphone picture shown in the editor.
juce_add_binary_data(TonyAssets SOURCES Assets/mic.png)
set_target_properties(TonyAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_plugin(TonyC800G
    VERSION ${TONYC800G_VERSION}
    COMPANY_NAME "Bagareal"
    PRODUCT_NAME "${TONYC800G_PRODUCT}"
    BUNDLE_ID "${TONYC800G_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE ${TONYC800G_MANUFACTURER_CODE}
    PLUGIN_CODE ${TONYC800G_PLUGIN_CODE}
    FORMATS ${TONYC800G_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD ${TONYC800G_COPY_PLUGIN})

target_sources(TonyC800G PRIVATE
    Source/PluginProcessor.cpp
    Source/PresetManager.cpp
    Source/PluginEditor.cpp
    Source/GUI/PresetBar.cpp
    Source/DSP/Reference.cpp
    Source/DSP/VoicingDesign.cpp
    Source/DSP/TubeModel.cpp
    Source/DSP/MicEngine.cpp)

target_link_libraries(TonyC800G PRIVATE TonyAssets)

bagareal_plugin_common(TonyC800G TONYC800G)
bagareal_plugin_tests(TonyC800G TONYC800G ${CMAKE_CURRENT_SOURCE_DIR}/tests/DspTests.cpp)
