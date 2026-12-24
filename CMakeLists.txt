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
    Source/decade/DecadeFace.cpp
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

# ---- THUND3R: 1965 two-knob 35 W 1x15" valve combo (2x 6L6GC, 5U4), whole circuit
juce_add_plugin(Thunder
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.thund3r"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Td01
    FORMATS ${FORMATS}
    PRODUCT_NAME "THUND3R"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Thunder PRIVATE
    Source/thunder/ThunderProcessor.cpp
    Source/thunder/ThunderEditor.cpp
    Source/thunder/ThunderFace.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

# ---- SUPR3M: two German EL34 heads (Super 80 / Luxor 30), whole circuits, model switch
juce_add_plugin(Suprem
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.supr3m"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Su01
    FORMATS ${FORMATS}
    PRODUCT_NAME "SUPR3M"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Suprem PRIVATE
    Source/suprem/SupremProcessor.cpp
    Source/suprem/SupremEditor.cpp
    Source/suprem/SupremFace.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

# ---- Guitar suite: every guitar amp in one plugin (Source/suite; the list is in GuitarSuite.cpp)
set(SUITE_SOURCES
    Source/suite/SuiteProcessor.cpp
    Source/suite/SuiteEditor.cpp
    Source/suite/ThunderEntry.cpp
    Source/suite/SportsmanEntry.cpp
    Source/suite/SupremEntry.cpp
    Source/suite/DecadeEntry.cpp
    Source/suite/AmpGallery.cpp
    Source/decade/DecadeFace.cpp
    Source/thunder/ThunderFace.cpp
    Source/sportsman/SportsmanFace.cpp
    Source/suprem/SupremFace.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
juce_add_plugin(GuitarSuite
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.guitarsuite"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Gs01
    FORMATS ${FORMATS}
    PRODUCT_NAME "ZURR4 GU1T4R"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(GuitarSuite PRIVATE Source/suite/GuitarSuite.cpp ${SUITE_SOURCES})

# ---- Pedals: ZURR4 P3D4LS (five slots in series) and the single ones, the same code with one fixed slot (Source/pedals)
set(PEDAL_SOURCES
    Source/pedals/PedalProcessor.cpp
    Source/pedals/PedalEditor.cpp
    Source/pedals/Pedals.cpp
    Source/pedals/PedalPresets.cpp
    Source/ui/Common.cpp)
function(zurra_pedal target code bundle product config)
    juce_add_plugin(${target}
        COMPANY_NAME "Zurra"
        BUNDLE_ID "com.casero.${bundle}"
        PLUGIN_MANUFACTURER_CODE Csro
        PLUGIN_CODE ${code}
        FORMATS ${FORMATS}
        PRODUCT_NAME "${product}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD TRUE
        AU_MAIN_TYPE kAudioUnitType_Effect
        VST3_CATEGORIES Fx Distortion)
    target_sources(${target} PRIVATE Source/pedals/${config}.cpp ${PEDAL_SOURCES})
endfunction()
zurra_pedal(PedalBoard Pb01 pedalboard "ZURR4 P3D4LS" PedalBoard)
zurra_pedal(Gold51 Gd51 gold51 "G0LD 51" Gold51)

# ---- 3CH0 M1N1: German transistor tape echo with a sliding record head
juce_add_plugin(EchoMini
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.ech0m1n1"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Em01
    FORMATS ${FORMATS}
    PRODUCT_NAME "3CH0 M1N1"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Delay)

target_sources(EchoMini PRIVATE
    Source/echomini/EchoMiniProcessor.cpp
    Source/echomini/EchoMiniEditor.cpp
    Source/echomini/EchoWidgets.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

# ---- ZURR4 3CH0: the tape echoes in one plugin
juce_add_plugin(EchoSuite
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.echosuite"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Es01
    FORMATS ${FORMATS}
    PRODUCT_NAME "ZURR4 3CH0"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Delay)

set(ECHO_SOURCES
    Source/echoes/EchoSuiteProcessor.cpp
    Source/echoes/EchoSuiteEditor.cpp
    Source/echoes/EchoFaces.cpp
    Source/echomini/EchoWidgets.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
target_sources(EchoSuite PRIVATE ${ECHO_SOURCES})

# ---- V1NT4GE R00M: a speaker in a room, its microphones and the TK46 preamp
juce_add_binary_data(Tk46Data HEADER_NAME Tk46Data.h NAMESPACE Tk46Data SOURCES
    Resources/denoise/Anton-Regular.ttf
    Resources/denoise/FiraSans-Medium.ttf
    Resources/denoise/FiraSans-SemiBold.ttf
    Resources/tk46/stage.jpg
    Resources/tk46/knob_big.jpg
    Resources/tk46/knob_small.jpg)
set_target_properties(Tk46Data PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---- V1NT4GE R00M: speaker in a room picked up by a mic pair, the TK46 mic preamp and a FET compressor on the return
juce_add_plugin(VintageRoom
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.vintageroom"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Vrm1
    FORMATS ${FORMATS}
    PRODUCT_NAME "V1NT4GE R00M"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Reverb)

target_sources(VintageRoom PRIVATE
    Source/vintageroom/VrProcessor.cpp
    Source/vintageroom/VrEditor.cpp
    Source/vintageroom/VrEngine.cpp
    Source/vintageroom/VrBody.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

# ---- ZURR4 R3V3RB: the reverbs in one plugin
juce_add_plugin(ReverbSuite
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.reverbsuite"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Rs01
    FORMATS ${FORMATS}
    PRODUCT_NAME "ZURR4 R3V3RB"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Reverb)

juce_add_binary_data(ReverbSuiteImg HEADER_NAME ReverbSuiteImg.h NAMESPACE ReverbSuiteImg SOURCES
    Resources/reverbs/solid_panel.jpg
    Resources/reverbs/solid_gain.jpg
    Resources/reverbs/solid_blend.jpg
    Resources/reverbs/solid_tone.jpg
    Resources/reverbs/solid_led_on.jpg
    Resources/reverbs/solid_wet_on.jpg
    Resources/reverbs/trunk_panel.jpg
    Resources/reverbs/trunk_intensity.jpg
    Resources/reverbs/trunk_normal.jpg
    Resources/reverbs/trunk_dwell.jpg
    Resources/reverbs/trunk_led_on.jpg
    Resources/reverbs/trunk_mike.jpg
    Resources/reverbs/trunk_reverb_on.jpg
    Resources/reverbs/kick_panel.jpg
    Resources/reverbs/kick_knob.jpg
    Resources/reverbs/kick_led_on.jpg
    Resources/reverbs/kick_1976.jpg
    Resources/reverbs/kick_kill.jpg
    Resources/reverbs/kick_window.jpg
    Resources/reverbs/iris_panel.jpg
    Resources/reverbs/iris_knob_time.jpg
    Resources/reverbs/iris_knob_tape.jpg
    Resources/reverbs/iris_led.jpg
    Resources/reverbs/iris_off.jpg
    Resources/reverbs/iris_record.jpg
    Resources/reverbs/iris_rainbow.jpg
    Resources/pedals/spring_window.jpg
    Resources/reverbs/well_panel.jpg
    Resources/reverbs/well_knob.jpg
    Resources/reverbs/well_power_on.jpg
    Resources/reverbs/liz_panel.jpg
    Resources/reverbs/liz_knob.jpg
    Resources/reverbs/liz_led_on.jpg
    Resources/reverbs/liz_lit.jpg
    Resources/reverbs/cat_panel.jpg
    Resources/reverbs/cat_knob.jpg
    Resources/reverbs/cat_prog.jpg
    Resources/reverbs/cat_led_on.jpg
    Resources/reverbs/cat_clip_on.jpg
    Resources/reverbs/cat_power_on.jpg
    Resources/reverbs/fog_panel.jpg
    Resources/reverbs/fog_knob.jpg
    Resources/reverbs/fog_lit.jpg
    Resources/reverbs/fog_bloom.jpg
    Resources/reverbs/fog_sway_on.jpg
    Resources/reverbs/fog_tail_on.jpg
    Resources/reverbs/fog_power_on.jpg
    Resources/reverbs/slam_panel.jpg
    Resources/reverbs/slam_knob_left.jpg
    Resources/reverbs/slam_knob_right.jpg
    Resources/reverbs/slam_hot.jpg
    Resources/reverbs/slam_power_on.jpg
    Resources/reverbs/sheet_panel.jpg
    Resources/reverbs/sheet_knob.jpg
    Resources/reverbs/sheet_small.jpg
    Resources/reverbs/sheet_bass.jpg
    Resources/reverbs/sheet_comp_on.jpg
    Resources/reverbs/sheet_power_on.jpg
    Resources/reverbs/sheet_led_on.jpg
    Resources/reverbs/slam_gate_on.jpg
    Resources/reverbs/slam_open.jpg
    Resources/reverbs/aby_panel.jpg
    Resources/reverbs/aby_knob.jpg
    Resources/reverbs/aby_lit.jpg
    Resources/reverbs/aby_fall.jpg
    Resources/reverbs/aby_on.jpg
    Resources/reverbs/aby_endless.jpg
    Resources/reverbs/az_panel.jpg
    Resources/reverbs/az_bath.jpg
    Resources/reverbs/az_chamber.jpg
    Resources/reverbs/az_pool.jpg
    Resources/reverbs/az_power_on.jpg
    Resources/reverbs/az_dial.jpg
    Resources/reverbs/az_room.jpg
    Resources/reverbs/far_panel.jpg
    Resources/reverbs/far_knob.jpg
    Resources/reverbs/far_led.jpg
    Resources/reverbs/far_on.jpg
    Resources/reverbs/far_locked.jpg
    Resources/pedals/nep_panel.jpg
    Resources/pedals/nep_knob.jpg
    Resources/pedals/nep_led_on.jpg
    Resources/pedals/nep_wet_on.jpg
    Resources/pedals/nep_power_on.jpg
    Resources/pedals/nep_strong.jpg
    Resources/reverbs/surf_panel.jpg
    Resources/reverbs/surf_knob_dwell.jpg
    Resources/reverbs/surf_knob_mixer.jpg
    Resources/reverbs/surf_knob_tone.jpg
    Resources/reverbs/surf_led_on.jpg
    Resources/reverbs/surf_power_on.jpg
    Resources/reverbs/surf_reverb_on.jpg
    Resources/pedals/jolt_panel.jpg
    Resources/pedals/jolt_knob_intensity.jpg
    Resources/pedals/jolt_knob_range.jpg
    Resources/pedals/jolt_led_on.jpg
    Resources/pedals/jolt_power_on.jpg
    Resources/pedals/jolt_wet_on.jpg
    Resources/reverbs/fan_panel.jpg
    Resources/reverbs/fan_knob.jpg
    Resources/reverbs/fan_film.jpg
    Resources/reverbs/fan_on.jpg
    Resources/reverbs/fan_mode.jpg
    Resources/reverbs/fan_two.jpg
    Resources/reverbs/fan_led.jpg
    Resources/reverbs/room_panel.jpg
    Resources/reverbs/room_lit.jpg
    Resources/reverbs/room_cap.jpg
    Resources/reverbs/room_knob_amber.jpg
    Resources/reverbs/room_knob_cream.jpg
    Resources/reverbs/room_knob_blue.jpg
    Resources/reverbs/room_knob_red.jpg
    Resources/reverbs/room_knob_grey.jpg
    Resources/reverbs/room_knob_green.jpg
    Resources/reverbs/room_knob_big.jpg
    Resources/reverbs/room_monitor.png
    Resources/reverbs/room_combo.png
    Resources/reverbs/room_radio.png
    Resources/reverbs/room_feet.png
    Resources/reverbs/room_dynamic.png
    Resources/reverbs/room_condenser.png
    Resources/reverbs/room_r121.png
    Resources/reverbs/room_r4038.png
    Resources/reverbs/room_small_00.jpg
    Resources/reverbs/room_small_01.jpg
    Resources/reverbs/room_small_02.jpg
    Resources/reverbs/room_small_03.jpg
    Resources/reverbs/room_small_04.jpg
    Resources/reverbs/room_small_05.jpg
    Resources/reverbs/room_small_06.jpg
    Resources/reverbs/room_small_07.jpg
    Resources/reverbs/room_small_08.jpg
    Resources/reverbs/room_small_09.jpg
    Resources/reverbs/room_small_10.jpg
    Resources/reverbs/room_medium_00.jpg
    Resources/reverbs/room_medium_01.jpg
    Resources/reverbs/room_medium_02.jpg
    Resources/reverbs/room_medium_03.jpg
    Resources/reverbs/room_medium_04.jpg
    Resources/reverbs/room_medium_05.jpg
    Resources/reverbs/room_medium_06.jpg
    Resources/reverbs/room_medium_07.jpg
    Resources/reverbs/room_medium_08.jpg
    Resources/reverbs/room_medium_09.jpg
    Resources/reverbs/room_medium_10.jpg
    )
set_target_properties(ReverbSuiteImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(REVERB_SOURCES
    Source/reverbs/ReverbSuiteProcessor.cpp
    Source/reverbs/ReverbSuiteEditor.cpp
    Source/reverbs/ReverbFaces.cpp
    Source/reverbs/RoomFace.cpp
    Source/echomini/EchoWidgets.cpp
    Source/vintageroom/VrEngine.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
target_sources(ReverbSuite PRIVATE ${REVERB_SOURCES})

# ---- SP0RTSM4N: two-channel 2x 6L6, 2x12" valve amp with tremolo and spring reverb (S6698), whole circuit
juce_add_plugin(Sportsman
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.sp0rtsm4n"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Sm01
    FORMATS ${FORMATS}
    PRODUCT_NAME "SP0RTSM4N"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(Sportsman PRIVATE
    Source/sportsman/SportsmanProcessor.cpp
    Source/sportsman/SportsmanEditor.cpp
    Source/sportsman/SportsmanFace.cpp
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

juce_add_binary_data(ThunderImg HEADER_NAME ThunderImg.h NAMESPACE ThunderImg SOURCES
    Resources/thunder/panel.jpg
    Resources/thunder/knob.jpg
    Resources/thunder/jack.jpg
    Resources/thunder/toggle.jpg)
set_target_properties(ThunderImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(SupremImg HEADER_NAME SupremImg.h NAMESPACE SupremImg SOURCES
    Resources/suprem/panel_super.jpg
    Resources/suprem/panel_luxor.jpg
    Resources/suprem/knob.jpg
    Resources/suprem/toggle.jpg
    Resources/suprem/toggle_vib.jpg)
set_target_properties(SupremImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

file(GLOB PEDAL_IMAGES CONFIGURE_DEPENDS Resources/pedals/*.jpg)
juce_add_binary_data(PedalImg HEADER_NAME PedalImg.h NAMESPACE PedalImg SOURCES ${PEDAL_IMAGES})
set_target_properties(PedalImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(EchoMiniImg HEADER_NAME EchoMiniImg.h NAMESPACE EchoMiniImg SOURCES
    Resources/echomini/panel.jpg
    Resources/echomini/knob_black.jpg
    Resources/echomini/knob_silver.jpg
    Resources/echomini/key_grey.jpg
    Resources/echomini/key_red.jpg
    Resources/echomini/slider.png)
set_target_properties(EchoMiniImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(EchoSuiteImg HEADER_NAME EchoSuiteImg.h NAMESPACE EchoSuiteImg SOURCES
    Resources/echoes/super_panel.jpg
    Resources/echoes/super_down.jpg
    Resources/echoes/super_small.jpg
    Resources/echoes/super_big.jpg
    Resources/echoes/ng4_panel.jpg
    Resources/echoes/ng4_down.jpg
    Resources/echoes/ng4_top.jpg
    Resources/echoes/ng4_bottom.jpg
    Resources/echoes/baby_panel.jpg
    Resources/echoes/baby_off.jpg
    Resources/echoes/baby_knob.jpg
    Resources/echoes/baby_needle.png
    Resources/echoes/baby_head.png
    Resources/echoes/baby_wheel.png
    Resources/echoes/oil_panel.jpg
    Resources/echoes/oil_down.jpg
    Resources/echoes/oil_can.jpg
    Resources/echoes/oil_knob.jpg
    Resources/echoes/oil_knob_aqua.jpg
    Resources/echoes/slap_panel.jpg
    Resources/echoes/slap_down.jpg
    Resources/echoes/slap_45.jpg
    Resources/echoes/slap_knob_small.jpg
    Resources/echoes/slap_knob_blend.jpg
    Resources/echoes/disc_panel.jpg
    Resources/echoes/disc_down.jpg
    Resources/echoes/disc_spin.jpg
    Resources/echoes/disc_knob.jpg
    Resources/echoes/swiss_panel.jpg
    Resources/echoes/swiss_down.jpg
    Resources/echoes/swiss_reel.jpg
    Resources/echoes/swiss_knob.jpg
    Resources/echoes/siren_panel.jpg
    Resources/echoes/siren_down.jpg
    Resources/echoes/siren_tape.jpg
    Resources/echoes/siren_knob.jpg
    Resources/echoes/siren_slide.png
    Resources/echoes/milan_panel.jpg
    Resources/echoes/milan_down.jpg
    Resources/echoes/milan_knob.jpg
    Resources/echoes/duette_panel.jpg
    Resources/echoes/duette_down.jpg
    Resources/echoes/duette_knob.jpg
    Resources/echoes/duette_delay.jpg)
set_target_properties(EchoSuiteImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(SportsmanImg HEADER_NAME SportsmanImg.h NAMESPACE SportsmanImg SOURCES
    Resources/sportsman/panel.jpg
    Resources/sportsman/knob.jpg
    Resources/sportsman/jack.jpg
    Resources/sportsman/rocker.jpg
    Resources/sportsman/lamp.jpg)
set_target_properties(SportsmanImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

# pictures of the fronts for the gallery: RenderSuite Resources/suite thumbs
juce_add_binary_data(SuiteImg HEADER_NAME SuiteImg.h NAMESPACE SuiteImg SOURCES
    Resources/suite/td.jpg
    Resources/suite/sp.jpg
    Resources/suite/su.jpg
    Resources/suite/dc.jpg)
set_target_properties(SuiteImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(DecadeImg HEADER_NAME DecadeImg.h NAMESPACE DecadeImg SOURCES
    Resources/decade/panel.jpg
    Resources/decade/knob_pre.jpg
    Resources/decade/knob_post.jpg
    Resources/decade/knob_eq.jpg)
set_target_properties(DecadeImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

foreach(t DecadeOct Century Bass400 Honey City Tube2 Sans Ps41 B115 Pignose RockAce Masters G257 Mahaffay Amper Thunder Suprem EchoMini Sportsman GuitarSuite PedalBoard Gold51 EchoSuite VintageRoom ReverbSuite)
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

target_link_libraries(DecadeOct PRIVATE DecadeImg)
target_link_libraries(Pignose PRIVATE PignoseImg)
target_link_libraries(Mahaffay PRIVATE MahaffayImg)
target_link_libraries(Amper PRIVATE AmperImg)
target_link_libraries(Thunder PRIVATE ThunderImg)
target_link_libraries(Suprem PRIVATE SupremImg)
target_link_libraries(Sportsman PRIVATE SportsmanImg)
target_link_libraries(EchoMini PRIVATE EchoMiniImg)
target_link_libraries(EchoSuite PRIVATE EchoSuiteImg EchoMiniImg)
target_link_libraries(VintageRoom PRIVATE Tk46Data)
target_link_libraries(ReverbSuite PRIVATE ReverbSuiteImg)
target_link_libraries(PedalBoard PRIVATE PedalImg)
target_link_libraries(Gold51 PRIVATE PedalImg)
target_link_libraries(GuitarSuite PRIVATE SuiteImg ThunderImg SportsmanImg SupremImg DecadeImg)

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
    target_sources(RenderTest PRIVATE tests/render_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/decade/DecadeFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderTest PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Decade Oct")
    target_link_libraries(RenderTest PRIVATE DecadeImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(ProcessDic4de PRODUCT_NAME "ProcessDic4de")
    target_sources(ProcessDic4de PRIVATE tests/process_dic4de.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/decade/DecadeFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(ProcessDic4de PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(ProcessDic4de PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Decade Oct")
    target_link_libraries(ProcessDic4de PRIVATE DecadeImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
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
    juce_add_console_app(RenderThunder PRODUCT_NAME "RenderThunder")
    target_sources(RenderThunder PRIVATE tests/render_thunder.cpp Source/thunder/ThunderProcessor.cpp Source/thunder/ThunderEditor.cpp Source/thunder/ThunderFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderThunder PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderThunder PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="THUND3R")
    target_link_libraries(RenderThunder PRIVATE ThunderImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderSuprem PRODUCT_NAME "RenderSuprem")
    target_sources(RenderSuprem PRIVATE tests/render_suprem.cpp Source/suprem/SupremProcessor.cpp Source/suprem/SupremEditor.cpp Source/suprem/SupremFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderSuprem PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderSuprem PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="SUPR3M")
    target_link_libraries(RenderSuprem PRIVATE SupremImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderSuite PRODUCT_NAME "RenderSuite")
    target_sources(RenderSuite PRIVATE tests/render_suite.cpp Source/suite/GuitarSuite.cpp ${SUITE_SOURCES})
    target_compile_options(RenderSuite PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderSuite PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="ZURR4 GU1T4R")
    target_link_libraries(RenderSuite PRIVATE SuiteImg ThunderImg SportsmanImg SupremImg DecadeImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    foreach(p PedalBoard Gold51)
    juce_add_console_app(Render${p} PRODUCT_NAME "Render${p}")
        target_sources(Render${p} PRIVATE tests/render_pedals.cpp Source/pedals/${p}.cpp ${PEDAL_SOURCES})
        target_compile_options(Render${p} PRIVATE -fno-math-errno -ffp-contract=fast)
        target_compile_definitions(Render${p} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="${p}")
        target_link_libraries(Render${p} PRIVATE PedalImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
            PUBLIC juce::juce_recommended_config_flags)
    endforeach()
    juce_add_console_app(RenderEchoMini PRODUCT_NAME "RenderEchoMini")
    target_sources(RenderEchoMini PRIVATE tests/render_echomini.cpp Source/echomini/EchoMiniProcessor.cpp Source/echomini/EchoMiniEditor.cpp Source/echomini/EchoWidgets.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderEchoMini PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderEchoMini PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="3CH0 M1N1")
    target_link_libraries(RenderEchoMini PRIVATE EchoMiniImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderVintageRoom PRODUCT_NAME "RenderVintageRoom")
    target_sources(RenderVintageRoom PRIVATE tests/render_vintageroom.cpp Source/vintageroom/VrProcessor.cpp Source/vintageroom/VrEditor.cpp Source/vintageroom/VrEngine.cpp Source/vintageroom/VrBody.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderVintageRoom PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderVintageRoom PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="V1NT4GE R00M")
    target_link_libraries(RenderVintageRoom PRIVATE Tk46Data DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderReverbSuite PRODUCT_NAME "RenderReverbSuite")
    target_sources(RenderReverbSuite PRIVATE tests/render_reverbsuite.cpp ${REVERB_SOURCES})
    target_compile_options(RenderReverbSuite PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderReverbSuite PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="ZURR4 R3V3RB")
    target_link_libraries(RenderReverbSuite PRIVATE ReverbSuiteImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderEchoSuite PRODUCT_NAME "RenderEchoSuite")
    target_sources(RenderEchoSuite PRIVATE tests/render_echosuite.cpp ${ECHO_SOURCES})
    target_compile_options(RenderEchoSuite PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderEchoSuite PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="ZURR4 3CH0")
    target_link_libraries(RenderEchoSuite PRIVATE EchoSuiteImg EchoMiniImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderSportsman PRODUCT_NAME "RenderSportsman")
    target_sources(RenderSportsman PRIVATE tests/render_sportsman.cpp Source/sportsman/SportsmanProcessor.cpp Source/sportsman/SportsmanEditor.cpp Source/sportsman/SportsmanFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderSportsman PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderSportsman PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="SP0RTSM4N")
    target_link_libraries(RenderSportsman PRIVATE SportsmanImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderAmper PRODUCT_NAME "RenderAmper")
    target_sources(RenderAmper PRIVATE tests/render_amper.cpp Source/amper/AmperProcessor.cpp Source/amper/AmperEditor.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderAmper PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderAmper PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="4MPER")
    target_link_libraries(RenderAmper PRIVATE AmperImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
endif()
