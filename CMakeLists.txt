cmake_minimum_required(VERSION 3.22)

project(thisismadeOrangeVCA1 VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# CLAP: JUCE baut das Format nicht selbst, deshalb die clap-juce-extensions (MIT)
FetchContent_Declare(clap-juce-extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG 1a1f724153f7fe9960804b045d8d708f3eb29ac3)
FetchContent_MakeAvailable(clap-juce-extensions)

juce_add_plugin(thisismadeOrangeVCA1
    PRODUCT_NAME "thisismade Orange VCA-1"
    COMPANY_NAME "thisismade"
    BUNDLE_ID "io.github.thisismade.orangevca1"
    PLUGIN_MANUFACTURER_CODE Thsm
    PLUGIN_CODE Ovc1
    FORMATS VST3
    VST3_CATEGORIES Fx Dynamics
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(thisismadeOrangeVCA1 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(thisismadeOrangeVCA1 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(thisismadeOrangeVCA1
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

clap_juce_extensions_plugin(TARGET thisismadeOrangeVCA1
    CLAP_ID "io.github.thisismade.orangevca1"
    CLAP_FEATURES audio-effect compressor limiter stereo mono
    CLAP_MANUAL_URL "https://github.com/zc7ryr6ms4-eng/thisismade-Orange-VCA-1"
    CLAP_SUPPORT_URL "https://github.com/zc7ryr6ms4-eng/thisismade-Orange-VCA-1")

# Signaltests (ohne Host):
#   cmake -B build -DOVCA_BUILD_TESTS=ON && cmake --build build --target ovca_tests ovca_dsp_tests
option(OVCA_BUILD_TESTS "Signaltests bauen" OFF)
if(OVCA_BUILD_TESTS)
    # Regelkern allein, ohne JUCE
    add_executable(ovca_dsp_tests tests/DspTests.cpp)

    # Ganzes Plugin ohne Host
    juce_add_console_app(ovca_tests PRODUCT_NAME "ovca_tests")
    target_sources(ovca_tests PRIVATE
        tests/Tests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_compile_definitions(ovca_tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(ovca_tests
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags)
endif()
