cmake_minimum_required(VERSION 3.22)

# macOS: universal binary (Apple Silicon + Intel). Must be set before project().
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(Saturn16 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SATURN16_BUILD_PLUGIN "Build the JUCE plugin" ON)
option(SATURN16_BUILD_TESTS  "Build the engine render test (no JUCE needed)" ON)
option(SATURN16_CLAP         "Also build a CLAP plugin via clap-juce-extensions" OFF)

# --- Voice engine: plain C++, shared with the hardware firmware later ----------
add_library(saturn_engine STATIC
    Source/engine/Synth.cpp)
target_include_directories(saturn_engine PUBLIC Source)
set_target_properties(saturn_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC)
    target_compile_options(saturn_engine PRIVATE -Wall -Wextra -Wshadow -Wfloat-equal)
endif()

if(SATURN16_BUILD_TESTS)
    add_executable(render_test tests/render_test.cpp)
    target_link_libraries(render_test PRIVATE saturn_engine)
    add_executable(protocol_test tests/protocol_test.cpp)
    target_link_libraries(protocol_test PRIVATE saturn_engine)
    add_executable(saturn_render tools/voicing/saturn_render.cpp)
    target_link_libraries(saturn_render PRIVATE saturn_engine)
    # Hardware firmware (master + 8 voice cards) running together in a simulation
    add_executable(firmware_test firmware/sim/firmware_test.cpp
        firmware/core/MasterController.cpp firmware/core/PatchStore.cpp
        firmware/core/VoiceCard.cpp firmware/core/Autotune.cpp)
    target_link_libraries(firmware_test PRIVATE saturn_engine)
endif()

if(NOT SATURN16_BUILD_PLUGIN)
    return()
endif()

# --- JUCE ----------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Saturn16
    COMPANY_NAME            "Peter Greis"
    BUNDLE_ID               "com.petergreis.saturn16"
    PLUGIN_MANUFACTURER_CODE Pgrs
    PLUGIN_CODE             Sa16
    PRODUCT_NAME            "Saturn 16"
    ICON_BIG                "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    IS_SYNTH                TRUE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    FORMATS                 VST3 AU Standalone)

target_sources(Saturn16 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/MidiLearn.cpp
    Source/ui/RackPanel.cpp
    Source/ui/PatchBrowser.cpp)

target_compile_definitions(Saturn16 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Saturn16
    PRIVATE
        saturn_engine
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Developer tool: renders the editor to a PNG without a DAW (used to check the panel layout).
option(SATURN16_SNAPSHOT "Build the ui_snapshot tool" OFF)
if(SATURN16_SNAPSHOT)
    juce_add_console_app(ui_snapshot PRODUCT_NAME "ui_snapshot")
    target_sources(ui_snapshot PRIVATE
        tests/ui_snapshot.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PresetManager.cpp
        Source/MidiLearn.cpp
        Source/ui/RackPanel.cpp
    Source/ui/PatchBrowser.cpp)
    target_compile_definitions(ui_snapshot PRIVATE
        JucePlugin_Name="Saturn 16" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ui_snapshot PRIVATE saturn_engine juce::juce_audio_utils
        juce::juce_recommended_config_flags)

    juce_add_console_app(plugin_smoke PRODUCT_NAME "plugin_smoke")
    target_sources(plugin_smoke PRIVATE
        tests/plugin_smoke.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PresetManager.cpp
        Source/MidiLearn.cpp
        Source/ui/RackPanel.cpp
    Source/ui/PatchBrowser.cpp)
    target_compile_definitions(plugin_smoke PRIVATE
        JucePlugin_Name="Saturn 16" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        SATURN16_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
    target_link_libraries(plugin_smoke PRIVATE saturn_engine juce::juce_audio_utils
        juce::juce_recommended_config_flags)
endif()

if(SATURN16_CLAP)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG        0.26.0
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(clap-juce-extensions)
    clap_juce_extensions_plugin(TARGET Saturn16
        CLAP_ID "com.petergreis.saturn16"
        CLAP_FEATURES instrument synthesizer stereo)
endif()
