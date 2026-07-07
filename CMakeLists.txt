cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")

if ((APPLE OR CMAKE_HOST_APPLE) AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS universal architectures" FORCE)
endif()

project(O2FX VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(O2FX_FETCH_JUCE "Fetch JUCE automatically when it is not installed" ON)
set(O2FX_JUCE_TAG "master" CACHE STRING "JUCE git tag or branch to fetch when JUCE is not installed")

find_package(JUCE CONFIG QUIET)

if (NOT JUCE_FOUND)
    if (NOT O2FX_FETCH_JUCE)
        message(FATAL_ERROR "JUCE was not found. Install JUCE or configure with -DO2FX_FETCH_JUCE=ON.")
    endif()

    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG ${O2FX_JUCE_TAG}
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

set(O2FX_PLUGIN_FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND O2FX_PLUGIN_FORMATS AU)
endif()

juce_add_plugin(O2FX
    COMPANY_NAME "O2 Audio"
    BUNDLE_ID "com.o2audio.o2fx"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Otwo
    PLUGIN_CODE O2Fx
    FORMATS ${O2FX_PLUGIN_FORMATS}
    PRODUCT_NAME "O2 FX"
)

juce_generate_juce_header(O2FX)

target_sources(O2FX PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DSP/FxEngine.cpp
    Source/DSP/Modulation.cpp
    Source/Standalone/StandaloneTransport.cpp
    Source/UI/O2LookAndFeel.cpp
    Source/UI/PluginPanels.cpp
)

target_include_directories(O2FX PRIVATE
    Source
)

target_compile_definitions(O2FX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(O2FX PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
