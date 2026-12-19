cmake_minimum_required(VERSION 3.22)

project(DecadeOct VERSION 0.4.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build for the machine you're on (Intel Mac -> x86_64). Override with
# -DCMAKE_OSX_ARCHITECTURES="x86_64;arm64" for a universal binary.
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64" CACHE STRING "" FORCE)
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

# JUCE: either a sibling checkout (./JUCE) or fetched automatically.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()
# AAX needs Avid's SDK (developer account) and PACE signing to load in Pro Tools.
# Configure with -DAAX_SDK_PATH=/path/to/aax-sdk to add the AAX target.
if(AAX_SDK_PATH)
    juce_set_aax_sdk_path("${AAX_SDK_PATH}")
    list(APPEND FORMATS AAX)
endif()

juce_add_plugin(DecadeOct
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.decadeoct"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Dc10
    FORMATS ${FORMATS}
    PRODUCT_NAME "DIC4DE"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(DecadeOct PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ui/Common.cpp
    Source/ui/AdvancedPanel.cpp)

# ---- C3NTURY: bass preamp (same fonts and UI kit)
juce_add_plugin(Century
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.c3ntury"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Cn01
    FORMATS ${FORMATS}
    PRODUCT_NAME "C3NTURY"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

# ---- B4SS 400: the 70s Bass 400 head
juce_add_plugin(Bass400
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.b4ss400"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Bs40
    FORMATS ${FORMATS}
    PRODUCT_NAME "B4SS 400"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

# ---- Denoise: spectral noise reduction (learn the noise print, gate it out)
juce_add_plugin(Denoise
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.denoise"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE ZDns
    FORMATS ${FORMATS}
    PRODUCT_NAME "Denoise"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Restoration)

target_sources(Denoise PRIVATE
    Source/denoise/PluginProcessor.cpp
    Source/denoise/PluginEditor.cpp)

juce_add_binary_data(DenoiseData SOURCES
    Resources/denoise/Anton-Regular.ttf
    Resources/denoise/FiraSans-Medium.ttf
    Resources/denoise/FiraSans-SemiBold.ttf)
set_target_properties(DenoiseData PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---- C1TY 120B: 70s British 120 W valve head
juce_add_plugin(City
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.c1ty120b"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Ct12
    FORMATS ${FORMATS}
    PRODUCT_NAME "C1TY 120B"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(City PRIVATE
    Source/city/CityProcessor.cpp
    Source/city/CityEditor.cpp
    Source/ui/Common.cpp)

# ---- HON3Y: 9 V battery mini amp
juce_add_plugin(Honey
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.hon3y"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Hn01
    FORMATS ${FORMATS}
    PRODUCT_NAME "HON3Y"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Honey PRIVATE
    Source/honey/HoneyProcessor.cpp
    Source/honey/HoneyEditor.cpp
    Source/ui/Common.cpp)

# ---- TUB3 II: three-channel desktop valve preamp
juce_add_plugin(Tube2
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.tub3ii"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Tb02
    FORMATS ${FORMATS}
    PRODUCT_NAME "TUB3 II"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Tube2 PRIVATE
    Source/tube2/Tube2Processor.cpp
    Source/tube2/Tube2Editor.cpp
    Source/ui/Common.cpp)

# ---- S4NS CL4SSIC: all-op-amp amp-in-a-box with its own speaker emulation
juce_add_plugin(Sans
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.s4nsclassic"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Sn01
    FORMATS ${FORMATS}
    PRODUCT_NAME "S4NS CL4SSIC"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Sans PRIVATE
    Source/sans/SansProcessor.cpp
    Source/sans/SansEditor.cpp
    Source/ui/Common.cpp)

# ---- PS4-1: two-rack-unit all-op-amp programmable preamp with its own speaker emulation
juce_add_plugin(Ps41
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.ps41"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Ps41
    FORMATS ${FORMATS}
    PRODUCT_NAME "PS4-1"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Ps41 PRIVATE
    Source/ps41/Ps41Processor.cpp
    Source/ps41/Ps41Editor.cpp
    Source/ui/Common.cpp)

# ---- B1-15R: all-valve bass preamp (70s 1x15 combo front end + four-band active EQ)
juce_add_plugin(B115
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.b115r"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE B115
    FORMATS ${FORMATS}
    PRODUCT_NAME "B1-15R"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(B115 PRIVATE
    Source/b115/B115Processor.cpp
    Source/b115/B115Editor.cpp
    Source/ui/Common.cpp)

# ---- P1GNO1SE: 70s battery practice amp, whole circuit, germanium and silicon versions
juce_add_plugin(Pignose
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.p1gno1se"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Pg01
    FORMATS ${FORMATS}
    PRODUCT_NAME "P1GNO1SE"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Pignose PRIVATE
    Source/pignose/PignoseProcessor.cpp
    Source/pignose/PignoseEditor.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

juce_add_plugin(RockAce
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.rockace"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Ra01
    FORMATS ${FORMATS}
    PRODUCT_NAME "R0CK 4CE"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(RockAce PRIVATE
    Source/rockace/RockAceProcessor.cpp
    Source/rockace/RockAceEditor.cpp
    Source/ui/Common.cpp)

# ---- M4ST3RS: the late-80s German half-rack valve preamps (Crunch / Cream / Metal / Bass) with a model selector
juce_add_plugin(Masters
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.masters"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Ms01
    FORMATS ${FORMATS}
    PRODUCT_NAME "M4ST3RS"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Masters PRIVATE
    Source/masters/MastersProcessor.cpp
    Source/masters/MastersEditor.cpp
    Source/ui/Common.cpp)

# ---- G2S7: the Geloso G257 tube tape recorder as a guitar amp (Micro jack, Posizione Audio), tape mode and tape echo
juce_add_plugin(G257
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.g257"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE G257
    FORMATS ${FORMATS}
    PRODUCT_NAME "G2S7"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(G257 PRIVATE
    Source/g257/G257Processor.cpp
    Source/g257/G257Editor.cpp
    Source/ui/Common.cpp
    Source/ui/AdvancedPanel.cpp)

# ---- M4H4FF4Y: quarter-watt "plexi" valve amp (ECC83 + single-ended ECC82), whole circuit
juce_add_plugin(Mahaffay
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.m4h4ff4y"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Mh01
    FORMATS ${FORMATS}
    PRODUCT_NAME "M4H4FF4Y"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Mahaffay PRIVATE
    Source/mahaffay/MahaffayProcessor.cpp
    Source/mahaffay/MahaffayEditor.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

# ---- 4MPER: a 1 W battery amp inside an 80s Amper push-button telephone (hands-free speaker / handset)
juce_add_plugin(Amper
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.4mper"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Am01
    FORMATS ${FORMATS}
    PRODUCT_NAME "4MPER"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Amper PRIVATE
    Source/amper/AmperProcessor.cpp
    Source/amper/AmperEditor.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

# ---- T3SL4: a singing Tesla coil (music interrupter / plasma speaker / spark gap), driven by the guitar
juce_add_plugin(Tesla
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.t3sl4"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Ts01
    FORMATS ${FORMATS}
    PRODUCT_NAME "T3SL4"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Tesla PRIVATE
    Source/tesla/TeslaProcessor.cpp
    Source/tesla/TeslaEditor.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

# ---- S1NT3: a late-70s analog guitar / bass synthesizer (four voices, swept 3-pole OTA filter, squelch VCA)
juce_add_plugin(MicroSynth
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.s1nt3"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Sy01
    FORMATS ${FORMATS}
    PRODUCT_NAME "S1NT3"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx)

target_sources(MicroSynth PRIVATE
    Source/microsynth/SynthProcessor.cpp
    Source/microsynth/SynthEditor.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

# ---- 2VC0: two-VCO analog monosynth (an instrument: MIDI in) with ARP / SEQ and an FX rack
juce_add_plugin(TwoVco
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.twovco"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Tv01
    FORMATS ${FORMATS}
    PRODUCT_NAME "2VC0"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth)

target_sources(TwoVco PRIVATE
    Source/twovco/TwoVcoProcessor.cpp
    Source/twovco/TwoVcoEditor.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

# ---- SL0TH (SLOTH, Sloth from The Goonies): a small plugin host, three VST3 / AU effects in parallel (plus DRY), latency compensated
juce_add_plugin(Sloth
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.sloth"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Sl01
    FORMATS ${FORMATS}
    PRODUCT_NAME "SL0TH"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGINHOST_AU TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Tools)

target_sources(Sloth PRIVATE
    Source/sloth/SlothProcessor.cpp
    Source/sloth/SlothEditor.cpp
    Source/sloth/HardwareInsert.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
target_compile_definitions(Sloth PRIVATE JUCE_PLUGINHOST_VST3=1)

# SL0THScanner: SL0TH scans each plugin in this separate program, so a plugin that crashes while
# being scanned cannot take the DAW down. It travels inside every SL0TH bundle, in Contents/Helpers.
juce_add_console_app(SlothScanner PRODUCT_NAME "SL0THScanner")
target_sources(SlothScanner PRIVATE Source/sloth/ScannerMain.cpp)
target_compile_definitions(SlothScanner PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1)
target_link_libraries(SlothScanner PRIVATE juce::juce_audio_processors
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(APPLE)
    target_link_libraries(SlothScanner PRIVATE "-framework CoreAudioKit")   # AU hosting (AUGenericView)
    foreach(fmt AU VST3 Standalone)
        if(TARGET Sloth_${fmt})
            add_dependencies(Sloth_${fmt} SlothScanner)
            add_custom_command(TARGET Sloth_${fmt} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_DIR:Sloth_${fmt}>/Contents/Helpers"
                COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:SlothScanner>" "$<TARGET_BUNDLE_DIR:Sloth_${fmt}>/Contents/Helpers/SL0THScanner"
                VERBATIM)
        endif()
    endforeach()
endif()

target_sources(Bass400 PRIVATE
    Source/b400/B400Processor.cpp
    Source/b400/B400Editor.cpp
    Source/ui/Common.cpp)

target_sources(Century PRIVATE
    Source/century/CenturyProcessor.cpp
    Source/century/CenturyEditor.cpp
    Source/ui/Common.cpp)

juce_add_binary_data(DecadeOctData SOURCES
    Resources/fonts/Anton-Regular.ttf
    Resources/fonts/ArchivoNarrow-SemiBold.ttf
    Resources/fonts/Inter-Bold.ttf
    Resources/fonts/Inter-Medium.ttf
    Resources/fonts/Michroma-Regular.ttf)
set_target_properties(DecadeOctData PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(PignoseImg HEADER_NAME PignoseImg.h NAMESPACE PignoseImg SOURCES
    Resources/pignose/panel.jpg
    Resources/pignose/knob_big.jpg
    Resources/pignose/knob_small.jpg)
set_target_properties(PignoseImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(MahaffayImg HEADER_NAME MahaffayImg.h NAMESPACE MahaffayImg SOURCES
    Resources/mahaffay/panel.jpg
    Resources/mahaffay/knob_big.jpg
    Resources/mahaffay/knob_small.jpg
    Resources/mahaffay/selector.jpg
    Resources/mahaffay/button.jpg)
set_target_properties(MahaffayImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(AmperImg HEADER_NAME AmperImg.h NAMESPACE AmperImg SOURCES
    Resources/amper/panel.jpg
    Resources/amper/panel_on.jpg
    Resources/amper/panel_tf.jpg
    Resources/amper/knob.jpg)
set_target_properties(AmperImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

foreach(t DecadeOct Century Bass400 Honey City Tube2 Sans Ps41 B115 Pignose RockAce Masters G257 Mahaffay Amper Tesla MicroSynth TwoVco Sloth)
if(NOT MSVC)
    # faster maths in the circuit solvers (no errno from exp/sqrt, fused multiply-add)
    target_compile_options(${t} PRIVATE -fno-math-errno -ffp-contract=fast)
endif()
target_compile_definitions(${t} PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(${t}
    PRIVATE
        DecadeOctData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)
endforeach()

target_link_libraries(Pignose PRIVATE PignoseImg)
target_link_libraries(Mahaffay PRIVATE MahaffayImg)
target_link_libraries(Amper PRIVATE AmperImg)

target_compile_definitions(Denoise PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    ZURRA_HAS_LOGO=0)
target_link_libraries(Denoise
    PRIVATE
        DenoiseData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# Offline render test (not needed for the plugin): renders demo WAVs through the processor.
option(DECADE_BUILD_TESTS "Build offline render test" OFF)
if(DECADE_BUILD_TESTS)
    juce_add_console_app(RenderTest PRODUCT_NAME "RenderTest")
    target_sources(RenderTest PRIVATE tests/render_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderTest PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Decade Oct")
    target_link_libraries(RenderTest PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(TestSloth PRODUCT_NAME "TestSloth")
    target_sources(TestSloth PRIVATE tests/test_sloth.cpp Source/sloth/SlothProcessor.cpp Source/sloth/SlothEditor.cpp Source/sloth/HardwareInsert.cpp Source/ui/AdvancedPanel.cpp Source/ui/Common.cpp)
    target_compile_definitions(TestSloth PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="SL0TH")
    target_link_libraries(TestSloth PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderB400 PRODUCT_NAME "RenderB400")
    target_sources(RenderB400 PRIVATE tests/render_b400.cpp Source/b400/B400Processor.cpp Source/b400/B400Editor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderB400 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderB400 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="B4SS 400")
    target_link_libraries(RenderB400 PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(DenoiseTest PRODUCT_NAME "DenoiseTest")
    target_sources(DenoiseTest PRIVATE tests/denoise/test_plugin.cpp Source/denoise/PluginProcessor.cpp Source/denoise/PluginEditor.cpp)
    target_compile_definitions(DenoiseTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Denoise" JucePlugin_Build_Standalone=0 ZURRA_HAS_LOGO=0)
    target_link_libraries(DenoiseTest PRIVATE DenoiseData juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderCity PRODUCT_NAME "RenderCity")
    target_sources(RenderCity PRIVATE tests/render_city.cpp Source/city/CityProcessor.cpp Source/city/CityEditor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderCity PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderCity PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="C1TY 120")
    target_link_libraries(RenderCity PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderHoney PRODUCT_NAME "RenderHoney")
    target_sources(RenderHoney PRIVATE tests/render_honey.cpp Source/honey/HoneyProcessor.cpp Source/honey/HoneyEditor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderHoney PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderHoney PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="HON3Y")
    target_link_libraries(RenderHoney PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderCentury PRODUCT_NAME "RenderCentury")
    target_sources(RenderCentury PRIVATE tests/render_century.cpp Source/century/CenturyProcessor.cpp Source/century/CenturyEditor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderCentury PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderCentury PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="C3NTURY")
    target_link_libraries(RenderCentury PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderTube2 PRODUCT_NAME "RenderTube2")
    target_sources(RenderTube2 PRIVATE tests/render_tube2.cpp Source/tube2/Tube2Processor.cpp Source/tube2/Tube2Editor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderTube2 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderTube2 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="TUB3 II")
    target_link_libraries(RenderTube2 PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderSans PRODUCT_NAME "RenderSans")
    target_sources(RenderSans PRIVATE tests/render_sans.cpp Source/sans/SansProcessor.cpp Source/sans/SansEditor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderSans PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderSans PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="S4NS CL4SSIC")
    target_link_libraries(RenderSans PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderPs41 PRODUCT_NAME "RenderPs41")
    target_sources(RenderPs41 PRIVATE tests/render_ps41.cpp Source/ps41/Ps41Processor.cpp Source/ps41/Ps41Editor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderPs41 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderPs41 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="PS4-1")
    target_link_libraries(RenderPs41 PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderB115 PRODUCT_NAME "RenderB115")
    target_sources(RenderB115 PRIVATE tests/render_b115.cpp Source/b115/B115Processor.cpp Source/b115/B115Editor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderB115 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderB115 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="B1-15R")
    target_link_libraries(RenderB115 PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderPignose PRODUCT_NAME "RenderPignose")
    target_sources(RenderPignose PRIVATE tests/render_pignose.cpp Source/pignose/PignoseProcessor.cpp Source/pignose/PignoseEditor.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderPignose PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderPignose PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="P1GNO1SE")
    target_link_libraries(RenderPignose PRIVATE PignoseImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderRockAce PRODUCT_NAME "RenderRockAce")
    target_sources(RenderRockAce PRIVATE tests/render_rockace.cpp Source/rockace/RockAceProcessor.cpp Source/rockace/RockAceEditor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderRockAce PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderRockAce PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="R0CK 4CE")
    target_link_libraries(RenderRockAce PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderMasters PRODUCT_NAME "RenderMasters")
    target_sources(RenderMasters PRIVATE tests/render_masters.cpp Source/masters/MastersProcessor.cpp Source/masters/MastersEditor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderMasters PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderMasters PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="M4ST3RS")
    target_link_libraries(RenderMasters PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderG257 PRODUCT_NAME "RenderG257")
    target_sources(RenderG257 PRIVATE tests/render_g257.cpp Source/g257/G257Processor.cpp Source/g257/G257Editor.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderG257 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderG257 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="G2S7")
    target_link_libraries(RenderG257 PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderMahaffay PRODUCT_NAME "RenderMahaffay")
    target_sources(RenderMahaffay PRIVATE tests/render_mahaffay.cpp Source/mahaffay/MahaffayProcessor.cpp Source/mahaffay/MahaffayEditor.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderMahaffay PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderMahaffay PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="M4H4FF4Y")
    target_link_libraries(RenderMahaffay PRIVATE MahaffayImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderAmper PRODUCT_NAME "RenderAmper")
    target_sources(RenderAmper PRIVATE tests/render_amper.cpp Source/amper/AmperProcessor.cpp Source/amper/AmperEditor.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderAmper PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderAmper PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="4MPER")
    target_link_libraries(RenderAmper PRIVATE AmperImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderTesla PRODUCT_NAME "RenderTesla")
    target_sources(RenderTesla PRIVATE tests/render_tesla.cpp Source/tesla/TeslaProcessor.cpp Source/tesla/TeslaEditor.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderTesla PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderTesla PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="T3SL4")
    target_link_libraries(RenderTesla PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderSynth PRODUCT_NAME "RenderSynth")
    target_sources(RenderSynth PRIVATE tests/render_synth.cpp Source/microsynth/SynthProcessor.cpp Source/microsynth/SynthEditor.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderSynth PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderSynth PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="S1NT3")
    target_link_libraries(RenderSynth PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderTwoVco PRODUCT_NAME "RenderTwoVco")
    target_sources(RenderTwoVco PRIVATE tests/render_twovco.cpp Source/twovco/TwoVcoProcessor.cpp Source/twovco/TwoVcoEditor.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderTwoVco PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderTwoVco PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="2VC0")
    target_link_libraries(RenderTwoVco PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
endif()
