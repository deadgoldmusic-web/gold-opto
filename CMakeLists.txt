cmake_minimum_required(VERSION 3.22)

# ---- Cross-platform defaults (set before project()) --------------------------
# macOS: one universal binary (Apple Silicon + Intel) that runs on 10.13 High
# Sierra through current macOS (14.x Sonoma, 15.x, 26.x ...).
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures" FORCE)
endif()
# Windows: static C++ runtime, so customers never need a VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(GoldOpto VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(GOLDOPTO_BUILD_TESTS "Build the JUCE-free DSP test" ON)

# ---- JUCE 8 via FetchContent -------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.12
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

# ---- Plugin ------------------------------------------------------------------
set(GOLDOPTO_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND GOLDOPTO_FORMATS AU)
endif()

juce_add_plugin(GoldOpto
    PRODUCT_NAME               "Gold Opto"
    COMPANY_NAME               "Dead Gold Plugins"        # vendor name DAWs group plugins by
    COMPANY_COPYRIGHT          "Dead Gold Plugins"
    BUNDLE_ID                  com.deadgoldplugins.goldopto
    PLUGIN_MANUFACTURER_CODE   Dgld
    PLUGIN_CODE                GOpt
    FORMATS                    ${GOLDOPTO_FORMATS}
    IS_SYNTH                   FALSE
    NEEDS_MIDI_INPUT           FALSE
    NEEDS_MIDI_OUTPUT          FALSE
    IS_MIDI_EFFECT             FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES            Fx Dynamics
    AU_MAIN_TYPE               kAudioUnitType_Effect
    HARDENED_RUNTIME_ENABLED   TRUE
    COPY_PLUGIN_AFTER_BUILD    FALSE)

target_sources(GoldOpto PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/TopUnit.cpp)

target_include_directories(GoldOpto PRIVATE Source)

target_compile_definitions(GoldOpto PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(GoldOpto
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- DSP test (plain C++, no JUCE) -------------------------------------------
if(GOLDOPTO_BUILD_TESTS)
    enable_testing()
    add_executable(GoldOptoDSPTest tests/test_dsp.cpp)
    target_include_directories(GoldOptoDSPTest PRIVATE Source)
    add_test(NAME GoldOptoDSPTest COMMAND GoldOptoDSPTest)
endif()

# ---- Dev-only GUI snapshot tool (off by default) ------------------------------
option(GOLDOPTO_BUILD_SNAPSHOT "Build the GUI snapshot dev tool" OFF)
if(GOLDOPTO_BUILD_SNAPSHOT)
    add_executable(GoldOptoSnapshot tools/snapshot.cpp)
    # reuse the plugin's compiled shared code, with the same JUCE include paths and defines
    target_include_directories(GoldOptoSnapshot PRIVATE Source $<TARGET_PROPERTY:GoldOpto,INCLUDE_DIRECTORIES>)
    target_compile_definitions(GoldOptoSnapshot PRIVATE $<TARGET_PROPERTY:GoldOpto,COMPILE_DEFINITIONS>)
    target_link_libraries(GoldOptoSnapshot PRIVATE GoldOpto)
endif()
