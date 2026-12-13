# Host-less test harness: plug-in processor + importers + preset sweep + CPU bench + editor screenshots.
# cmake -S EEzySynth/tests -B build-tests -DJUCE_PATH=/path/to/JUCE && cmake --build build-tests && ./build-tests/SynthTest
cmake_minimum_required(VERSION 3.22)
project(EEzySynthTest VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(JUCE_PATH "" CACHE PATH "JUCE checkout")
add_subdirectory(${JUCE_PATH} juce EXCLUDE_FROM_ALL)
juce_add_console_app(SynthTest PRODUCT_NAME "SynthTest")
target_sources(SynthTest PRIVATE SynthTest.cpp)
target_include_directories(SynthTest PRIVATE ../Source ../../Shared)
target_compile_definitions(SynthTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_STANDALONE_APPLICATION=1
    JucePlugin_Name="EEzy Synth" JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(SynthTest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
