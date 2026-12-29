# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)

set(MOODBOOST_VERSION "1.0" CACHE STRING "Moodboost version (major.minor)")

project(Moodboost
    VERSION ${MOODBOOST_VERSION}
    DESCRIPTION "Privacy-first offline-capable desktop wellness companion"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTORCC ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(MoodboostCompiler)
include(MoodboostQml)

# Documented CMake cache options
set(MOODBOOST_IA_COLLECTION "moodboost_wellness" CACHE STRING "Internet Archive curated wellness collection identifier")
set(MOODBOOST_FEEDBACK_EMAIL "feedback@moodboost.example.org" CACHE STRING "Recipient email address for user-reviewed mailto feedback")
set(MOODBOOST_TOR_CHAT_HOST "oftcnet6xg6roj6d7id4y4cu6dchysacqj2ldgea73qzdagufflqxrid.onion" CACHE STRING "Default Tor v3 .onion IRC relay host for anonymous group chat")
set(MOODBOOST_TOR_CHAT_PORT 6667 CACHE STRING "Default Tor v3 .onion IRC relay port")
set(MOODBOOST_TOR_CHAT_CHANNEL "moodboost-community" CACHE STRING "Fixed anonymous group chat channel name (without leading #) auto-joined by all users")
option(MOODBOOST_BUILD_TESTS "Build Moodboost Qt Test verification suites" ON)
option(CHATGUARD_ENABLE_STAGE2 "Build optional INT8 ONNX Stage 2 classifier" OFF)
option(MOODBOOST_ENABLE_LTO "Opt-in ThinLTO Release builds (measure before enabling)" OFF)
option(MOODBOOST_ENABLE_UNITY "Opt-in CMake unity builds for stable modules (measure before enabling)" OFF)
option(MOODBOOST_ENABLE_PCH "Opt-in per-target precompiled headers (measure before enabling)" OFF)
option(MOODBOOST_ENABLE_CCACHE "Use ccache as compiler launcher when found (opt-in)" OFF)
set(MOODBOOST_LINK_POOL_DEPTH 0 CACHE STRING
    "Ninja link job-pool depth for first-party targets (0 = no pool; try 1 with LTO on low-RAM machines)")

# Layer order (dependencies may only point down; see slice A audit):
#   mb_foundation -> mb_vault -> mb_data -> services (mb_wellness/mb_content/
#   mb_tor/mb_ai_helpers) -> features (mb_games_logic, chatguard_moderation,
#   companion_core) -> QML modules (moodboost_qml_module, companion_qml_module)
#   -> moodboost exe / tests. PUBLIC links only where public headers include
#   the dependency's headers; everything else is PRIVATE.

if(MOODBOOST_BUILD_TESTS)
    enable_testing()
endif()

moodboost_require_clang()

# ccache: opt-in launcher. Never override a launcher the user already set
# (e.g. -DCMAKE_CXX_COMPILER_LAUNCHER=sccache keeps working without this).
# With MOODBOOST_ENABLE_PCH also export CCACHE_SLOPPINESS=pch_defines,time_macros.
if(MOODBOOST_ENABLE_CCACHE AND NOT CMAKE_CXX_COMPILER_LAUNCHER)
    find_program(MOODBOOST_CCACHE_PROGRAM ccache)
    if(MOODBOOST_CCACHE_PROGRAM)
        set(CMAKE_C_COMPILER_LAUNCHER "${MOODBOOST_CCACHE_PROGRAM}")
        set(CMAKE_CXX_COMPILER_LAUNCHER "${MOODBOOST_CCACHE_PROGRAM}")
        message(STATUS "Moodboost: ccache launcher enabled (${MOODBOOST_CCACHE_PROGRAM})")
    else()
        message(WARNING "MOODBOOST_ENABLE_CCACHE requested but ccache was not found")
    endif()
endif()

# Ninja link pool (opt-in): caps concurrent lld/LTO links on low-RAM machines.
if(MOODBOOST_LINK_POOL_DEPTH GREATER 0)
    set_property(GLOBAL PROPERTY JOB_POOLS
        "moodboost_link=${MOODBOOST_LINK_POOL_DEPTH}")
endif()

# Opt-in build experiments (all default OFF; keep only measured winners).
# Unity is scoped per-target below (stable static modules only): a global
# CMAKE_UNITY_BUILD would also unity-build third-party C sources and the QML
# modules (moc/QML registration TUs), which is slow and collision-prone.
if(MOODBOOST_ENABLE_LTO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT _moodboost_ipo_supported LANGUAGES CXX)
    if(_moodboost_ipo_supported)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO TRUE)
        # Third-party targets opt back out in MoodboostDependencies.cmake.
    else()
        message(WARNING "MOODBOOST_ENABLE_LTO requested but IPO is not supported by this toolchain")
    endif()
endif()

# Qt 6.12.x; each target/subdirectory requests the components it needs.
find_package(Qt6 6.12.0 REQUIRED COMPONENTS
    Core
    Gui
    Svg
    Network
    Multimedia
    Concurrent
    LinguistTools
    Qml
    Quick
    QuickControls2
    QuickLayouts
    QuickDialogs2
    Test
    LabsPlatform
)

qt_standard_project_setup(REQUIRES 6.12)
set(CMAKE_AUTOUIC OFF)

message(STATUS "Moodboost requires Qt 6.12.x; found Qt ${Qt6_VERSION}")
if(Qt6_VERSION VERSION_LESS "6.12.0" OR NOT Qt6_VERSION VERSION_LESS "6.13.0")
    message(FATAL_ERROR "Qt 6.12.x is required (found ${Qt6_VERSION}).")
endif()

include(MoodboostDependencies)

# ChatGuard lightweight moderation module, bottom-layer modules and on-device companion module.

