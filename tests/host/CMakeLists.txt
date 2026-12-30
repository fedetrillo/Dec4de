# ZURRA_CHECKS=ON: builds PluginCheck and gives ctest one test per plugin
# PluginCheck opens the plugins like a DAW does and checks them from outside (see PluginCheck.cpp).
#   cmake -B build -DZURRA_CHECKS=ON && cmake --build build && ctest --test-dir build
juce_add_console_app(PluginCheck PRODUCT_NAME "PluginCheck")
target_sources(PluginCheck PRIVATE PluginCheck.cpp)
target_compile_definitions(PluginCheck PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(PluginCheck PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)

# M4ST3RS is set aside: it does not have to pass
foreach(plugin DecadeOct Century Bass400 Denoise City Honey Tube2 Sans Ps41 B115 Pignose RockAce G257 Mahaffay Thunder Suprem Sportsman Amper
               GuitarSuite BassSuite PedalBoard Gold51 EchoMini EchoSuite VintageRoom ReverbSuite AcidBox Six TwoVco DrumBox Natilla ClassicBoard)
    if(TARGET ${plugin}_VST3)
        get_target_property(bundle ${plugin}_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
        add_test(NAME ${plugin} COMMAND PluginCheck "${bundle}" check)
        set_tests_properties(${plugin} PROPERTIES TIMEOUT 1500)
    endif()
endforeach()
