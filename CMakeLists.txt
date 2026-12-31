cmake_minimum_required(VERSION 3.22)
# Must come BEFORE project(), or CMake ignores them: universal (Apple Silicon + Intel), macOS 11+
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(TRANSFUSION VERSION 0.9.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Transfusion
    COMPANY_NAME "Castle Danger"
    PRODUCT_NAME "Transfusion"
    BUNDLE_ID com.castledanger.transfusion
    PLUGIN_MANUFACTURER_CODE Cdgr
    PLUGIN_CODE Tfs1
    FORMATS VST3 AU
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ
    AU_MAIN_TYPE kAudioUnitType_Effect)

# lettering and the twelve guitars over the crest (guitar12.jpg is the crest alone), built into the plugin
file(GLOB TF_ASSETS CONFIGURE_DEPENDS Assets/*.ttf Assets/*.jpg)
juce_add_binary_data(TransfusionAssets SOURCES ${TF_ASSETS})
set_target_properties(TransfusionAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(Transfusion PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(Transfusion PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Transfusion
    PRIVATE TransfusionAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Sound engine checks (no JUCE); run in CI on every push
add_executable(transfusion_engine_test test/engine_test.cpp)

# Plugin and window checks (Linux + Xvfb; not built in CI)
juce_add_console_app(TransfusionWindowTest PRODUCT_NAME "TransfusionWindowTest")
set_target_properties(TransfusionWindowTest PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(TransfusionWindowTest PRIVATE test/window_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(TransfusionWindowTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 "JucePlugin_VersionString=\"${PROJECT_VERSION}\"" JucePlugin_Name="Transfusion")
target_link_libraries(TransfusionWindowTest PRIVATE TransfusionAssets juce::juce_audio_utils juce::juce_dsp ${CMAKE_DL_LIBS} PUBLIC juce::juce_recommended_config_flags)
