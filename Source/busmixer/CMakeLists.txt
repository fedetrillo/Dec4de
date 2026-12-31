# L4 S4L4: the bus mixer. One copy at the end of each bus, one room for all of them. Apart from the main project.
cmake_minimum_required(VERSION 3.22)
project(BusMixer VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
if(EXISTS "${JUCE_DIR_LOCAL}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR_LOCAL}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(BusMixerData HEADER_NAME BusMixerData.h NAMESPACE BusMixerData SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/fonts/Inter-Bold.ttf ${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/fonts/Inter-Medium.ttf)
set(MIXER_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/Mixer.cpp ${CMAKE_CURRENT_SOURCE_DIR}/Window.cpp)

juce_add_plugin(BusMixer
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.l4s4l4"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Ls01
    FORMATS VST3
    PRODUCT_NAME "L4 S4L4"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Spatial)
target_sources(BusMixer PRIVATE ${MIXER_SOURCES} Plugin.cpp)
target_compile_definitions(BusMixer PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(BusMixer PRIVATE juce::juce_audio_utils BusMixerData
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(MIXER_TESTS "Build the checks" OFF)
if(MIXER_TESTS)
    # the mixer itself, driven without a DAW
    juce_add_console_app(MixerTest PRODUCT_NAME "MixerTest")
    target_sources(MixerTest PRIVATE ${MIXER_SOURCES} tests/MixerTest.cpp)
    target_include_directories(MixerTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(MixerTest PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(MixerTest PRIVATE juce::juce_audio_utils BusMixerData juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    # the finished VST3, several copies in a tiny pretend DAW
    juce_add_console_app(MixerHost PRODUCT_NAME "MixerHost")
    target_sources(MixerHost PRIVATE tests/MixerHost.cpp)
    target_compile_definitions(MixerHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(MixerHost PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
