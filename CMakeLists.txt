cmake_minimum_required(VERSION 3.22)
project(Plasmoid VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(Plasmoid
  PRODUCT_NAME "Plasmoid" COMPANY_NAME "PlasmoidAudio"
  PLUGIN_MANUFACTURER_CODE Plsm PLUGIN_CODE Plmd
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE FORMATS VST3 Standalone)
target_sources(Plasmoid PRIVATE Source/Plugin.cpp)
target_compile_definitions(Plasmoid PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Plasmoid PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
