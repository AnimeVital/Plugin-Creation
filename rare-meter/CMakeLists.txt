cmake_minimum_required(VERSION 3.22)

if(APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment version")
endif()

project(RareMeter VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(RARE_METER_BUILD_TESTS "Build Catch2 unit tests" ON)
option(RARE_METER_COPY_PLUGIN_AFTER_BUILD "Copy plugins to system folders after build" OFF)
option(RARE_METER_ENABLE_LTO "Enable Link-Time Optimization" OFF)

include(FetchContent)

# Pin JUCE 8 to a specific release tag (no vendoring)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW TRUE
)

# Pin clap-juce-extensions to a verified commit on main
FetchContent_Declare(
    clap_juce_extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG 1a1f724153f7fe9960804b045d8d708f3eb29ac3
    GIT_SUBMODULES_RECURSE TRUE
)

set(CLAP_JUCE_EXTENSIONS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(JUCE clap_juce_extensions)

if(RARE_METER_BUILD_TESTS)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.16.1
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(Catch2)
endif()

# Embedded binary resources (platforms.json and OFL fonts)
juce_add_binary_data(RareMeterAssets
    HEADER_NAME RareMeterAssets.h
    NAMESPACE RareMeterAssets
    SOURCES
        resources/platforms.json
        resources/fonts/ChakraPetch-Medium.ttf
        resources/fonts/ChakraPetch-Bold.ttf
        resources/fonts/IBMPlexMono-Medium.ttf
        resources/fonts/IBMPlexMono-Bold.ttf
        resources/fonts/Silkscreen-Regular.ttf
        resources/fonts/Silkscreen-Bold.ttf
        resources/fonts/PressStart2P-Regular.ttf
)
set_target_properties(RareMeterAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

# Determine plugin formats per OS
set(RARE_METER_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND RARE_METER_FORMATS AU)
endif()

juce_add_plugin(RareMeter
    COMPANY_NAME "Rare Music"
    COMPANY_WEBSITE "https://raremusic.studio"
    COMPANY_EMAIL "dev@raremusic.studio"
    BUNDLE_ID "com.raremusic.raremeter"
    PLUGIN_MANUFACTURER_CODE Rrmc
    PLUGIN_CODE Rmtr
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${RARE_METER_COPY_PLUGIN_AFTER_BUILD}
    PRODUCT_NAME "Rare Meter"
    FORMATS ${RARE_METER_FORMATS}
    VST3_CATEGORIES Analyzer Tools
    AU_MAIN_TYPE kAudioUnitType_Effect
)

clap_juce_extensions_plugin(
    TARGET RareMeter
    CLAP_ID "com.raremusic.raremeter"
    CLAP_FEATURES audio-effect analyzer utility stereo
)

target_sources(RareMeter
    PRIVATE
        src/dsp/LockFreeRingBuffer.h
        src/dsp/KWeightingFilter.cpp
        src/dsp/KWeightingFilter.h
        src/dsp/TruePeakMeter.cpp
        src/dsp/TruePeakMeter.h
        src/dsp/LoudnessEngine.cpp
        src/dsp/LoudnessEngine.h
        src/dsp/StereoAnalyzer.cpp
        src/dsp/StereoAnalyzer.h
        src/dsp/SpectrumAnalyzer.cpp
        src/dsp/SpectrumAnalyzer.h
        src/dsp/PlatformModel.cpp
        src/dsp/PlatformModel.h
        src/dsp/ReferencePlayer.cpp
        src/dsp/ReferencePlayer.h
        src/dsp/RetroSfxSynth.cpp
        src/dsp/RetroSfxSynth.h
        src/dsp/ComparisonEngine.cpp
        src/dsp/ComparisonEngine.h
        src/ui/DesignTokens.h
        src/ui/themes/ModernTheme.h
        src/ui/themes/EightBitTheme.h
        src/ui/RareLookAndFeel.cpp
        src/ui/RareLookAndFeel.h
        src/ui/TopBarComponent.cpp
        src/ui/TopBarComponent.h
        src/ui/TimelineComponent.cpp
        src/ui/TimelineComponent.h
        src/ui/LoudnessPanel.cpp
        src/ui/LoudnessPanel.h
        src/ui/StereoPanel.cpp
        src/ui/StereoPanel.h
        src/ui/SpectrumPanel.cpp
        src/ui/SpectrumPanel.h
        src/ui/ReferencePanel.cpp
        src/ui/ReferencePanel.h
        src/plugin/PluginProcessor.cpp
        src/plugin/PluginProcessor.h
        src/plugin/PluginEditor.cpp
        src/plugin/PluginEditor.h
)

target_include_directories(RareMeter
    PUBLIC
        src
)

target_compile_definitions(RareMeter
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_USE_FLAC=1
        JUCE_USE_OGGVORBIS=1
)

target_link_libraries(RareMeter
    PRIVATE
        RareMeterAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

if(RARE_METER_ENABLE_LTO)
    target_link_libraries(RareMeter PUBLIC juce::juce_recommended_lto_flags)
endif()

if(RARE_METER_BUILD_TESTS)
    enable_testing()

    # Link directly against RareMeter shared code static library so JUCE compiles only ONCE
    add_executable(RareMeterTests
        tests/PassThroughTests.cpp
        tests/LoudnessTests.cpp
        tests/StereoSpectrumTests.cpp
        tests/PlatformAndReferenceTests.cpp
        tests/ProcessorAndPerformanceTests.cpp
    )

    target_include_directories(RareMeterTests
        PRIVATE
            $<TARGET_PROPERTY:RareMeter,INCLUDE_DIRECTORIES>
    )

    target_compile_definitions(RareMeterTests
        PRIVATE
            $<TARGET_PROPERTY:RareMeter,COMPILE_DEFINITIONS>
    )

    target_link_libraries(RareMeterTests
        PRIVATE
            RareMeter
            RareMeterAssets
            Catch2::Catch2WithMain
    )

    include(CTest)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    include(Catch)
    catch_discover_tests(RareMeterTests)
endif()