# Embedded Qt resources as OBJECT libraries so static archive linking never strips
# qrc registration. Core JSON is separate from QML fonts/icons/sounds.
# rcc's default threshold (70) only compresses when >70% is saved, leaving
# fonts/sounds/most JSON embedded raw. --threshold 10 compresses anything
# saving >10% (fonts alone: ~632 KB -> ~285 KB); Qt decompresses
# transparently on read. See slice C measurements.
set_source_files_properties(resources/resources_core.qrc
    resources/resources_qml_fonts.qrc resources/resources_qml_icons.qrc
    resources/resources_qml_sounds.qrc
    PROPERTIES AUTORCC_OPTIONS "--threshold;10")

add_library(mb_resources_core OBJECT resources/resources_core.qrc)
set_target_properties(mb_resources_core PROPERTIES POSITION_INDEPENDENT_CODE ON AUTOMOC OFF)
target_link_libraries(mb_resources_core PRIVATE Qt6::Core)
moodboost_harden_target(mb_resources_core)

# Split by asset class so rcc + generated-array compile parallelize and an
# icon-only change does not recompile font/sound arrays (slice B).
add_library(mb_resources_qml_fonts OBJECT resources/resources_qml_fonts.qrc)
add_library(mb_resources_qml_icons OBJECT resources/resources_qml_icons.qrc)
add_library(mb_resources_qml_sounds OBJECT resources/resources_qml_sounds.qrc)
foreach(_mb_qml_res IN ITEMS
        mb_resources_qml_fonts mb_resources_qml_icons mb_resources_qml_sounds)
    set_target_properties(${_mb_qml_res} PROPERTIES
        POSITION_INDEPENDENT_CODE ON AUTOMOC OFF)
    target_link_libraries(${_mb_qml_res} PRIVATE Qt6::Core)
    moodboost_harden_target(${_mb_qml_res})
endforeach()

add_subdirectory(moderation)
add_subdirectory(src)
add_subdirectory(ai_companion)
add_subdirectory(src/ui_qml)

if(MOODBOOST_ENABLE_UNITY)
    foreach(_mb_unity_target IN ITEMS
            mb_vault mb_data mb_wellness mb_content mb_tor mb_ai_helpers
            mb_games_logic mb_app_support chatguard_moderation companion_core)
        set_target_properties(${_mb_unity_target} PROPERTIES
            UNITY_BUILD ON
            UNITY_BUILD_BATCH_SIZE 8)
    endforeach()
endif()

# Qt Test Suites
if(MOODBOOST_BUILD_TESTS)
    function(moodboost_add_test target_name)
        set(options)
        set(oneValueArgs)
        set(multiValueArgs LIBRARIES)
        cmake_parse_arguments(MBT "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})
        add_executable(${target_name} "tests/${target_name}.cpp")
        target_compile_definitions(${target_name} PRIVATE
            MOODBOOST_TEST_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures"
        )
        target_link_libraries(${target_name} PRIVATE ${MBT_LIBRARIES} Qt6::Test)
        moodboost_harden_target(${target_name})
        add_test(NAME ${target_name} COMMAND ${target_name})
    endfunction()

    # Security integration exercises encrypted repository round-trips (mb_vault + mb_data).
    moodboost_add_test(tst_security LIBRARIES mb_vault mb_data)

    moodboost_add_test(tst_repositories LIBRARIES mb_vault mb_data)

    moodboost_add_test(tst_services_and_streaks LIBRARIES
        mb_vault mb_data mb_wellness mb_content Qt6::Svg)
    # Icon rendering assertion uses the bundled QML resources.
    # Only the icons are exercised here; fonts/sounds stay out of this test.
    target_sources(tst_services_and_streaks PRIVATE $<TARGET_OBJECTS:mb_resources_qml_icons>)

    moodboost_add_test(tst_games LIBRARIES mb_games_logic)
    # companion_core arrives as link-only via mb_ai_helpers PRIVATE; tst_ai includes no companion headers.
    moodboost_add_test(tst_ai LIBRARIES mb_ai_helpers)
    moodboost_add_test(tst_tor_chat LIBRARIES mb_tor mb_vault)

    add_executable(tst_user_journey tests/tst_user_journey.cpp)
    target_link_libraries(tst_user_journey PRIVATE
        moodboost_qml_module
        companion_qml_module
        mb_data
        mb_tor
        mb_ai_helpers
        mb_vault
        Qt6::Test
        Qt6::Qml
        Qt6::Quick
        Qt6::Network
    )
    target_include_directories(tst_user_journey PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    moodboost_harden_target(tst_user_journey)
    add_test(NAME tst_user_journey COMMAND tst_user_journey)
    set_tests_properties(tst_user_journey PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )

    add_executable(tst_qml tests/tst_qml.cpp)
    # Direct links for headers tst_qml.cpp itself includes (SettingsRepository,
    # ChatModeration/TorChatService, ModelManager, CryptoUtils/SecureBuffer);
    # do not rely on moodboost_qml_module re-exporting them.
    target_link_libraries(tst_qml PRIVATE
        moodboost_qml_module
        companion_qml_module
        mb_data
        mb_tor
        mb_ai_helpers
        mb_vault
        Qt6::Test
        Qt6::Qml
        Qt6::Quick
    )
    target_include_directories(tst_qml PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    moodboost_harden_target(tst_qml)
    add_test(NAME tst_qml COMMAND tst_qml)
    set_tests_properties(tst_qml PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )

    # Manual benchmark harness (not part of ctest) for local model speed/memory reporting.
    add_executable(model_bench tests/model_bench.cpp)
    target_link_libraries(model_bench PRIVATE
        mb_ai_helpers
        chatguard_moderation
        Qt6::Core
    )
    moodboost_harden_target(model_bench)
endif()
