# L4 S4L4 PRUEBA: a throwaway measuring plugin, apart from the main project.
# Three copies in one DAW hand each other their audio and measure how late and how far off it arrives.
cmake_minimum_required(VERSION 3.22)
project(BusProbe VERSION 0.3.0)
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

juce_add_plugin(BusProbe
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.l4s4l4prueba"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Lsp0
    FORMATS VST3
    PRODUCT_NAME "L4 S4L4 PRUEBA"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer)
target_sources(BusProbe PRIVATE Probe.cpp)
target_compile_definitions(BusProbe PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(BusProbe PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# the late track with a latency that never changes
juce_add_plugin(BusDelay
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.l4s4l4retardo"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Lsr0
    FORMATS VST3
    PRODUCT_NAME "L4 S4L4 RETARDO"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Delay)
target_sources(BusDelay PRIVATE FixedDelay.cpp)
target_compile_definitions(BusDelay PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(BusDelay PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(PROBE_TESTS "Build the little DAW that checks the plugin" OFF)
if(PROBE_TESTS)
    juce_add_console_app(ProbeHost PRODUCT_NAME "ProbeHost")
    target_sources(ProbeHost PRIVATE ProbeHost.cpp)
    target_compile_definitions(ProbeHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ProbeHost PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
