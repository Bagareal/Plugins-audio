# Helpers shared by every plug-in in plugins/<id>/.
#
#   bagareal_plugin_info(<PREFIX>)
#       Reads plugins/<id>/plugin.json (the single place with name, version, codes...) and sets
#       <PREFIX>_ID, _NAME, _VERSION, _TARGET, _PRODUCT, _BUNDLE_ID, _MANUFACTURER_CODE, _PLUGIN_CODE.
#
#   bagareal_plugin_common(<target> <PREFIX>)
#       Adds the shared code (shared/src: updater, dialog, update button), the include paths,
#       the compile definitions and the JUCE modules every plug-in uses.
#
#   bagareal_plugin_tests(<target> <PREFIX> <source file>)
#       Builds the offline test program of the plug-in and registers it in ctest.

set(BAGAREAL_SHARED_DIR ${CMAKE_CURRENT_LIST_DIR}/../shared CACHE INTERNAL "")

function(bagareal_plugin_info prefix)
    set(manifest ${CMAKE_CURRENT_SOURCE_DIR}/plugin.json)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${manifest})
    file(READ ${manifest} json)
    foreach(entry ID:id NAME:name VERSION:version TARGET:cmakeTarget PRODUCT:product BUNDLE_ID:bundleId
                  MANUFACTURER_CODE:manufacturerCode PLUGIN_CODE:pluginCode)
        string(REPLACE ":" ";" pair ${entry})
        list(GET pair 0 var)
        list(GET pair 1 key)
        string(JSON value GET "${json}" ${key})
        set(${prefix}_${var} "${value}" PARENT_SCOPE)
    endforeach()
endfunction()

function(bagareal_plugin_common target prefix)
    target_sources(${target} PRIVATE
        ${BAGAREAL_SHARED_DIR}/src/Updater.cpp
        ${BAGAREAL_SHARED_DIR}/src/Dialog.cpp
        ${BAGAREAL_SHARED_DIR}/src/UpdateButton.cpp)

    # The shared files include "GUI/Theme.h": every plug-in provides its own Source/GUI/Theme.h.
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source ${BAGAREAL_SHARED_DIR}/src)

    target_compile_definitions(${target} PUBLIC
        BAGAREAL_PLUGIN_ID="${${prefix}_ID}"
        BAGAREAL_PLUGIN_NAME="${${prefix}_NAME}"
        BAGAREAL_PLUGIN_VERSION="${${prefix}_VERSION}"
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_utils
            juce::juce_cryptography
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

function(bagareal_plugin_tests target prefix source)
    if(NOT BUILD_TESTS)
        return()
    endif()
    set(tests ${target}Tests)
    juce_add_console_app(${tests} PRODUCT_NAME "${tests}" VERSION ${${prefix}_VERSION})
    target_sources(${tests} PRIVATE ${source})
    target_include_directories(${tests} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source ${BAGAREAL_SHARED_DIR}/src)
    target_compile_definitions(${tests} PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(${tests} PRIVATE
        ${target}
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags)
    add_test(NAME ${tests} COMMAND ${tests})
endfunction()
