cmake_minimum_required(VERSION 3.22)

project(DecadeOct VERSION 0.4.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_definitions(_USE_MATH_DEFINES NOMINMAX)
    add_compile_options(/utf-8 /bigobj)
endif()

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
# AAX, for Pro Tools: only the plugins that ask for it, and only with -DZURRA_AAX=ON (a Mac or Windows). JUCE brings the AAX SDK
# with it, so nothing of Avid's goes into this repository. Unsigned, it opens in Pro Tools Developer alone: the signature (PACE)
# is put on the finished plugin, outside of here.
option(ZURRA_AAX "Build the AAX of the plugins that have one" OFF)
set(AAX_FORMAT "")
if(ZURRA_AAX AND (APPLE OR WIN32))
    set(AAX_FORMAT AAX)
endif()

juce_add_plugin(DecadeOct
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.decadeoct"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Dc10
    FORMATS ${FORMATS} ${AAX_FORMAT}
    PRODUCT_NAME "DIC4DE"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AAX_CATEGORY Harmonic
    AAX_COPY_DIR "${CMAKE_BINARY_DIR}/aax-copy"      # the folder of Pro Tools needs an administrator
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
    Source/city/CityFace.cpp
    Source/ui/AdvancedPanel.cpp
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
    Source/honey/HoneyFace.cpp
    Source/ui/AdvancedPanel.cpp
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
    Source/tube2/Tube2Face.cpp
    Source/ui/AdvancedPanel.cpp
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
    Source/sans/SansFace.cpp
    Source/ui/AdvancedPanel.cpp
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
    Source/ps41/Ps41Face.cpp
    Source/ui/AdvancedPanel.cpp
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
    Source/b115/B115Face.cpp
    Source/ui/AdvancedPanel.cpp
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
    Source/pignose/PignoseFace.cpp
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
    Source/rockace/RockAceFace.cpp
    Source/ui/AdvancedPanel.cpp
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
    Source/g257/G257Face.cpp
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
    Source/mahaffay/MahaffayFace.cpp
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

# ---- The suites: every guitar amp in one plugin, every bass amp in another (Source/suite; the lists are in GuitarSuite.cpp
# and BassSuite.cpp)
set(SUITE_SOURCES       # the plugin itself, and the amps that are in both
    Source/suite/SuiteProcessor.cpp
    Source/suite/SuiteEditor.cpp
    Source/suite/AmpGallery.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp
    Source/suite/Ps41Entry.cpp
    Source/ps41/Ps41Face.cpp
    Source/suite/CityEntry.cpp
    Source/city/CityFace.cpp
    Source/suite/SansEntry.cpp
    Source/sans/SansFace.cpp)
set(SUITE_IMAGES SuiteImg Ps41Data CityImg SansImg)
set(GUITAR_SOURCES Source/suite/GuitarSuite.cpp ${SUITE_SOURCES}
    Source/suite/ThunderEntry.cpp
    Source/suite/SportsmanEntry.cpp
    Source/suite/SupremEntry.cpp
    Source/suite/DecadeEntry.cpp
    Source/suite/MahaffayEntry.cpp
    Source/suite/PignoseEntry.cpp
    Source/suite/AmperEntry.cpp
    Source/suite/HoneyEntry.cpp
    Source/suite/Tube2Entry.cpp
    Source/suite/RockAceEntry.cpp
    Source/suite/G257Entry.cpp
    Source/g257/G257Face.cpp
    Source/rockace/RockAceFace.cpp
    Source/honey/HoneyFace.cpp
    Source/tube2/Tube2Face.cpp
    Source/mahaffay/MahaffayFace.cpp
    Source/pignose/PignoseFace.cpp
    Source/amper/AmperFace.cpp
    Source/decade/DecadeFace.cpp
    Source/thunder/ThunderFace.cpp
    Source/sportsman/SportsmanFace.cpp
    Source/suprem/SupremFace.cpp
    Source/suite/CommanderEntry.cpp
    Source/commander/CommanderFace.cpp
    Source/suite/CameranoEntry.cpp
    Source/camerano/CameranoFace.cpp
    Source/suite/Tr70Entry.cpp
    Source/tr70/Tr70Face.cpp
    Source/suite/MvalveEntry.cpp
    Source/mvalve/MvalveFace.cpp
    Source/suite/SpectraEntry.cpp
    Source/spectra/SpectraFace.cpp
    Source/suite/SaturnEntry.cpp
    Source/saturn/SaturnFace.cpp
    Source/suite/CrocoEntry.cpp
    Source/croco/CrocoFace.cpp
    Source/suite/MaderaEntry.cpp
    Source/madera/MaderaFace.cpp
    Source/suite/TriunfoEntry.cpp
    Source/triunfo/TriunfoFace.cpp
    Source/suite/AgudoEntry.cpp
    Source/agudo/AgudoFace.cpp
    Source/suite/Gold100Entry.cpp
    Source/gold100/Gold100Face.cpp)
set(GUITAR_IMAGES ${SUITE_IMAGES} ThunderImg SportsmanImg SupremImg DecadeImg MahaffayImg PignoseImg AmperImg HoneyImg Tube2Img RockAceImg G257Data CommanderImg CameranoImg Tr70Img MvalveImg SpectraImg SaturnImg CrocoImg MaderaImg TriunfoImg AgudoImg Gold100Img)
set(BASS_SOURCES Source/suite/BassSuite.cpp ${SUITE_SOURCES}
    Source/suite/B400Entry.cpp
    Source/b400/B400Face.cpp
    Source/suite/CenturyEntry.cpp
    Source/century/CenturyFace.cpp
    Source/suite/B115Entry.cpp
    Source/b115/B115Face.cpp
    Source/suite/BassKingEntry.cpp
    Source/bassking/BassKingFace.cpp
    Source/suite/SinmarcEntry.cpp
    Source/sinmarc/SinmarcFace.cpp
    Source/suite/SiberiaEntry.cpp
    Source/siberia/SiberiaFace.cpp
    Source/suite/ColiseumEntry.cpp
    Source/coliseum/ColiseumFace.cpp
    Source/suite/FuturamaEntry.cpp
    Source/futurama/FuturamaFace.cpp
    Source/suite/BarbaraEntry.cpp
    Source/barbara/BarbaraFace.cpp
    Source/suite/AgudoEntry.cpp
    Source/agudo/AgudoFace.cpp)
set(BASS_IMAGES ${SUITE_IMAGES} B400Img CenturyImg B115Img BassKingImg SinmarcImg SiberiaImg ColiseumImg FuturamaImg BarbaraImg AgudoImg)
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

target_sources(GuitarSuite PRIVATE ${GUITAR_SOURCES})

juce_add_plugin(BassSuite
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.basssuite"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Bu01
    FORMATS ${FORMATS}
    PRODUCT_NAME "ZURR4 B4SS"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion)

target_sources(BassSuite PRIVATE ${BASS_SOURCES})

# ---- Pedals: ZURR4 P3D4LS (five slots in series) and the single ones, the same code with one fixed slot (Source/pedals)
set(PEDAL_SOURCES
    Source/pedals/PedalProcessor.cpp
    Source/pedals/PedalEditor.cpp
    Source/pedals/PedalView.cpp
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

# ---- CH1CL3: the silver bass line box in fuchsia (an instrument: MIDI in), with some of the pedals' circuits as its distortion
# ---- what every synth shares: the row of eight pedals (Source/synthfx/PedalRow.h says how to use it). Link SynthFxImg too
set(SYNTH_FX_SOURCES
    Source/synthfx/PedalRow.cpp
    Source/synthfx/PedalRowView.cpp
    Source/synthfx/ScreenField.cpp
    Source/pedals/PedalView.cpp
    Source/pedals/Pedals.cpp)
set(ACID_SOURCES
    ${SYNTH_FX_SOURCES}
    Source/acidbox/AcidProcessor.cpp
    Source/acidbox/AcidEditor.cpp
    Source/acidbox/StepEditor.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
juce_add_plugin(AcidBox
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.acidbox"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Ac03
    FORMATS ${FORMATS}
    PRODUCT_NAME "CH1CL3"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth)
target_sources(AcidBox PRIVATE ${ACID_SOURCES})

# ---- 2SIX: two of the Italian six voice polysynth of 1983 (an instrument: MIDI in)
set(SIX_SOURCES
    ${SYNTH_FX_SOURCES}
    Source/six/SixProcessor.cpp
    Source/six/SixEditor.cpp
    Source/six/SeqEditor.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
juce_add_plugin(Six
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.2six"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Sx06
    FORMATS ${FORMATS}
    PRODUCT_NAME "2SIX"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth)
target_sources(Six PRIVATE ${SIX_SOURCES})

# ---- 2VC0: late Soviet two-VCO monosynth (an instrument: MIDI in, and a guitar or bass at its audio input)
set(TWOVCO_SOURCES
    ${SYNTH_FX_SOURCES}
    Source/twovco/TwoVcoProcessor.cpp
    Source/twovco/TwoVcoEditor.cpp
    Source/twovco/StepGrid.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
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
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth)
target_sources(TwoVco PRIVATE ${TWOVCO_SOURCES})

# ---- CU4SIT0N3: the one bit pocket keyboard of 1981 in fluorescent yellow (an instrument: MIDI in). Source/steps is its arpeggiator and step player, for any synth
set(NATILLA_SOURCES
    ${SYNTH_FX_SOURCES}
    Source/natilla/NatillaProcessor.cpp
    Source/natilla/NatillaEditor.cpp
    Source/steps/StepGrid.cpp
    Source/steps/BeatGrid.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
juce_add_plugin(Natilla
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.natilla"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Nt01
    FORMATS ${FORMATS}
    PRODUCT_NAME "CU4SIT0N3"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth)
target_sources(Natilla PRIVATE ${NATILLA_SOURCES})

# ---- CL4SSICB04RD: an organ of two manuals with the machines of the sixties and seventies inside (an instrument: MIDI in)
set(CLASSIC_SOURCES
    ${SYNTH_FX_SOURCES}
    Source/classic/ClassicProcessor.cpp
    Source/classic/ClassicEditor.cpp
    Source/steps/StepGrid.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
juce_add_plugin(ClassicBoard
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.classicboard"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Cb01
    FORMATS ${FORMATS}
    PRODUCT_NAME "CL4SSICB04RD"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth)
target_sources(ClassicBoard PRIVATE ${CLASSIC_SOURCES})

# ---- TR31NT4: a rhythm programmer of 1991 (an instrument: MIDI in, stereo out and eight more outs). It carries no samples: Source/drumbox/Waves.h
set(DRUM_SOURCES
    ${SYNTH_FX_SOURCES}
    Source/drumbox/DrumProcessor.cpp
    Source/drumbox/DrumEditor.cpp
    Source/drumbox/DrumGrid.cpp
    Source/drumbox/DrumBrowser.cpp
    Source/drumbox/SoundBrowser.cpp
    Source/drumbox/Clips.cpp
    Source/drumbox/Live.cpp
    Source/drumbox/Sounds.cpp
    Source/drumbox/Waves.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)
juce_add_plugin(DrumBox
    COMPANY_NAME "Zurra"
    BUNDLE_ID "com.casero.drumbox"
    PLUGIN_MANUFACTURER_CODE Csro
    PLUGIN_CODE Tr30
    FORMATS ${FORMATS}
    PRODUCT_NAME "TR31NT4"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Drum)
target_sources(DrumBox PRIVATE ${DRUM_SOURCES})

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
    Source/amper/AmperFace.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

target_sources(Bass400 PRIVATE
    Source/b400/B400Processor.cpp
    Source/b400/B400Editor.cpp
    Source/b400/B400Face.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

target_sources(Century PRIVATE
    Source/century/CenturyProcessor.cpp
    Source/century/CenturyEditor.cpp
    Source/century/CenturyFace.cpp
    Source/ui/AdvancedPanel.cpp
    Source/ui/Common.cpp)

juce_add_binary_data(DecadeOctData SOURCES
    Resources/fonts/Anton-Regular.ttf
    Resources/fonts/ArchivoNarrow-SemiBold.ttf
    Resources/fonts/Inter-Bold.ttf
    Resources/fonts/Inter-Medium.ttf
    Resources/fonts/Michroma-Regular.ttf)
set_target_properties(DecadeOctData PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(HoneyImg HEADER_NAME HoneyImg.h NAMESPACE HoneyImg SOURCES
    Resources/honey/panel.jpg
    Resources/honey/knob.jpg)
set_target_properties(HoneyImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(Tube2Img HEADER_NAME Tube2Img.h NAMESPACE Tube2Img SOURCES
    Resources/tube2/panel.jpg
    Resources/tube2/knob_strip.jpg)
set_target_properties(Tube2Img PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(RockAceImg HEADER_NAME RockAceImg.h NAMESPACE RockAceImg SOURCES
    Resources/rockace/btn_down_fetman.jpg
    Resources/rockace/btn_down_guitar.jpg
    Resources/rockace/btn_down_metal.jpg
    Resources/rockace/btn_down_mockman.jpg
    Resources/rockace/btn_down_x100.jpg
    Resources/rockace/btn_up_fetman.jpg
    Resources/rockace/btn_up_guitar.jpg
    Resources/rockace/btn_up_metal.jpg
    Resources/rockace/btn_up_mockman.jpg
    Resources/rockace/btn_up_x100.jpg
    Resources/rockace/led_on_fetman.jpg
    Resources/rockace/led_on_guitar.jpg
    Resources/rockace/led_on_metal.jpg
    Resources/rockace/led_on_mockman.jpg
    Resources/rockace/led_on_x100.jpg
    Resources/rockace/lid_strip_fetman.jpg
    Resources/rockace/lid_strip_guitar.jpg
    Resources/rockace/lid_strip_metal.jpg
    Resources/rockace/lid_strip_mockman.jpg
    Resources/rockace/lid_strip_x100.jpg
    Resources/rockace/panel_fetman.jpg
    Resources/rockace/panel_guitar.jpg
    Resources/rockace/panel_metal.jpg
    Resources/rockace/panel_mockman.jpg
    Resources/rockace/panel_x100.jpg
    Resources/rockace/volume_strip_fetman.jpg
    Resources/rockace/volume_strip_guitar.jpg
    Resources/rockace/volume_strip_metal.jpg
    Resources/rockace/volume_strip_mockman.jpg
    Resources/rockace/volume_strip_x100.jpg)
set_target_properties(RockAceImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(Ps41Data HEADER_NAME Ps41Data.h NAMESPACE Ps41Data SOURCES
    Resources/ps41/ps41_plate.jpg
    Resources/ps41/ps41_knob_strip.png)
set_target_properties(Ps41Data PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(CityImg HEADER_NAME CityImg.h NAMESPACE CityImg SOURCES
    Resources/city/panel.jpg
    Resources/city/knob.jpg)
set_target_properties(CityImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(SansImg HEADER_NAME SansImg.h NAMESPACE SansImg SOURCES
    Resources/sans/panel.jpg
    Resources/sans/panel_on.jpg
    Resources/sans/knob_level.jpg
    Resources/sans/knob_high.jpg
    Resources/sans/knob_presence.jpg
    Resources/sans/knob_drive.jpg)
set_target_properties(SansImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(G257Data HEADER_NAME G257Images.h NAMESPACE G257Images SOURCES
    Resources/g257/plate.jpg
    Resources/g257/reel0.jpg
    Resources/g257/reel1.jpg
    Resources/g257/knob.jpg
    Resources/g257/eye.jpg
    Resources/g257/keyred.jpg
    Resources/g257/keyyellow.jpg
    Resources/g257/keygreen.jpg)
set_target_properties(G257Data PROPERTIES POSITION_INDEPENDENT_CODE ON)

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
# the synths carry eight of them: the same names, only their pictures
file(GLOB SYNTH_FX_IMAGES CONFIGURE_DEPENDS Resources/pedals/rat_*.jpg Resources/pedals/foot_*.jpg Resources/pedals/saw_*.jpg Resources/pedals/beat_*.jpg
    Resources/pedals/lover_*.jpg Resources/pedals/tide_*.jpg Resources/pedals/champ_*.jpg Resources/pedals/blend_*.jpg)
list(FILTER SYNTH_FX_IMAGES EXCLUDE REGEX "beat_(treadle|panel|touch|sine|spikes|fuzz_on|wah_on)")
file(GLOB SYNTH_FX_OWN CONFIGURE_DEPENDS Resources/synthfx/*.jpg)      # Z4P4T34D0 without its treadle
juce_add_binary_data(SynthFxImg HEADER_NAME PedalImg.h NAMESPACE PedalImg SOURCES ${SYNTH_FX_IMAGES} ${SYNTH_FX_OWN})
set_target_properties(SynthFxImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(AcidImg HEADER_NAME AcidImg.h NAMESPACE AcidImg SOURCES
    Resources/acidbox/face.jpg Resources/acidbox/screen.jpg Resources/acidbox/square.jpg Resources/acidbox/neg2.jpg Resources/acidbox/hostoff.jpg
    Resources/acidbox/mid.jpg Resources/acidbox/big.jpg Resources/acidbox/pair.jpg Resources/acidbox/small.jpg Resources/acidbox/dist.jpg Resources/acidbox/mode.jpg)
set_target_properties(AcidImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(SixImg HEADER_NAME SixImg.h NAMESPACE SixImg SOURCES
    Resources/six/panel.jpg Resources/six/lit.jpg Resources/six/main.jpg Resources/six/band.jpg)
set_target_properties(SixImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(TwoVcoImg HEADER_NAME TwoVcoImg.h NAMESPACE TwoVcoImg SOURCES
    Resources/twovco/new.jpg Resources/twovco/mid.jpg Resources/twovco/old.jpg Resources/twovco/lit.jpg Resources/twovco/keys.jpg Resources/twovco/keysold.jpg
    Resources/twovco/big.jpg Resources/twovco/small.jpg Resources/twovco/cap.png Resources/twovco/capred.png)
set_target_properties(TwoVcoImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(NatillaImg HEADER_NAME NatillaImg.h NAMESPACE NatillaImg SOURCES
    Resources/natilla/face.jpg Resources/natilla/handle.png)
set_target_properties(NatillaImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
file(GLOB CLASSIC_PICTURES CONFIGURE_DEPENDS Resources/classic/*.jpg)      # from project-files blender/cl4ssicb04rd
juce_add_binary_data(ClassicImg HEADER_NAME ClassicImg.h NAMESPACE ClassicImg SOURCES ${CLASSIC_PICTURES})
set_target_properties(ClassicImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(DrumImg HEADER_NAME DrumImg.h NAMESPACE DrumImg SOURCES
    Resources/drumbox/face.jpg Resources/drumbox/screen.jpg Resources/drumbox/wheel.jpg Resources/drumbox/capv.jpg Resources/drumbox/caph.jpg)
set_target_properties(DrumImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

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

juce_add_binary_data(CommanderImg HEADER_NAME CommanderImg.h NAMESPACE CommanderImg SOURCES
    Resources/commander/panel.jpg
    Resources/commander/panel_on.jpg
    Resources/commander/knob_light.jpg
    Resources/commander/knob_dark.jpg)
set_target_properties(CommanderImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(CameranoImg HEADER_NAME CameranoImg.h NAMESPACE CameranoImg SOURCES
    Resources/camerano/panel.jpg
    Resources/camerano/panel_on.jpg
    Resources/camerano/knob.jpg)
set_target_properties(CameranoImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(BassKingImg HEADER_NAME BassKingImg.h NAMESPACE BassKingImg SOURCES
    Resources/bassking/panel.jpg
    Resources/bassking/ring.jpg
    Resources/bassking/bar.jpg
    Resources/bassking/alu.jpg
    Resources/bassking/red.jpg
    Resources/bassking/black.jpg)
set_target_properties(BassKingImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(SiberiaImg HEADER_NAME SiberiaImg.h NAMESPACE SiberiaImg SOURCES
    Resources/siberia/panel.jpg
    Resources/siberia/panel_on.jpg
    Resources/siberia/knob.jpg
    Resources/siberia/toggle.jpg
    Resources/siberia/bright.jpg)
set_target_properties(SiberiaImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(ColiseumImg HEADER_NAME ColiseumImg.h NAMESPACE ColiseumImg SOURCES
    Resources/coliseum/panel.jpg
    Resources/coliseum/knob.jpg
    Resources/coliseum/slide.jpg
    Resources/coliseum/jack1.jpg
    Resources/coliseum/jack2.jpg
    Resources/coliseum/pol.jpg
    Resources/coliseum/pow.jpg)
set_target_properties(ColiseumImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(FuturamaImg HEADER_NAME FuturamaImg.h NAMESPACE FuturamaImg SOURCES
    Resources/futurama/panel.jpg
    Resources/futurama/knob.jpg
    Resources/futurama/lamp.jpg
    Resources/futurama/jack1.jpg
    Resources/futurama/jack2.jpg)
set_target_properties(FuturamaImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(BarbaraImg HEADER_NAME BarbaraImg.h NAMESPACE BarbaraImg SOURCES
    Resources/barbara/panel.jpg
    Resources/barbara/knob.jpg
    Resources/barbara/sw.jpg
    Resources/barbara/led.jpg)
set_target_properties(BarbaraImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(SinmarcImg HEADER_NAME SinmarcImg.h NAMESPACE SinmarcImg SOURCES
    Resources/sinmarc/panel.jpg
    Resources/sinmarc/panel_on1.jpg
    Resources/sinmarc/panel_on2.jpg
    Resources/sinmarc/knob.jpg)
set_target_properties(SinmarcImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(Tr70Img HEADER_NAME Tr70Img.h NAMESPACE Tr70Img SOURCES
    Resources/tr70/panel.jpg
    Resources/tr70/panel_on.jpg
    Resources/tr70/knob.jpg)
set_target_properties(Tr70Img PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(MvalveImg HEADER_NAME MvalveImg.h NAMESPACE MvalveImg SOURCES
    Resources/mvalve/panel.jpg
    Resources/mvalve/panel_on.jpg
    Resources/mvalve/knob.jpg)
set_target_properties(MvalveImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(MaderaImg HEADER_NAME MaderaImg.h NAMESPACE MaderaImg SOURCES
    Resources/madera/panel.jpg
    Resources/madera/panel_on.jpg
    Resources/madera/knob.png
    Resources/madera/handle1.png
    Resources/madera/handle2.png)
set_target_properties(MaderaImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(TriunfoImg HEADER_NAME TriunfoImg.h NAMESPACE TriunfoImg SOURCES
    Resources/triunfo/panel.jpg
    Resources/triunfo/panel_on.jpg
    Resources/triunfo/knob.jpg)
set_target_properties(TriunfoImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(Gold100Img HEADER_NAME Gold100Img.h NAMESPACE Gold100Img SOURCES
    Resources/gold100/panel.jpg
    Resources/gold100/panel_on.jpg
    Resources/gold100/knob.jpg)
set_target_properties(Gold100Img PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(AgudoImg HEADER_NAME AgudoImg.h NAMESPACE AgudoImg SOURCES
    Resources/agudo/panel.jpg
    Resources/agudo/panel_on.jpg
    Resources/agudo/knob_pointer.jpg
    Resources/agudo/knob_leather.jpg
    Resources/agudo/knob_metal.jpg)
set_target_properties(AgudoImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(CrocoImg HEADER_NAME CrocoImg.h NAMESPACE CrocoImg SOURCES
    Resources/croco/panel.jpg
    Resources/croco/panel_on.jpg
    Resources/croco/knob.jpg)
set_target_properties(CrocoImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(SpectraImg HEADER_NAME SpectraImg.h NAMESPACE SpectraImg SOURCES
    Resources/spectra/panel.jpg
    Resources/spectra/panel_on.jpg
    Resources/spectra/knob.jpg)
set_target_properties(SpectraImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(SaturnImg HEADER_NAME SaturnImg.h NAMESPACE SaturnImg SOURCES
    Resources/saturn/panel.jpg
    Resources/saturn/panel_on.jpg
    Resources/saturn/knob.jpg)
set_target_properties(SaturnImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

# pictures of the fronts for the gallery: RenderSuite Resources/suite thumbs
juce_add_binary_data(SuiteImg HEADER_NAME SuiteImg.h NAMESPACE SuiteImg SOURCES
    Resources/suite/td.jpg
    Resources/suite/sp.jpg
    Resources/suite/su.jpg
    Resources/suite/dc.jpg
    Resources/suite/mh.jpg
    Resources/suite/pg.jpg
    Resources/suite/am.jpg
    Resources/suite/hy.jpg
    Resources/suite/t2.jpg
    Resources/suite/ra.jpg
    Resources/suite/g2.jpg
    Resources/suite/ps.jpg
    Resources/suite/ct.jpg
    Resources/suite/sn.jpg
    Resources/suite/cm.jpg
    Resources/suite/ca.jpg
    Resources/suite/b4.jpg
    Resources/suite/cn.jpg
    Resources/suite/b1.jpg
    Resources/suite/cm.jpg
    Resources/suite/bk.jpg
    Resources/suite/sm.jpg
    Resources/suite/sf.jpg
    Resources/suite/sb.jpg
    Resources/suite/mv.jpg
    Resources/suite/s2.jpg
    Resources/suite/sa.jpg
    Resources/suite/cr.jpg
    Resources/suite/md.jpg
    Resources/suite/tf.jpg
    Resources/suite/cl.jpg
    Resources/suite/fu.jpg
    Resources/suite/br.jpg
    Resources/suite/ag.jpg
    Resources/suite/gd.jpg)
set_target_properties(SuiteImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(DecadeImg HEADER_NAME DecadeImg.h NAMESPACE DecadeImg SOURCES
    Resources/decade/panel.jpg
    Resources/decade/knob_pre.jpg
    Resources/decade/knob_post.jpg
    Resources/decade/knob_eq.jpg)
set_target_properties(DecadeImg PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_binary_data(B400Img HEADER_NAME B400Img.h NAMESPACE B400Img SOURCES
    Resources/b400/panel.jpg
    Resources/b400/knob_vol.jpg
    Resources/b400/knob_dist.jpg
    Resources/b400/knob_band.jpg)
set_target_properties(B400Img PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(CenturyImg HEADER_NAME CenturyImg.h NAMESPACE CenturyImg SOURCES
    Resources/century/panel.jpg
    Resources/century/knob_small.jpg
    Resources/century/knob_mid.jpg
    Resources/century/knob_freq.jpg
    Resources/century/knob_post.jpg)
set_target_properties(CenturyImg PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(B115Img HEADER_NAME B115Img.h NAMESPACE B115Img SOURCES
    Resources/b115/panel.jpg
    Resources/b115/knob_strip.jpg
    Resources/b115/rocker_lo_on.jpg
    Resources/b115/rocker_hi_on.jpg
    Resources/b115/jewel_off.jpg)
set_target_properties(B115Img PROPERTIES POSITION_INDEPENDENT_CODE ON)

foreach(t DecadeOct Century Bass400 Honey City Tube2 Sans Ps41 B115 Pignose RockAce Masters G257 Mahaffay Amper Thunder Suprem EchoMini Sportsman GuitarSuite BassSuite PedalBoard Gold51 EchoSuite VintageRoom ReverbSuite AcidBox Six TwoVco DrumBox Natilla ClassicBoard)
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
target_link_libraries(Honey PRIVATE HoneyImg)
target_link_libraries(Tube2 PRIVATE Tube2Img)
target_link_libraries(RockAce PRIVATE RockAceImg)
target_link_libraries(G257 PRIVATE G257Data)
target_link_libraries(Ps41 PRIVATE Ps41Data)
target_link_libraries(City PRIVATE CityImg)
target_link_libraries(Century PRIVATE CenturyImg)
target_link_libraries(Bass400 PRIVATE B400Img)
target_link_libraries(B115 PRIVATE B115Img)
target_link_libraries(Sans PRIVATE SansImg)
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
target_link_libraries(AcidBox PRIVATE SynthFxImg AcidImg)
target_link_libraries(Six PRIVATE SynthFxImg SixImg)
target_link_libraries(TwoVco PRIVATE SynthFxImg TwoVcoImg)
target_link_libraries(Natilla PRIVATE SynthFxImg NatillaImg)
target_link_libraries(ClassicBoard PRIVATE SynthFxImg ClassicImg)
target_link_libraries(DrumBox PRIVATE SynthFxImg DrumImg)
target_link_libraries(GuitarSuite PRIVATE ${GUITAR_IMAGES})
target_link_libraries(BassSuite PRIVATE ${BASS_IMAGES})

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
    target_sources(RenderB400 PRIVATE tests/render_b400.cpp Source/b400/B400Processor.cpp Source/b400/B400Editor.cpp Source/b400/B400Face.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderB400 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderB400 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="B4SS 400")
    target_link_libraries(RenderB400 PRIVATE B400Img DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(DenoiseTest PRODUCT_NAME "DenoiseTest")
    target_sources(DenoiseTest PRIVATE tests/denoise/test_plugin.cpp Source/denoise/PluginProcessor.cpp Source/denoise/PluginEditor.cpp)
    target_compile_definitions(DenoiseTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Denoise" JucePlugin_Build_Standalone=0 ZURRA_HAS_LOGO=0)
    target_link_libraries(DenoiseTest PRIVATE DenoiseData juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderCity PRODUCT_NAME "RenderCity")
    target_sources(RenderCity PRIVATE tests/render_city.cpp Source/city/CityProcessor.cpp Source/city/CityEditor.cpp Source/city/CityFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderCity PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderCity PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="C1TY 120")
    target_link_libraries(RenderCity PRIVATE CityImg DecadeOctData juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderHoney PRODUCT_NAME "RenderHoney")
    target_sources(RenderHoney PRIVATE tests/render_honey.cpp Source/honey/HoneyProcessor.cpp Source/honey/HoneyEditor.cpp Source/honey/HoneyFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderHoney PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderHoney PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="HON3Y")
    target_link_libraries(RenderHoney PRIVATE HoneyImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderCentury PRODUCT_NAME "RenderCentury")
    target_sources(RenderCentury PRIVATE tests/render_century.cpp Source/century/CenturyProcessor.cpp Source/century/CenturyEditor.cpp Source/century/CenturyFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderCentury PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderCentury PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="C3NTURY")
    target_link_libraries(RenderCentury PRIVATE CenturyImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderTube2 PRODUCT_NAME "RenderTube2")
    target_sources(RenderTube2 PRIVATE tests/render_tube2.cpp Source/tube2/Tube2Processor.cpp Source/tube2/Tube2Editor.cpp Source/tube2/Tube2Face.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderTube2 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderTube2 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="TUB3 II")
    target_link_libraries(RenderTube2 PRIVATE Tube2Img DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderSans PRODUCT_NAME "RenderSans")
    target_sources(RenderSans PRIVATE tests/render_sans.cpp Source/sans/SansProcessor.cpp Source/sans/SansEditor.cpp Source/sans/SansFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderSans PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderSans PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="S4NS CL4SSIC")
    target_link_libraries(RenderSans PRIVATE SansImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderPs41 PRODUCT_NAME "RenderPs41")
    target_sources(RenderPs41 PRIVATE tests/render_ps41.cpp Source/ps41/Ps41Processor.cpp Source/ps41/Ps41Editor.cpp Source/ps41/Ps41Face.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderPs41 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderPs41 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="PS4-1")
    target_link_libraries(RenderPs41 PRIVATE Ps41Data DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderB115 PRODUCT_NAME "RenderB115")
    target_sources(RenderB115 PRIVATE tests/render_b115.cpp Source/b115/B115Processor.cpp Source/b115/B115Editor.cpp Source/b115/B115Face.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderB115 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderB115 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="B1-15R")
    target_link_libraries(RenderB115 PRIVATE B115Img DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderPignose PRODUCT_NAME "RenderPignose")
    target_sources(RenderPignose PRIVATE tests/render_pignose.cpp Source/pignose/PignoseProcessor.cpp Source/pignose/PignoseEditor.cpp Source/pignose/PignoseFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderPignose PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderPignose PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="P1GNO1SE")
    target_link_libraries(RenderPignose PRIVATE PignoseImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderRockAce PRODUCT_NAME "RenderRockAce")
    target_sources(RenderRockAce PRIVATE tests/render_rockace.cpp Source/rockace/RockAceProcessor.cpp Source/rockace/RockAceEditor.cpp Source/rockace/RockAceFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderRockAce PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderRockAce PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="R0CK 4CE")
    target_link_libraries(RenderRockAce PRIVATE RockAceImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderMasters PRODUCT_NAME "RenderMasters")
    target_sources(RenderMasters PRIVATE tests/render_masters.cpp Source/masters/MastersProcessor.cpp Source/masters/MastersEditor.cpp Source/ui/Common.cpp)
    target_compile_options(RenderMasters PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderMasters PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="M4ST3RS")
    target_link_libraries(RenderMasters PRIVATE DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderG257 PRODUCT_NAME "RenderG257")
    target_sources(RenderG257 PRIVATE tests/render_g257.cpp Source/g257/G257Processor.cpp Source/g257/G257Editor.cpp Source/g257/G257Face.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderG257 PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderG257 PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="G2S7")
    target_link_libraries(RenderG257 PRIVATE G257Data DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderMahaffay PRODUCT_NAME "RenderMahaffay")
    target_sources(RenderMahaffay PRIVATE tests/render_mahaffay.cpp Source/mahaffay/MahaffayProcessor.cpp Source/mahaffay/MahaffayEditor.cpp Source/mahaffay/MahaffayFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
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
    target_sources(RenderSuite PRIVATE tests/render_suite.cpp ${GUITAR_SOURCES})
    target_compile_options(RenderSuite PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderSuite PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="ZURR4 GU1T4R")
    target_link_libraries(RenderSuite PRIVATE ${GUITAR_IMAGES} DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderBassSuite PRODUCT_NAME "RenderBassSuite")
    target_sources(RenderBassSuite PRIVATE tests/render_suite.cpp ${BASS_SOURCES})
    target_compile_options(RenderBassSuite PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderBassSuite PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="ZURR4 B4SS")
    target_link_libraries(RenderBassSuite PRIVATE ${BASS_IMAGES} DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    foreach(p PedalBoard Gold51)
    juce_add_console_app(Render${p} PRODUCT_NAME "Render${p}")
        target_sources(Render${p} PRIVATE tests/render_pedals.cpp Source/pedals/${p}.cpp ${PEDAL_SOURCES})
        target_compile_options(Render${p} PRIVATE -fno-math-errno -ffp-contract=fast)
        target_compile_definitions(Render${p} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="${p}")
        target_link_libraries(Render${p} PRIVATE PedalImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
            PUBLIC juce::juce_recommended_config_flags)
    endforeach()
    juce_add_console_app(RenderAcidBox PRODUCT_NAME "RenderAcidBox")
    target_sources(RenderAcidBox PRIVATE tests/render_acidbox.cpp ${ACID_SOURCES})
    target_compile_options(RenderAcidBox PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderAcidBox PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="CH1CL3")
    target_link_libraries(RenderAcidBox PRIVATE SynthFxImg AcidImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderSix PRODUCT_NAME "RenderSix")
    target_sources(RenderSix PRIVATE tests/render_six.cpp ${SIX_SOURCES})
    target_compile_options(RenderSix PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderSix PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="2SIX")
    target_link_libraries(RenderSix PRIVATE SynthFxImg SixImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderTwoVco PRODUCT_NAME "RenderTwoVco")
    target_sources(RenderTwoVco PRIVATE tests/render_twovco.cpp ${TWOVCO_SOURCES})
    target_compile_options(RenderTwoVco PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderTwoVco PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="2VC0")
    target_link_libraries(RenderTwoVco PRIVATE SynthFxImg TwoVcoImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderNatilla PRODUCT_NAME "RenderNatilla")
    target_sources(RenderNatilla PRIVATE tests/render_natilla.cpp ${NATILLA_SOURCES})
    target_compile_options(RenderNatilla PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderNatilla PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="CU4SIT0N3")
    target_link_libraries(RenderNatilla PRIVATE SynthFxImg NatillaImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderClassic PRODUCT_NAME "RenderClassic")
    target_sources(RenderClassic PRIVATE tests/render_classic.cpp ${CLASSIC_SOURCES})
    target_compile_options(RenderClassic PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderClassic PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="CL4SSICB04RD")
    target_link_libraries(RenderClassic PRIVATE SynthFxImg ClassicImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(RenderDrumBox PRODUCT_NAME "RenderDrumBox")
    target_sources(RenderDrumBox PRIVATE tests/render_drumbox.cpp ${DRUM_SOURCES})
    target_compile_options(RenderDrumBox PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderDrumBox PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="TR31NT4")
    target_link_libraries(RenderDrumBox PRIVATE SynthFxImg DrumImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    foreach(s "Six|SIX|SixImg" "AcidBox|ACID|AcidImg" "TwoVco|TWOVCO|TwoVcoImg" "DrumBox|DRUM|DrumImg" "Natilla|NATILLA|NatillaImg" "ClassicBoard|CLASSIC|ClassicImg")      # what each synth costs
        string(REPLACE "|" ";" s "${s}")
        list(GET s 0 name)
        list(GET s 1 sources)
        list(GET s 2 images)
        juce_add_console_app(Bench${name} PRODUCT_NAME "Bench${name}")
        target_sources(Bench${name} PRIVATE tests/bench_synth.cpp ${${sources}_SOURCES})
        target_compile_options(Bench${name} PRIVATE -fno-math-errno -ffp-contract=fast)
        target_compile_definitions(Bench${name} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="${name}")
        target_link_libraries(Bench${name} PRIVATE SynthFxImg ${images} DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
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
    target_sources(RenderAmper PRIVATE tests/render_amper.cpp Source/amper/AmperProcessor.cpp Source/amper/AmperEditor.cpp Source/amper/AmperFace.cpp Source/ui/Common.cpp Source/ui/AdvancedPanel.cpp)
    target_compile_options(RenderAmper PRIVATE -fno-math-errno -ffp-contract=fast)
    target_compile_definitions(RenderAmper PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="4MPER")
    target_link_libraries(RenderAmper PRIVATE AmperImg DecadeOctData juce::juce_audio_utils juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
endif()

# ---------------------------------------------------------------- checks (tests/host): off unless asked for, the installers do not need them
option(ZURRA_CHECKS "Build PluginCheck and register the plugins with ctest" OFF)
if(ZURRA_CHECKS)
    enable_testing()
    add_subdirectory(tests/host)
endif()
