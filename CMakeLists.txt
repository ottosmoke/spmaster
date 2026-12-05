cmake_minimum_required(VERSION 3.22)
project(SPMaster VERSION 1.0.0)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(SPMaster
    COMPANY_NAME "Local"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE Locl
    PLUGIN_CODE SpMb
    FORMATS VST3
    VST3_CATEGORIES Fx Distortion
    PRODUCT_NAME "SP Master"
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(SPMaster PRIVATE Source/PluginProcessor.cpp Source/PluginProcessor.h Source/PluginEditor.cpp Source/PluginEditor.h Source/Engine.h)
target_compile_definitions(SPMaster PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SPMaster
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
