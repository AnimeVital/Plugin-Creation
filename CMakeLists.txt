cmake_minimum_required(VERSION 3.22)

if(APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment version")
endif()

project(RarePluginSuite VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(RARE_SUITE_BUILD_TESTS "Build Catch2 unit tests for the Rare Suite" ON)
option(RARE_SUITE_COPY_PLUGIN_AFTER_BUILD "Copy plugins to system folders after build" OFF)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    clap_juce_extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG 1a1f724153f7fe9960804b045d8d708f3eb29ac3
    GIT_SUBMODULES_RECURSE TRUE
)

set(CLAP_JUCE_EXTENSIONS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(JUCE clap_juce_extensions)

if(RARE_SUITE_BUILD_TESTS)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.16.1
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(Catch2)
endif()

# Shared header-only DSP + UI library
add_library(rare_common INTERFACE)
target_include_directories(rare_common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/rare-common)

set(RARE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND RARE_FORMATS AU)
endif()

function(rare_add_plugin)
    cmake_parse_arguments(ARG "" "TARGET;PRODUCT_NAME;PLUGIN_CODE;BUNDLE_ID;AU_MAIN_TYPE;NEEDS_MIDI;DIR" "VST3_CATS;CLAP_FEATS" ${ARGN})

    juce_add_plugin(${ARG_TARGET}
        COMPANY_NAME "Rare Music"
        COMPANY_WEBSITE "https://raremusic.studio"
        COMPANY_EMAIL "dev@raremusic.studio"
        BUNDLE_ID "${ARG_BUNDLE_ID}"
        PLUGIN_MANUFACTURER_CODE Rrmc
        PLUGIN_CODE ${ARG_PLUGIN_CODE}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT ${ARG_NEEDS_MIDI}
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD ${RARE_SUITE_COPY_PLUGIN_AFTER_BUILD}
        PRODUCT_NAME "${ARG_PRODUCT_NAME}"
        FORMATS ${RARE_FORMATS}
        VST3_CATEGORIES ${ARG_VST3_CATS}
        AU_MAIN_TYPE ${ARG_AU_MAIN_TYPE}
    )

    clap_juce_extensions_plugin(
        TARGET ${ARG_TARGET}
        CLAP_ID "${ARG_BUNDLE_ID}"
        CLAP_FEATURES ${ARG_CLAP_FEATS}
    )

    target_sources(${ARG_TARGET}
        PRIVATE
            ${ARG_DIR}/src/PluginProcessor.h
            ${ARG_DIR}/src/PluginProcessor.cpp
    )

    target_include_directories(${ARG_TARGET} PUBLIC ${ARG_DIR}/src)

    target_compile_definitions(${ARG_TARGET}
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
    )

    target_link_libraries(${ARG_TARGET}
        PRIVATE
            rare_common
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
endfunction()

rare_add_plugin(TARGET RareVinyl  PRODUCT_NAME "Rare Vinyl"  PLUGIN_CODE Rvnl BUNDLE_ID "com.raremusic.rarevinyl"  AU_MAIN_TYPE kAudioUnitType_Effect      NEEDS_MIDI FALSE DIR rare-vinyl  VST3_CATS Fx Restoration CLAP_FEATS audio-effect filter stereo)
rare_add_plugin(TARGET RareTape   PRODUCT_NAME "Rare Tape"   PLUGIN_CODE Rtap BUNDLE_ID "com.raremusic.raretape"   AU_MAIN_TYPE kAudioUnitType_Effect      NEEDS_MIDI FALSE DIR rare-tape   VST3_CATS Fx Distortion  CLAP_FEATS audio-effect distortion stereo)
rare_add_plugin(TARGET RareCrunch PRODUCT_NAME "Rare Crunch" PLUGIN_CODE Rcrn BUNDLE_ID "com.raremusic.rarecrunch" AU_MAIN_TYPE kAudioUnitType_Effect      NEEDS_MIDI FALSE DIR rare-crunch VST3_CATS Fx Distortion  CLAP_FEATS audio-effect distortion stereo)
rare_add_plugin(TARGET RareStop   PRODUCT_NAME "Rare Stop"   PLUGIN_CODE Rstp BUNDLE_ID "com.raremusic.rarestop"   AU_MAIN_TYPE kAudioUnitType_MusicEffect NEEDS_MIDI TRUE  DIR rare-stop   VST3_CATS Fx PitchShift  CLAP_FEATS audio-effect glitch stereo)
rare_add_plugin(TARGET RareDuck   PRODUCT_NAME "Rare Duck"   PLUGIN_CODE Rdck BUNDLE_ID "com.raremusic.rareduck"   AU_MAIN_TYPE kAudioUnitType_Effect      NEEDS_MIDI FALSE DIR rare-duck   VST3_CATS Fx Dynamics    CLAP_FEATS audio-effect compressor stereo)
rare_add_plugin(TARGET RareDrive  PRODUCT_NAME "Rare Drive"  PLUGIN_CODE Rdrv BUNDLE_ID "com.raremusic.raredrive"  AU_MAIN_TYPE kAudioUnitType_Effect      NEEDS_MIDI FALSE DIR rare-drive  VST3_CATS Fx Dynamics    CLAP_FEATS audio-effect compressor stereo)
rare_add_plugin(TARGET RareEQ     PRODUCT_NAME "Rare EQ"     PLUGIN_CODE Reqq BUNDLE_ID "com.raremusic.rareeq"     AU_MAIN_TYPE kAudioUnitType_Effect      NEEDS_MIDI FALSE DIR rare-eq     VST3_CATS Fx EQ          CLAP_FEATS audio-effect equalizer stereo)
rare_add_plugin(TARGET RareWobble PRODUCT_NAME "Rare Wobble" PLUGIN_CODE Rwbl BUNDLE_ID "com.raremusic.rarewobble" AU_MAIN_TYPE kAudioUnitType_Effect      NEEDS_MIDI FALSE DIR rare-wobble VST3_CATS Fx Modulation  CLAP_FEATS audio-effect pitch-shifter stereo)

# Lightweight standalone Rare Updater utility (no background daemon)
juce_add_gui_app(RareUpdater
    COMPANY_NAME "Rare Music"
    PRODUCT_NAME "Rare Updater"
    BUNDLE_ID "com.raremusic.rareupdater"
    VERSION ${PROJECT_VERSION}
)
target_sources(RareUpdater PRIVATE rare-updater/src/Main.cpp)
target_compile_definitions(RareUpdater
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JucePlugin_VersionString="${PROJECT_VERSION}"
)
target_link_libraries(RareUpdater
    PRIVATE
        rare_common
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

if(RARE_SUITE_BUILD_TESTS)
    enable_testing()
    add_executable(RareSuiteTests tests/RareSuiteTests.cpp)
    target_link_libraries(RareSuiteTests
        PRIVATE
            rare_common
            Catch2::Catch2WithMain
    )
    include(CTest)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    include(Catch)
    catch_discover_tests(RareSuiteTests)
endif()
