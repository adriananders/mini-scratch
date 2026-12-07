cmake_minimum_required(VERSION 3.22)

project(MiniScratch
    VERSION 0.1.0
    DESCRIPTION "Cross-platform JUCE Portablism & DAW-Recordable Scratch Instrument for Numark Mixtrack Go"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ==============================================================================
# Build Options
# ==============================================================================
option(MINISCRATCH_HEADLESS     "Build zero-GUI headless targets only (e.g., Raspberry Pi)" OFF)
option(MINISCRATCH_STEAMDECK    "Build native Steam Deck Linux GUI Standalone (SteamOS Gaming Mode)" OFF)
option(MINISCRATCH_BUILD_PLUGIN "Build Audio Plugin (VST3 / AU / AUv3 / Standalone)"         ON)
option(MINISCRATCH_BUILD_BRIDGE "Build Ableton Companion MIDI Bridge"                        ON)
option(MINISCRATCH_BUILD_TOOLS  "Build Phase 0 Hardware Probe CLI (miniscratch_probe)"       ON)
option(MINISCRATCH_BUILD_TESTS  "Build Catch2 v3 unit & determinism test suite"              ON)
option(MINISCRATCH_ENABLE_HID   "Enable USB HID transport via hidapi"                        ON)

if(MINISCRATCH_STEAMDECK)
    set(MINISCRATCH_HEADLESS OFF CACHE BOOL "" FORCE)
    set(MINISCRATCH_BUILD_PLUGIN ON CACHE BOOL "" FORCE)
    set(MINISCRATCH_BUILD_BRIDGE OFF CACHE BOOL "" FORCE)
endif()

if(IOS)
    # iOS does not expose raw IOKit USB HID without MFi entitlements; CoreMIDI + BLE-MIDI used.
    set(MINISCRATCH_ENABLE_HID OFF CACHE BOOL "" FORCE)
    set(MINISCRATCH_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    set(MINISCRATCH_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(MINISCRATCH_BUILD_BRIDGE OFF CACHE BOOL "" FORCE)
endif()

if(MINISCRATCH_HEADLESS)
    set(MINISCRATCH_BUILD_PLUGIN OFF CACHE BOOL "" FORCE)
    set(MINISCRATCH_BUILD_BRIDGE OFF CACHE BOOL "" FORCE)
endif()

# ==============================================================================
# Dependencies via FetchContent (Shared ~/.juce_cache)
# ==============================================================================
include(FetchContent)

if(WIN32)
    set(_MS_HOME "$ENV{USERPROFILE}")
else()
    set(_MS_HOME "$ENV{HOME}")
endif()
if(NOT FETCHCONTENT_BASE_DIR)
    set(FETCHCONTENT_BASE_DIR "${_MS_HOME}/.juce_cache")
endif()

if(MINISCRATCH_HEADLESS)
    set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
    set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
endif()

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.12
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(JUCE)

if(MINISCRATCH_ENABLE_HID)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    set(HIDAPI_BUILD_HIDTEST OFF CACHE BOOL "" FORCE)
    set(HIDAPI_WITH_LIBUSB OFF CACHE BOOL "" FORCE) # Use native hidraw on Linux, IOKit on macOS, Win32 on Windows
    FetchContent_Declare(
        hidapi
        GIT_REPOSITORY https://github.com/libusb/hidapi.git
        GIT_TAG        hidapi-0.15.0
        GIT_SHALLOW    ON
    )
    FetchContent_MakeAvailable(hidapi)
endif()

if(MINISCRATCH_BUILD_TESTS)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.7.1
        GIT_SHALLOW    ON
    )
    FetchContent_MakeAvailable(Catch2)
    enable_testing()
endif()

# ==============================================================================
# Platform Toolchain Includes
# ==============================================================================
if(IOS)
    include(cmake/PlatformiOS.cmake)
elseif(APPLE)
    include(cmake/PlatformMacOS.cmake)
elseif(WIN32)
    include(cmake/PlatformWindows.cmake)
elseif(UNIX)
    if(MINISCRATCH_HEADLESS)
        include(cmake/PlatformRaspiHeadless.cmake)
    else()
        include(cmake/PlatformSteamDeck.cmake)
    endif()
endif()

# ==============================================================================
# Target 1: libminiscratch_core (100% Headless-Safe Real-Time DSP & Controller Core)
# ==============================================================================
set(MINISCRATCH_CORE_SOURCES
    Source/core/dsp/VinylPhysicsEngine.cpp
    Source/core/dsp/ScratchResampler.cpp
    Source/core/dsp/BattleCrossfader.cpp
    Source/core/dsp/StemMixer.cpp
    Source/core/dsp/PitchSynthEngine.cpp
    Source/core/dsp/BattleFXRack.cpp
    Source/core/dsp/ScratchDeck.cpp
    Source/core/dsp/TrainingEngine.cpp
    Source/core/dsp/ScratchEngine.cpp
    Source/core/io/SampleCache.cpp
    Source/core/io/WavSessionRecorder.cpp
    Source/core/io/ConfigStore.cpp
    Source/core/io/CrateStore.cpp
    Source/core/controller/MixtrackGoMap.cpp
    Source/core/controller/CanonicalMidiCodec.cpp
    Source/core/controller/DirectMidiTransport.cpp
    Source/core/controller/HidTransport.cpp
)

add_library(miniscratch_core STATIC ${MINISCRATCH_CORE_SOURCES})

target_include_directories(miniscratch_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/Source
)

target_link_libraries(miniscratch_core
    PUBLIC
        juce::juce_core
        juce::juce_events
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_dsp
)

target_compile_definitions(miniscratch_core
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_USE_FLAC=1
        JUCE_USE_OGGVORBIS=1
        MINISCRATCH_VERSION_STRING="${PROJECT_VERSION}"
)

if(UNIX AND NOT APPLE)
    target_compile_definitions(miniscratch_core PUBLIC JUCE_ALSA=1 JUCE_JACK=0)
endif()

if(MINISCRATCH_ENABLE_HID)
    target_compile_definitions(miniscratch_core PUBLIC MINISCRATCH_HAS_HIDAPI=1)
    if(TARGET hidapi::hidapi)
        target_link_libraries(miniscratch_core PUBLIC hidapi::hidapi)
    elseif(TARGET hidapi_hidraw)
        target_link_libraries(miniscratch_core PUBLIC hidapi_hidraw)
    elseif(TARGET hidapi_darwin)
        target_link_libraries(miniscratch_core PUBLIC hidapi_darwin)
    elseif(TARGET hidapi_winapi)
        target_link_libraries(miniscratch_core PUBLIC hidapi_winapi)
    endif()
else()
    target_compile_definitions(miniscratch_core PUBLIC MINISCRATCH_HAS_HIDAPI=0)
endif()

if(MSVC)
    target_compile_options(miniscratch_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(miniscratch_core PRIVATE -Wall -Wextra -Wpedantic -Wno-unused-parameter)
endif()

# ==============================================================================
# Target 2: Headless Daemon (miniscratchd — Zero X11 / Zero GUI Dependencies!)
# ==============================================================================
if(NOT IOS)
    juce_add_console_app(miniscratchd
        PRODUCT_NAME "miniscratchd"
        COMPANY_NAME "GlitchyGloomy"
        COMPANY_COPYRIGHT "Copyright (c) 2026 GlitchyGloomy"
    )
    target_sources(miniscratchd PRIVATE
        Source/headless/HeadlessMain.cpp
        Source/headless/EmbeddedWebServer.cpp
    )
    target_link_libraries(miniscratchd PRIVATE
        miniscratch_core
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )
    target_compile_definitions(miniscratchd PRIVATE
        JUCE_APPLICATION_NAME_STRING="miniscratchd"
        JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
    )
endif()

# ==============================================================================
# Target 3: Phase 0 Hardware Probe CLI (miniscratch_probe)
# ==============================================================================
if(MINISCRATCH_BUILD_TOOLS)
    juce_add_console_app(miniscratch_probe
        PRODUCT_NAME "miniscratch_probe"
        COMPANY_NAME "GlitchyGloomy"
        COMPANY_COPYRIGHT "Copyright (c) 2026 GlitchyGloomy"
    )
    target_sources(miniscratch_probe PRIVATE
        Source/tools/HardwareProbeMain.cpp
    )
    target_link_libraries(miniscratch_probe PRIVATE
        miniscratch_core
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )
endif()

# ==============================================================================
# Target 4: MiniScratch Audio Plugin & Standalone (macOS / Windows / iOS / iPadOS)
# ==============================================================================
if(MINISCRATCH_BUILD_PLUGIN)
    if(IOS)
        set(MINISCRATCH_PLUGIN_FORMATS Standalone AUv3)
        set(MINISCRATCH_ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_ios.png")
        set(MINISCRATCH_ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_ios.png")
    elseif(APPLE)
        set(MINISCRATCH_PLUGIN_FORMATS Standalone VST3 AU)
        set(MINISCRATCH_ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_1024.png")
        set(MINISCRATCH_ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_128.png")
    elseif(WIN32)
        set(MINISCRATCH_PLUGIN_FORMATS Standalone VST3)
        set(MINISCRATCH_ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_1024.png")
        set(MINISCRATCH_ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_128.png")
    elseif(MINISCRATCH_STEAMDECK)
        # Native Linux ELF binary launched directly from SteamOS Gaming Mode primary UI
        set(MINISCRATCH_PLUGIN_FORMATS Standalone)
        set(MINISCRATCH_ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_512.png")
        set(MINISCRATCH_ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_128.png")
    else()
        set(MINISCRATCH_PLUGIN_FORMATS Standalone VST3)
        set(MINISCRATCH_ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_512.png")
        set(MINISCRATCH_ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_128.png")
    endif()

    juce_add_plugin(MiniScratch
        COMPANY_NAME "GlitchyGloomy"
        COMPANY_COPYRIGHT "Copyright (c) 2026 GlitchyGloomy"
        BUNDLE_ID "com.glitchygloomy.miniscratch"
        PLUGIN_MANUFACTURER_CODE GlGl
        PLUGIN_CODE Mscr
        ICON_BIG "${MINISCRATCH_ICON_BIG}"
        ICON_SMALL "${MINISCRATCH_ICON_SMALL}"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        FORMATS ${MINISCRATCH_PLUGIN_FORMATS}
        PRODUCT_NAME "MiniScratch"
        MICROPHONE_PERMISSION_ENABLED FALSE
        BLUETOOTH_PERMISSION_ENABLED TRUE
        BLUETOOTH_PERMISSION_TEXT "MiniScratch connects to the Numark Mixtrack Go over Bluetooth LE MIDI."
        FILE_SHARING_ENABLED TRUE
        DOCUMENT_BROWSER_ENABLED TRUE
        BACKGROUND_AUDIO_ENABLED TRUE
        BACKGROUND_BLE_ENABLED TRUE
    )

    target_sources(MiniScratch PRIVATE
        Source/plugin/MiniScratchProcessor.cpp
        Source/plugin/MiniScratchEditor.cpp
    )

    if(TARGET MiniScratch_Standalone)
        target_sources(MiniScratch_Standalone PRIVATE
            Source/plugin/StandaloneAudioHook.cpp
        )
    endif()

    target_link_libraries(MiniScratch
        PRIVATE
            miniscratch_core
            juce::juce_audio_processors
            juce::juce_audio_utils
            juce::juce_gui_basics
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    target_compile_definitions(MiniScratch
        PUBLIC
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_DISPLAY_SPLASH_SCREEN=0
    )

    if(IOS)
        miniscratch_configure_ios_target(MiniScratch)
    endif()
endif()

# ==============================================================================
# Target 5: Companion Ableton MIDI Bridge (MiniScratchMidiBridge)
# ==============================================================================
if(MINISCRATCH_BUILD_BRIDGE)
    if(APPLE)
        set(BRIDGE_FORMATS Standalone AU VST3)
    else()
        set(BRIDGE_FORMATS Standalone VST3)
    endif()

    juce_add_plugin(MiniScratchMidiBridge
        COMPANY_NAME "GlitchyGloomy"
        COMPANY_COPYRIGHT "Copyright (c) 2026 GlitchyGloomy"
        BUNDLE_ID "com.glitchygloomy.miniscratch.midibridge"
        PLUGIN_MANUFACTURER_CODE GlGl
        PLUGIN_CODE MsBr
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_1024.png"
        ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/miniscratch_icon_128.png"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT TRUE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        FORMATS ${BRIDGE_FORMATS}
        PRODUCT_NAME "MiniScratch MIDI Bridge"
    )

    target_sources(MiniScratchMidiBridge PRIVATE
        Source/midi_bridge/MiniScratchMidiBridge.cpp
    )

    target_link_libraries(MiniScratchMidiBridge
        PRIVATE
            miniscratch_core
            juce::juce_audio_processors
            juce::juce_audio_utils
            juce::juce_gui_basics
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    target_compile_definitions(MiniScratchMidiBridge
        PUBLIC
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_DISPLAY_SPLASH_SCREEN=0
    )
endif()

# ==============================================================================
# Target 6: Catch2 v3 Automated Test Suite
# ==============================================================================
if(MINISCRATCH_BUILD_TESTS)
    add_executable(MiniScratchTests
        tests/VinylPhysicsTests.cpp
        tests/CrossfaderCutTests.cpp
        tests/ResamplerAndStemTests.cpp
        tests/MidiDeterminismTests.cpp
        tests/RealTimeSafetyTests.cpp
        Source/plugin/MiniScratchProcessor.cpp
    )

    target_link_libraries(MiniScratchTests
        PRIVATE
            miniscratch_core
            juce::juce_audio_processors
            juce::juce_audio_utils
            juce::juce_gui_basics
            Catch2::Catch2WithMain
    )

    target_compile_definitions(MiniScratchTests
        PRIVATE
            MINISCRATCH_TESTING=1
            JUCE_STANDALONE_APPLICATION=0
            JUCE_VST3_CAN_REPLACE_VST2=0
    )

    include(Catch)
    catch_discover_tests(MiniScratchTests)
endif()
