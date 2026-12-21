cmake_minimum_required(VERSION 3.22)

# Universal macOS binaries (must be set before project()).
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")
# Static MSVC runtime: no VC++ redistributable needed on Windows.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(EEzyLogDrum VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Optional: path to a local JUCE checkout; otherwise fetched from GitHub.
set(JUCE_PATH "" CACHE PATH "Local JUCE checkout (optional)")
# Optional: VST2 SDK (not distributed by Steinberg any more; you must already hold it).
set(VST2_SDK_PATH "" CACHE PATH "Folder containing pluginterfaces/vst2.x (optional)")

if(JUCE_PATH)
    add_subdirectory(${JUCE_PATH} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3)
if(APPLE)
    list(APPEND FORMATS AU)
endif()
if(VST2_SDK_PATH)
    if(NOT EXISTS "${VST2_SDK_PATH}/pluginterfaces/vst2.x/aeffect.h")
        message(FATAL_ERROR "VST2_SDK_PATH does not contain pluginterfaces/vst2.x/aeffect.h")
    endif()
    juce_set_vst2_sdk_path(${VST2_SDK_PATH})
    list(APPEND FORMATS VST)
endif()

juce_add_plugin(EEzyLogDrum
    PRODUCT_NAME "EEzy Log Drum"
    COMPANY_NAME "EEzy Plugins"
    BUNDLE_ID com.eezyplugins.eezylogdrum
    PLUGIN_MANUFACTURER_CODE EEzy
    PLUGIN_CODE Ezld
    FORMATS ${FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    VST2_CATEGORY kPlugCategSynth
    HARDENED_RUNTIME_ENABLED TRUE)

target_sources(EEzyLogDrum PRIVATE
    Source/Plugin.cpp)
target_include_directories(EEzyLogDrum PRIVATE ${CMAKE_SOURCE_DIR}/../Shared)

target_compile_definitions(EEzyLogDrum PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(EEzyLogDrum
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# `cmake --build build --config Release --target install_plugins`
if(APPLE)
    add_custom_target(install_plugins
        COMMAND bash "${CMAKE_SOURCE_DIR}/scripts/install_mac.sh" "${CMAKE_BINARY_DIR}" "$<CONFIG>"
        DEPENDS EEzyLogDrum_All VERBATIM)
elseif(WIN32)
    add_custom_target(install_plugins
        COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_SOURCE_DIR}/scripts/install_windows.ps1" -BuildDir "${CMAKE_BINARY_DIR}" -Config "$<CONFIG>"
        DEPENDS EEzyLogDrum_All VERBATIM)
endif()
