cmake_minimum_required(VERSION 4.2)

project(Strata VERSION 0.4.5 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static runtime: the plugin and the app run without a separately installed VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(cmake/Dependencies.cmake)
include(cmake/FactoryProfiles.cmake)
strata_embed_profiles("${CMAKE_CURRENT_BINARY_DIR}/generated/FactoryProfiles.cpp")

# ---------------------------------------------------------------------------
# DSP core: plain C++, no JUCE. Shared by plugin, renderer and tests.
add_library(strata_core STATIC
    Source/core/Params.cpp
    Source/core/Presets.cpp
    Source/core/Engine.cpp
    Source/legacy/LegacyModules.cpp
    Source/legacy/IrDecode.cpp
    Source/fx1/Profile.cpp
    Source/fx1/PickupSwap.cpp
    Source/fx1/MatchEq.cpp
    Source/fx1/Dynamics.cpp
    Source/fx1/StringRefresh.cpp
    Source/fx1/DiEnhancer.cpp
    Source/amp/Capture.cpp
    Source/amp/AmpSlot.cpp
    Source/cab/Impulse.cpp
    Source/cab/CabSlot.cpp
    Source/fx2/Compressor.cpp
    Source/fx2/JadeDrive.cpp
    Source/fx2/Fx2Stage.cpp
    Source/eq/EqStage.cpp
    Source/fx3/PostStage.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/generated/FactoryProfiles.cpp")

target_include_directories(strata_core PUBLIC Source)
set_target_properties(strata_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(strata_core PRIVATE nlohmann_json::nlohmann_json PUBLIC "$<LINK_LIBRARY:WHOLE_ARCHIVE,strata_nam>" strata_fftconv)
target_compile_features(strata_core PUBLIC cxx_std_20)
if (MSVC)
    target_compile_options(strata_core PRIVATE /W4 /permissive-)
endif()

# ---------------------------------------------------------------------------
# Plugin (VST3 + Standalone). The target "Strata" is JUCE's shared-code library.
juce_add_plugin(Strata
    COMPANY_NAME "Strata Audio"
    BUNDLE_ID audio.strata.strata
    PLUGIN_MANUFACTURER_CODE StAu
    PLUGIN_CODE Strt
    FORMATS VST3 Standalone
    PRODUCT_NAME "Strata"
    VST3_CATEGORIES Fx Distortion
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_SYNTH FALSE
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(StrataAssets
    SOURCES
        assets/phrase.pcm
        assets/pickup.png)

# Plugin sources and JUCE modules, shared by the plugin and the test program.
add_library(SharedCode INTERFACE)

target_sources(SharedCode
    INTERFACE
        Source/plugin/PluginProcessor.cpp
        Source/plugin/PluginEditor.cpp
        Source/plugin/ParameterLayout.cpp
        Source/plugin/DemoLoop.cpp
        Source/plugin/PresetLibrary.cpp
        Source/ui/PresetBrowser.cpp
        Source/ui/StrataLookAndFeel.cpp
        Source/ui/Controls.cpp
        Source/ui/Header.cpp
        Source/ui/SectionTabs.cpp
        Source/ui/Pages.cpp
        Source/ui/Footer.cpp)

target_compile_definitions(SharedCode
    INTERFACE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_ASIO=1
        JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SharedCode
    INTERFACE
        strata_core
        StrataAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Link-time optimisation only for the shipped plugin; it makes test builds very slow.
target_link_libraries(Strata PRIVATE SharedCode juce::juce_recommended_lto_flags)

# ---------------------------------------------------------------------------
# Offline renderer
juce_add_console_app(strata-render PRODUCT_NAME "strata-render")
target_sources(strata-render PRIVATE tools/strata-render/Main.cpp tools/strata-render/Args.cpp)
target_compile_definitions(strata-render PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    STRATA_VERSION="${PROJECT_VERSION}")
target_link_libraries(strata-render
    PRIVATE
        strata_core
        juce::juce_audio_formats
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Tests
enable_testing()
include(${catch2_SOURCE_DIR}/extras/Catch.cmake)

add_executable(StrataTests
    tests/SmokeTests.cpp
    tests/ParamsTests.cpp
    tests/ReferenceTests.cpp
    tests/GoldenTests.cpp
    tests/EngineTests.cpp
    tests/ProcessorTests.cpp
    tests/RenderArgsTests.cpp
    tests/EditorTests.cpp
    tests/ProfileTests.cpp
    tests/Fx1Tests.cpp
    tests/CaptureTests.cpp
    tests/AmpSlotTests.cpp
    tests/CabTests.cpp
    tests/Phase3Tests.cpp
    tests/Phase4Tests.cpp
    tests/MeasureTests.cpp
    tools/strata-render/Args.cpp)

target_compile_definitions(StrataTests PRIVATE
    STRATA_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
    STRATA_NAM_EXAMPLES="${nam_SOURCE_DIR}/example_models"
    STRATA_RENDER_EXE="$<TARGET_FILE:strata-render>")

target_link_libraries(StrataTests PRIVATE SharedCode Catch2::Catch2WithMain)
catch_discover_tests(StrataTests DISCOVERY_MODE PRE_TEST)
add_dependencies(StrataTests strata-render)

# Optional local R1 reference runs use the plugin's complete v3 preset loader,
# including both long IR slots. No model or audio is downloaded by the build.
add_executable(strata-reference EXCLUDE_FROM_ALL tools/rigmatch/reference/Render.cpp)
target_link_libraries(strata-reference PRIVATE SharedCode)
