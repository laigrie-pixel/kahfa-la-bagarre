cmake_minimum_required(VERSION 3.22)
project(LaBagarre VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "macOS minimum")

# JUCE : dossier local s'il existe, sinon téléchargé automatiquement (CI)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

option(LB_BUILD_PLUGIN "Construire le plugin (AU/VST3/Standalone)" ON)
option(LB_BUILD_RENDER "Construire l'outil de rendu audio" OFF)

if(LB_BUILD_PLUGIN)
    if(APPLE)
        set(LB_FORMATS AU VST3 Standalone)
    else()
        set(LB_FORMATS VST3 Standalone)
    endif()

    juce_add_plugin(LaBagarre
        COMPANY_NAME "Dahu Sonore"
        COMPANY_WEBSITE "https://kahfa.bandcamp.com"
        BUNDLE_ID "ch.dahusonore.labagarre"
        PLUGIN_MANUFACTURER_CODE Dahu
        PLUGIN_CODE LbGr
        PRODUCT_NAME "La Bagarre"
        DESCRIPTION "KAHFA x Dahu Sonore - Octave, Fuzz, Shimmer"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        AU_MAIN_TYPE kAudioUnitType_Effect
        VST3_CATEGORIES Fx Distortion Reverb
        COPY_PLUGIN_AFTER_BUILD FALSE
        FORMATS ${LB_FORMATS})

    file(GLOB LB_ASSETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.png"
                                          "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.jpg"
                                          "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.ttf")
    juce_add_binary_data(LaBagarreAssets SOURCES ${LB_ASSETS})

    target_sources(LaBagarre PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)

    target_compile_definitions(LaBagarre PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(LaBagarre
        PRIVATE
            LaBagarreAssets
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

if(LB_BUILD_RENDER)
    juce_add_console_app(LaBagarreRender PRODUCT_NAME "LaBagarreRender")
    target_sources(LaBagarreRender PRIVATE Tools/Render.cpp)
    target_compile_definitions(LaBagarreRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(LaBagarreRender PRIVATE juce::juce_audio_formats juce::juce_dsp
                          PUBLIC juce::juce_recommended_config_flags)
endif()
