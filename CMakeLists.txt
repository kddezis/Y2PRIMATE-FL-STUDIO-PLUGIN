cmake_minimum_required(VERSION 3.22)
project(Y2PRIMATE VERSION 1.0.0)

option(Y2_COPY_AFTER_BUILD "Copiar el VST3 al terminar" ON)
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Y2PRIMATE
    COMPANY_NAME "kddezis"
    PLUGIN_MANUFACTURER_CODE Kdez
    PLUGIN_CODE Y2Pr
    FORMATS VST3
    PRODUCT_NAME "Y2PRIMATE V2 LA SECUELA"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${Y2_COPY_AFTER_BUILD})

juce_add_binary_data(Y2Assets
    NAMESPACE Y2Assets
    HEADER_NAME BinaryData.h
    SOURCES
    Assets/logo_y2.png
    Assets/banner.png
    Assets/passport.jpg
    Assets/vnzla.png)

target_sources(Y2PRIMATE PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Analyzer.cpp)

target_compile_definitions(Y2PRIMATE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Y2PRIMATE PRIVATE
    Y2Assets
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
