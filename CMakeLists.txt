cmake_minimum_required(VERSION 3.22)
if(POLICY CMP0091)
  cmake_policy(SET CMP0091 NEW)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(WIN32)
  add_compile_definitions(_WIN32_WINNT=0x0601 WINVER=0x0601 NTDDI_VERSION=0x06010000)
endif()
project(GodParticle VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
include(FetchContent)
# JUCE 7.0.12 pinned: JUCE 8 dropped Windows 7/8 support.
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 7.0.12)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(GodParticle
  COMPANY_NAME "Hazel Bandz" PRODUCT_NAME "GOD PARTICLE"
  PLUGIN_MANUFACTURER_CODE HzBd PLUGIN_CODE GdPt
  FORMATS VST3 Standalone IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Instrument)
juce_generate_juce_header(GodParticle)
juce_add_binary_data(GodParticleData SOURCES Source/artwork.jpg Source/soundDesign.jpg Source/oneShot.jpg)
target_sources(GodParticle PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_link_libraries(GodParticle PRIVATE GodParticleData)
target_compile_definitions(GodParticle PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
if(WIN32)
  target_compile_definitions(GodParticle PRIVATE _WIN32_WINNT=0x0601 WINVER=0x0601 NTDDI_VERSION=0x06010000)
endif()
target_link_libraries(GodParticle PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
