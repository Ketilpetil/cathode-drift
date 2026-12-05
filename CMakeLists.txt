cmake_minimum_required(VERSION 3.22)

project(CathodeDrift VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- JUCE 8 via FetchContent -------------------------------------------------
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# --- Plugin ------------------------------------------------------------------
juce_add_plugin(CathodeDrift
    COMPANY_NAME            "CathodeDriftAudio"
    COMPANY_WEBSITE         "https://example.invalid/cathodedrift"
    COMPANY_EMAIL           "dev@example.invalid"
    PLUGIN_MANUFACTURER_CODE Cdft
    PLUGIN_CODE             Cdft
    FORMATS                 VST3 AU Standalone
    PRODUCT_NAME            "Cathode Drift"
    PLUGIN_DESCRIPTION      "Hybrid tube preamp / waveshaper with drift, multiband saturation and auto makeup gain"
    LV2URI                  ""  # LV2 krever ekstra avhengigheter; ikke i bruk
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_CATEGORIES         Fx
    AU_MAIN_TYPE            kAudioUnitType_Effect
    AU_SANDBOX_SAFE         TRUE
)

target_sources(CathodeDrift PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/dsp/TriodeStage.cpp
    Source/dsp/WaveshaperStage.cpp
    Source/dsp/MultibandStage.cpp
    Source/dsp/ToneStage.cpp
    Source/dsp/CompStage.cpp
)

target_include_directories(CathodeDrift PRIVATE Source)

target_compile_definitions(CathodeDrift PUBLIC
    _USE_MATH_DEFINES   # MSVC: definerer M_PI (mangler ellers på Windows)
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    # Ingen VST2-versjon er utgitt, så VST2/VST3 parameter-ID-mismatch er irrelevant
    JUCE_IGNORE_VST3_MISMATCHED_PARAMETER_ID_WARNING=1
)

target_link_libraries(CathodeDrift PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_core
    juce::juce_audio_processors
    juce::juce_graphics
    juce::juce_gui_basics
    PUBLIC
    juce::juce_recommended_warning_flags
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
)

# Akseptansekriterium 6: kompilering uten advarsler med juce_recommended_warning_flags
# (allerede linket ovenfor). Ekstra strict-flagg på egen kode unngås her fordi
# JUCE-headerne selv ikke er rene under f.eks. -Wold-style-cast/-Wconversion.

# --- Verifikasjonsharness (M3) ----------------------------------------------
option(CATHODE_BUILD_TESTS "Bygg verifikasjonsharness (cathode_verify)" ON)
if (CATHODE_BUILD_TESTS)
    add_executable(cathode_verify tests/verify_main.cpp)
    target_include_directories(cathode_verify PRIVATE Source)
    target_link_libraries(cathode_verify PRIVATE
        CathodeDrift
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_basics
        juce::juce_gui_extra
    )
    target_compile_definitions(cathode_verify PRIVATE
        _USE_MATH_DEFINES
        JUCE_STANDALONE_APPLICATION=1
        JUCE_USE_CURL=0
        JUCE_WEB_BROWSER=0
    )
    if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        # testkoden trenger ikke være like strict som plugin-koden
        target_compile_options(cathode_verify PRIVATE
            -Wno-sign-conversion -Wno-conversion -Wno-float-equal -Wno-deprecated-declarations)
    endif()
endif()
