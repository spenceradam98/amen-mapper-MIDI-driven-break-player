cmake_minimum_required(VERSION 3.22)

# macOS 11 (Big Sur) on Intel is the minimum; build universal (x86_64 + arm64).
# No -march flags anywhere: the engine is scalar C++ and runs on any x86-64 (no AVX2 needed).
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "macOS architectures")
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # static CRT: no VC++ redist needed
endif()
project(AmenMapper VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Core engine (no JUCE dependency, unit-testable) ----
add_library(amenmapper_engine STATIC
    Source/engine/Mapper.cpp
    Source/engine/Player.cpp
    Source/engine/Presets.cpp)
target_include_directories(amenmapper_engine PUBLIC Source/engine)
set_target_properties(amenmapper_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

option(AMENMAPPER_BUILD_TESTS "Build engine tests" ON)
if(AMENMAPPER_BUILD_TESTS)
    add_executable(amenmapper_tests tests/EngineTests.cpp)
    target_link_libraries(amenmapper_tests PRIVATE amenmapper_engine)
    enable_testing()
    add_test(NAME engine COMMAND amenmapper_tests)
endif()

option(AMENMAPPER_BUILD_PLUGIN "Build the JUCE plugins" ON)
if(NOT AMENMAPPER_BUILD_PLUGIN)
    return()
endif()

# ---- JUCE ----
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(AMENMAPPER_PLUGIN_SOURCES
    Source/plugin/PluginProcessor.cpp
    Source/plugin/PluginEditor.cpp
    Source/plugin/Themes.cpp)

function(amenmapper_setup target)
    target_sources(${target} PRIVATE ${AMENMAPPER_PLUGIN_SOURCES})
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(${target}
        PRIVATE
            amenmapper_engine
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

set(AMENMAPPER_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND AMENMAPPER_FORMATS AU)
endif()

# Main build: VST3 has no real "MIDI effect" type, so it loads as an instrument that outputs MIDI
# (route its MIDI to the sampler's track). The audio output carries the optional preview kit.
juce_add_plugin(AmenMapper
    COMPANY_NAME "Amen Mapper Audio"
    PLUGIN_MANUFACTURER_CODE Amnm
    PLUGIN_CODE Amp1
    FORMATS ${AMENMAPPER_FORMATS}
    PRODUCT_NAME "Amen Mapper"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)
amenmapper_setup(AmenMapper)

# Logic Pro's MIDI FX slot needs a dedicated AU MIDI-processor ("aumi") build.
if(APPLE)
    juce_add_plugin(AmenMapperMidiFX
        COMPANY_NAME "Amen Mapper Audio"
        PLUGIN_MANUFACTURER_CODE Amnm
        PLUGIN_CODE Amp2
        FORMATS AU
        PRODUCT_NAME "Amen Mapper MIDI FX"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT TRUE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        AU_MAIN_TYPE kAudioUnitType_MIDIProcessor)
    amenmapper_setup(AmenMapperMidiFX)
endif()

# ---- UI snapshot + plugin smoke test (renders the editor to PNG for docs; not shipped) ----
option(AMENMAPPER_BUILD_SNAPSHOT "Build the UI snapshot / smoke-test tool" OFF)
if(AMENMAPPER_BUILD_SNAPSHOT)
    juce_add_console_app(AmenMapperSnapshot PRODUCT_NAME "AmenMapperSnapshot")
    target_sources(AmenMapperSnapshot PRIVATE tools/Snapshot.cpp ${AMENMAPPER_PLUGIN_SOURCES})
    target_compile_definitions(AmenMapperSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="Amen Mapper" JucePlugin_IsMidiEffect=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AmenMapperSnapshot PRIVATE amenmapper_engine juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
