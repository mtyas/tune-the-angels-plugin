cmake_minimum_required(VERSION 3.22)

project(TuneTheAngels VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

option(TTA_BUILD_TESTS "Build the unit tests" ON)
option(TTA_COPY_AFTER_BUILD "Copy plugins to the system plugin folders after building" OFF)

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# ------------------------------------------------------------------ JUCE + CLAP
# Point FETCHCONTENT_SOURCE_DIR_JUCE / FETCHCONTENT_SOURCE_DIR_CLAP_JUCE_EXTENSIONS at local
# checkouts to skip the downloads.
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.8
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

FetchContent_Declare(clap_juce_extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG main
    GIT_SUBMODULES_RECURSE TRUE)
FetchContent_MakeAvailable(clap_juce_extensions)

# ------------------------------------------------------------------ WebView2 (Windows 3D stage)
if(WIN32)
    include(cmake/WebView2.cmake)
endif()

# ------------------------------------------------------------------ Rust core (CHIMERA)
include(cmake/RustCore.cmake)

# ------------------------------------------------------------------ the plugin
set(TTA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND TTA_FORMATS AU)
endif()
if(UNIX AND NOT APPLE)
    list(APPEND TTA_FORMATS LV2)
endif()

set(TTA_EXTRA_ARGS)
if(WIN32 AND TTA_HAVE_WEBVIEW2)
    list(APPEND TTA_EXTRA_ARGS NEEDS_WEBVIEW2 TRUE)
endif()
if(UNIX AND NOT APPLE)
    list(APPEND TTA_EXTRA_ARGS NEEDS_WEB_BROWSER TRUE) # links gtk + webkit2gtk via pkg-config
endif()

juce_add_plugin(TuneTheAngels
    PRODUCT_NAME "Tune the Angels"
    COMPANY_NAME "mtyas"
    COMPANY_WEBSITE "https://mtyas.com"
    BUNDLE_ID "com.mtyas.tunetheangels"
    PLUGIN_MANUFACTURER_CODE Mtys
    PLUGIN_CODE TtAn
    DESCRIPTION "Physically modelled singing angel choir"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    LV2URI "https://mtyas.com/plugins/tunetheangels"
    FORMATS ${TTA_FORMATS}
    COPY_PLUGIN_AFTER_BUILD ${TTA_COPY_AFTER_BUILD}
    ${TTA_EXTRA_ARGS})

clap_juce_extensions_plugin(TARGET TuneTheAngels
    CLAP_ID "com.mtyas.tunetheangels"
    CLAP_FEATURES instrument synthesizer stereo
    CLAP_SUPPORT_URL "https://github.com/mtyas/tune-the-angels-plugin"
    CLAP_MANUAL_URL "https://github.com/mtyas/tune-the-angels-plugin/blob/main/docs/MANUAL.md")

# the 3D stage (prebuilt web bundle, zipped), the pronouncing dictionary, factory presets
file(GLOB_RECURSE TTA_STAGE_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/stage/dist/*")
set(TTA_STAGE_ZIP "${CMAKE_CURRENT_BINARY_DIR}/stage.zip")
add_custom_command(OUTPUT "${TTA_STAGE_ZIP}"
    COMMAND ${CMAKE_COMMAND} -E tar cf "${TTA_STAGE_ZIP}" --format=zip .
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/stage/dist"
    DEPENDS ${TTA_STAGE_FILES}
    COMMENT "Zipping the 3D stage")
file(GLOB TTA_PRESET_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/presets/*.ttapreset")
juce_add_binary_data(TuneTheAngelsData
    NAMESPACE TtaData
    SOURCES
        resources/cmudict.txt.gz
        "${TTA_STAGE_ZIP}"
        ${TTA_PRESET_FILES})

set(TTA_SOURCES
    source/PluginProcessor.cpp
    source/PluginEditor.cpp
    source/Params.cpp
    source/engine/ChoirEngine.cpp
    source/engine/VoiceAllocator.cpp
    source/engine/WorkerPool.cpp
    source/engine/HarmonyDetector.cpp
    source/engine/TextBank.cpp
    source/engine/Phonetics.cpp
    source/dsp/CathedralReverb.cpp
    source/dsp/FestiveSynth.cpp
    source/dsp/MasterBus.cpp
    source/state/MidiLearn.cpp
    source/state/PresetManager.cpp
    source/ui/LookAndFeel.cpp
    source/ui/Widgets.cpp
    source/ui/Pictures.cpp
    source/ui/HeaderBar.cpp
    source/ui/StagePage.cpp
    source/ui/AngelsPage.cpp
    source/ui/LyricsPage.cpp
    source/ui/PlayPage.cpp
    )

target_sources(TuneTheAngels PRIVATE ${TTA_SOURCES})
target_include_directories(TuneTheAngels PRIVATE source)

target_compile_definitions(TuneTheAngels
    PUBLIC
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
        TTA_VERSION_STRING="${PROJECT_VERSION}")

if(WIN32 AND TTA_HAVE_WEBVIEW2)
    target_compile_definitions(TuneTheAngels PUBLIC JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1 TTA_HAVE_WEBVIEW2=1)
endif()

target_link_libraries(TuneTheAngels
    PRIVATE
        TuneTheAngelsData
        tta_core
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ------------------------------------------------------------------ tests
if(TTA_BUILD_TESTS)
    add_executable(TuneTheAngelsTests
        tests/TestMain.cpp
        source/engine/VoiceAllocator.cpp
        source/engine/HarmonyDetector.cpp
        source/engine/Phonetics.cpp
        source/engine/WorkerPool.cpp)
    target_include_directories(TuneTheAngelsTests PRIVATE source)
    target_link_libraries(TuneTheAngelsTests PRIVATE juce::juce_core PUBLIC juce::juce_recommended_config_flags)
    target_compile_definitions(TuneTheAngelsTests PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0)
    enable_testing()
    add_test(NAME TuneTheAngelsTests COMMAND TuneTheAngelsTests)

    # end-to-end test of the real processor (links the plugin's shared code)
    add_executable(TuneTheAngelsSmokeTest tests/SmokeTest.cpp)
    target_include_directories(TuneTheAngelsSmokeTest PRIVATE source $<TARGET_PROPERTY:TuneTheAngels,INCLUDE_DIRECTORIES>)
    target_compile_definitions(TuneTheAngelsSmokeTest PRIVATE $<TARGET_PROPERTY:TuneTheAngels,COMPILE_DEFINITIONS>)
    target_compile_features(TuneTheAngelsSmokeTest PRIVATE cxx_std_20)
    target_link_libraries(TuneTheAngelsSmokeTest PRIVATE TuneTheAngels)
    add_test(NAME TuneTheAngelsSmokeTest COMMAND TuneTheAngelsSmokeTest)
endif()
