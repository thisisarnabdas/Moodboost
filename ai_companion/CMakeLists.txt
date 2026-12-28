# SPDX-License-Identifier: GPL-3.0-or-later
# On-device AI companion module (multi-file model folder, opaque storage, QML API).

find_package(Qt6 6.12.0 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    Network
    Concurrent
    Test
)

option(COMPANION_BUILD_TESTS "Build tst_companion" ${MOODBOOST_BUILD_TESTS})

# Shared size policy (sections + dead-strip, hidden visibility); see
# cmake/MoodboostCompiler.cmake. Already included by the root project, the
# include_guard makes this a no-op there.
if(NOT COMMAND moodboost_apply_size_policy
        AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../cmake/MoodboostCompiler.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/MoodboostCompiler.cmake")
endif()

function(companion_harden_target target)
    target_compile_features(${target} PUBLIC cxx_std_23)
    target_compile_definitions(${target} PRIVATE
        QT_DISABLE_DEPRECATED_UP_TO=0x060C00
    )
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    if(COMMAND moodboost_apply_size_policy)
        moodboost_apply_size_policy(${target})
    endif()
    if(MSVC)
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/we4996>")
    else()
        target_compile_options(${target} PRIVATE
            "$<$<COMPILE_LANGUAGE:CXX>:-Werror=deprecated-declarations>"
        )
    endif()
    if(MOODBOOST_ENABLE_PCH)
        target_precompile_headers(${target} PRIVATE
            <QObject>
            <QString>
            <QVector>
        )
    endif()
endfunction()

add_library(companion_core STATIC
    core/CompanionConfig.h
    core/CompanionTypes.h
    core/CompanionDownloader.h
    core/CompanionDownloader.cpp
    core/CompanionEngine.h
    core/CompanionEngine.cpp
    core/CompanionModelManager.h
    core/CompanionModelManager.cpp
)
add_library(Moodboost::CompanionCore ALIAS companion_core)
# PIC: linked into the SHARED companion_qml_module (and mb_ai_helpers consumers).
set_target_properties(companion_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
companion_harden_target(companion_core)
target_include_directories(companion_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core")
# Qt6::Concurrent is PRIVATE: QtConcurrentRun/QFutureWatcher appear only in
# CompanionDownloader.cpp, never in a public header.
target_link_libraries(companion_core
    PUBLIC
        Qt6::Core
        Qt6::Network
    PRIVATE
        Qt6::Concurrent
)
# MNN is PRIVATE: its headers are included only by CompanionEngine.cpp and
# must not leak to companion_core consumers. Fail at configure time, not at
# final link, if the pinned MNN FetchContent in
# cmake/MoodboostDependencies.cmake did not run.
if(NOT TARGET MNN)
    message(FATAL_ERROR "companion_core requires the MNN target from MoodboostDependencies")
endif()
target_link_libraries(companion_core PRIVATE MNN)
target_include_directories(companion_core PRIVATE ${MOODBOOST_MNN_INCLUDE_DIRS})

qt_add_library(companion_qml_module SHARED)
add_library(Moodboost::CompanionQml ALIAS companion_qml_module)
qt_add_qml_module(companion_qml_module
    URI App.Companion
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml/App/Companion"
    QML_FILES
        qml/CompanionDownloadGate.qml
    SOURCES
        qml/AiCompanion.h
        qml/AiCompanion.cpp
)
target_include_directories(companion_qml_module PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/qml"
    "${CMAKE_CURRENT_SOURCE_DIR}/core"
)
# Qt6::Qml is PUBLIC: AiCompanion.h includes QtQml/qqmlregistration.h, so
# every consumer including it needs the Qml include path.
target_link_libraries(companion_qml_module
    PUBLIC
        mb_foundation
        mb_ai_helpers
        Qt6::Qml
    PRIVATE
        companion_core
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Gui
        Qt6::Network
        Qt6::Concurrent
)
companion_harden_target(companion_qml_module)
set_target_properties(companion_qml_module PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}")
target_compile_definitions(companion_qml_module PRIVATE COMPANION_QML_MODULE_LIBRARY)

if(COMPANION_BUILD_TESTS AND TARGET Qt6::Test)
    add_executable(tst_companion tests/tst_companion.cpp)
    companion_harden_target(tst_companion)
    target_compile_definitions(tst_companion PRIVATE
        QT_DISABLE_DEPRECATED_UP_TO=0x060C00
    )
    target_include_directories(tst_companion PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/qml"
        "${CMAKE_CURRENT_SOURCE_DIR}/core"
        "${CMAKE_SOURCE_DIR}/src"
    )
    target_link_libraries(tst_companion PRIVATE
        companion_qml_module
        Qt6::Test
        Qt6::Qml
        Qt6::Quick
    )
    target_compile_definitions(tst_companion PRIVATE
        COMPANION_QML_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
        COMPANION_PROJECT_QML_DIR="${CMAKE_SOURCE_DIR}/qml"
        COMPANION_PROJECT_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
    )
    add_test(NAME tst_companion COMMAND tst_companion)
    set_tests_properties(tst_companion PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()
