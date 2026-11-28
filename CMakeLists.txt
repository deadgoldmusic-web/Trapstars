cmake_minimum_required(VERSION 3.22)

# Must be set BEFORE project(), otherwise CMake ignores them and builds for the
# runner's own macOS version / CPU only.
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary (Apple Silicon + Intel)")

project(TRAP_STARS VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ------------------------------------------------------------------------------
# JUCE: use -DJUCE_DIR=/path/to/JUCE, a ./JUCE checkout/submodule, or download it.
# ------------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ------------------------------------------------------------------------------
# Plugin formats. AAX needs the Avid AAX SDK: -DTRAPSTARS_AAX_SDK=/path/to/aax-sdk
# ------------------------------------------------------------------------------
set(TRAPSTARS_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND TRAPSTARS_FORMATS AU)
endif()
set(TRAPSTARS_AAX_SDK "" CACHE PATH "Path to the AAX SDK (enables the AAX target)")
if(TRAPSTARS_AAX_SDK AND EXISTS "${TRAPSTARS_AAX_SDK}")
    juce_set_aax_sdk_path("${TRAPSTARS_AAX_SDK}")
    list(APPEND TRAPSTARS_FORMATS AAX)
endif()

juce_add_plugin(TrapStars
    COMPANY_NAME                "TrapStars Audio"
    PLUGIN_MANUFACTURER_CODE    Tsau
    PLUGIN_CODE                 Tst1
    PRODUCT_NAME                "TRAP STARS"
    BUNDLE_ID                   com.trapstarsaudio.trapstars
    FORMATS                     ${TRAPSTARS_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Pitch Shift Reverb Distortion
    AU_MAIN_TYPE                kAudioUnitType_MusicEffect
    AAX_CATEGORY                AAX_ePlugInCategory_PitchShift)

juce_generate_juce_header(TrapStars)

# Factory presets are embedded so the plugin always ships with them.
file(GLOB TRAPSTARS_PRESET_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Presets/*.xml")
juce_add_binary_data(TrapStarsPresets
    HEADER_NAME TrapStarsPresets.h
    NAMESPACE   TrapStarsPresets
    SOURCES     ${TRAPSTARS_PRESET_FILES})

set(TRAPSTARS_CORE_SOURCES
    Source/Parameters.cpp
    Source/MacroEngine.cpp
    Source/ModeDefaults.cpp
    Source/PresetManager.cpp
    Source/DspChain.cpp)

target_sources(TrapStars PRIVATE
    ${TRAPSTARS_CORE_SOURCES}
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ui/TSLookAndFeel.cpp
    Source/ui/Widgets.cpp
    Source/ui/Pages.cpp
    Source/ui/PresetBrowser.cpp)

target_include_directories(TrapStars PRIVATE Source)

target_compile_definitions(TrapStars PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(TrapStars
    PRIVATE
        TrapStarsPresets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ------------------------------------------------------------------------------
# Offline test / tooling console app: DSP sanity checks, CPU benchmark,
# parameter table export. Build with -DTRAPSTARS_BUILD_TESTS=ON
# ------------------------------------------------------------------------------
option(TRAPSTARS_BUILD_TESTS "Build the TrapStarsTests console app" OFF)
if(TRAPSTARS_BUILD_TESTS)
    juce_add_console_app(TrapStarsTests PRODUCT_NAME "TrapStarsTests")
    target_sources(TrapStarsTests PRIVATE tools/TrapStarsTests.cpp ${TRAPSTARS_CORE_SOURCES}
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/ui/TSLookAndFeel.cpp
        Source/ui/Widgets.cpp Source/ui/Pages.cpp Source/ui/PresetBrowser.cpp)
    target_include_directories(TrapStarsTests PRIVATE Source)
    target_compile_definitions(TrapStarsTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 TRAPSTARS_HEADLESS=1)
    target_link_libraries(TrapStarsTests PRIVATE
        TrapStarsPresets juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
