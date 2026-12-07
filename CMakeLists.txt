cmake_minimum_required(VERSION 3.22)
project(VozTrap VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()

# JUCE: usa la carpeta local ./JUCE si existe; si no, la descarga de GitHub.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(VOZTRAP_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

juce_add_plugin(VozTrap
    COMPANY_NAME "VozTrap Audio"
    PRODUCT_NAME "VozTrap"
    PLUGIN_MANUFACTURER_CODE Vztr
    PLUGIN_CODE Vtrp
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(VozTrap PRIVATE ${VOZTRAP_SOURCES})

target_compile_definitions(VozTrap PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_compile_options(VozTrap PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

target_link_libraries(VozTrap
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------------------------
#  Pruebas (opcionales)
# ---------------------------------------------------------------------------------------------
option(VOZTRAP_BUILD_TESTS "Compilar las pruebas" ON)
if(VOZTRAP_BUILD_TESTS)
    # Prueba del DSP puro (sin JUCE)
    add_executable(dsp_test Test/dsp_test.cpp)
    target_compile_options(dsp_test PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

    # Prueba del procesador completo: todos los presets, NaN, estabilidad, mono/estereo
    juce_add_console_app(VozTrapTest PRODUCT_NAME "VozTrapTest")
    target_sources(VozTrapTest PRIVATE Test/ProcessorTest.cpp ${VOZTRAP_SOURCES})
    target_compile_definitions(VozTrapTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(VozTrapTest PRIVATE
        juce::juce_audio_utils juce::juce_audio_processors
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
