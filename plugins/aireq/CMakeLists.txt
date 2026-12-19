# aireq: see plugin.json for name, version and codes. Built from the CMakeLists.txt in the repository root.
bagareal_plugin_info(AIREQ)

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
    VERSION ${AIREQ_VERSION}
    COMPANY_NAME "Bagareal"
    PRODUCT_NAME "${AIREQ_PRODUCT}"
    BUNDLE_ID "${AIREQ_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE ${AIREQ_MANUFACTURER_CODE}
    PLUGIN_CODE ${AIREQ_PLUGIN_CODE}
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
    Source/GUI/PresetBar.cpp
    Source/PluginEditor.cpp
    Source/GUI/ResponseDisplay.cpp
    Source/GUI/BandPopup.cpp
    Source/GUI/BandTable.cpp
    Source/GUI/Panels.cpp)

bagareal_plugin_common(AirEQ AIREQ)
bagareal_plugin_tests(AirEQ AIREQ ${CMAKE_CURRENT_SOURCE_DIR}/tests/DspTests.cpp)
