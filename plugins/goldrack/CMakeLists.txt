# goldrack: see plugin.json for name, version and codes. Built from the CMakeLists.txt in the repository root.
bagareal_plugin_info(GOLDRACK)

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
    VERSION ${GOLDRACK_VERSION}
    COMPANY_NAME "Bagareal"
    PRODUCT_NAME "${GOLDRACK_PRODUCT}"
    BUNDLE_ID "${GOLDRACK_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE ${GOLDRACK_MANUFACTURER_CODE}
    PLUGIN_CODE ${GOLDRACK_PLUGIN_CODE}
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
    Source/PluginEditor.cpp
    Source/GUI/PresetBar.cpp
    Source/GUI/Widgets.cpp
    Source/GUI/Display.cpp
    Source/GUI/ChainStrip.cpp
    Source/GUI/ModulePanel.cpp)

bagareal_plugin_common(goldRack GOLDRACK)
bagareal_plugin_tests(goldRack GOLDRACK ${CMAKE_CURRENT_SOURCE_DIR}/tests/DspTests.cpp)
