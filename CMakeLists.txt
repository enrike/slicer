cmake_minimum_required(VERSION 3.22)

# Windows: static C++ runtime, so the plugin and the app load without the Visual C++ Redistributable
# (with the default /MD a DAW silently skips the VST3 on a PC that lacks it). Must come before project().
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(Slicer VERSION 0.3.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

# ---------------------------------------------------------------------------
# JUCE: use a local checkout with -DJUCE_DIR=/path/to/JUCE, otherwise download.
# ---------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        9.0.6
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Formats: Standalone + VST3 everywhere, AU on macOS, LV2 on Linux.
# ---------------------------------------------------------------------------
set(SLICER_FORMATS Standalone VST3)
if(APPLE)
    list(APPEND SLICER_FORMATS AU)
elseif(UNIX)
    list(APPEND SLICER_FORMATS LV2)
endif()

option(SLICER_COPY_AFTER_BUILD "Install plugins into the user plugin folders after building" OFF)

juce_add_plugin(Slicer
    PRODUCT_NAME                 "Slicer"
    COMPANY_NAME                 "ixi audio"
    COMPANY_WEBSITE              "https://www.ixi-audio.net"
    BUNDLE_ID                    "net.ixi-audio.slicer"
    PLUGIN_MANUFACTURER_CODE     Ixia
    PLUGIN_CODE                  Slcr
    FORMATS                      ${SLICER_FORMATS}
    IS_SYNTH                     TRUE
    NEEDS_MIDI_INPUT             TRUE
    NEEDS_MIDI_OUTPUT            FALSE
    IS_MIDI_EFFECT               FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS  TRUE
    VST3_CATEGORIES              Instrument Sampler
    AU_MAIN_TYPE                 kAudioUnitType_MusicDevice
    LV2URI                       "https://www.ixi-audio.net/plugins/slicer"
    COPY_PLUGIN_AFTER_BUILD      ${SLICER_COPY_AFTER_BUILD})

juce_generate_juce_header(Slicer)

target_sources(Slicer PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/FieldComponent.cpp
    Source/Widgets.cpp
    Source/InspectorPanel.cpp
    Source/HelpOverlay.cpp
    Source/StandaloneApp.cpp
    Source/SampleRecorder.cpp)

juce_add_binary_data(SlicerAssets SOURCES Resources/ixi_logo.png)

target_compile_definitions(Slicer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

# JACK on Linux (ixi-juce-guide §4): JUCE loads libjack at run time, no new dependency.
if(UNIX AND NOT APPLE)
    target_compile_definitions(Slicer PUBLIC JUCE_JACK=1)
endif()

target_link_libraries(Slicer
    PRIVATE
        SlicerAssets
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(Slicer PRIVATE /utf-8)
endif()

# ---------------------------------------------------------------------------
# Optional headless test: renders audio offline, checks sessions/state and
# writes a screenshot of the editor.  cmake -DSLICER_BUILD_TESTS=ON
# ---------------------------------------------------------------------------
option(SLICER_BUILD_TESTS "Build the offline render test" OFF)
if(SLICER_BUILD_TESTS)
    # Re-uses the plugin's compiled JUCE modules and settings (shared code library).
    add_executable(SlicerTest Tests/OfflineRenderTest.cpp)
    target_include_directories(SlicerTest PRIVATE Source $<TARGET_PROPERTY:Slicer,INCLUDE_DIRECTORIES>)
    target_compile_definitions(SlicerTest PRIVATE $<TARGET_PROPERTY:Slicer,COMPILE_DEFINITIONS>)
    target_link_libraries(SlicerTest PRIVATE Slicer juce::juce_recommended_config_flags)

    # Host test: loads the built LV2 / VST3 binaries like a DAW (its own JUCE copy, with hosting).
    juce_add_console_app(SlicerHostTest PRODUCT_NAME "SlicerHostTest")
    juce_generate_juce_header(SlicerHostTest)
    target_sources(SlicerHostTest PRIVATE Tests/HostTest.cpp)
    target_compile_definitions(SlicerHostTest PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_LV2=1
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(SlicerHostTest PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_recommended_config_flags)
    if(TARGET Slicer_LV2)
        add_dependencies(SlicerHostTest Slicer_LV2)
    endif()
    add_dependencies(SlicerHostTest Slicer_VST3)
endif()
