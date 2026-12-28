# SPDX-License-Identifier: GPL-3.0-or-later
# Helper for first-party feature/service modules (the mb_* static libraries).
#
# mb_add_feature_module() creates a module with exactly the conventions every
# existing src/<module>/CMakeLists.txt repeats by hand:
#   * STATIC library, POSITION_INDEPENDENT_CODE ON (linked into the shared
#     moodboost_qml_module), moodboost_harden_target() (C++23, deprecation
#     errors, opt-in PCH),
#   * the module root on the PUBLIC include path, so headers are included as
#     e.g. "services/StreakService.h" or "games/logic/SnakeLogic.h",
#   * an optional Moodboost::<Name> ALIAS target.
#
# It deliberately does NOT add implicit link libraries: PUBLIC_LIBRARIES and
# PRIVATE_LIBRARIES are linked verbatim, in the order given. Keep them
# minimal and layer-correct (see docs/ADDING_A_FEATURE.md): a module may link
# only same-or-lower layers, PUBLIC only when its public headers include the
# dependency's headers, PRIVATE otherwise. tools/check_architecture.py
# enforces the layer direction.
#
# Usage (src/<feature>/CMakeLists.txt):
#   include(MoodboostFeature)
#   mb_add_feature_module(mb_<feature>
#       ALIAS Moodboost::<Feature>
#       QT_COMPONENTS Core
#       SOURCES
#           logic/<Feature>Logic.h
#           logic/<Feature>Logic.cpp
#       PUBLIC_LIBRARIES
#           mb_foundation
#           Qt6::Core
#       PRIVATE_LIBRARIES
#           mb_data
#   )
#
# A worked template lives in docs/feature-template/CMakeLists.txt.in.
include_guard(GLOBAL)

function(mb_add_feature_module target)
    set(options)
    set(oneValueArgs ALIAS)
    set(multiValueArgs SOURCES QT_COMPONENTS PUBLIC_LIBRARIES PRIVATE_LIBRARIES)
    cmake_parse_arguments(MBF "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(MBF_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "mb_add_feature_module(${target}): unknown arguments: ${MBF_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT MBF_SOURCES)
        message(FATAL_ERROR "mb_add_feature_module(${target}): SOURCES is required")
    endif()

    if(MBF_QT_COMPONENTS)
        # Each module requests exactly the Qt components it uses; the version
        # pin matches the root CMakeLists.txt (Qt 6.12.0 exactly).
        find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS ${MBF_QT_COMPONENTS})
    endif()

    add_library(${target} STATIC ${MBF_SOURCES})
    if(MBF_ALIAS)
        add_library(${MBF_ALIAS} ALIAS ${target})
    endif()
    set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
    moodboost_harden_target(${target})
    target_include_directories(${target} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

    if(MBF_PUBLIC_LIBRARIES)
        target_link_libraries(${target} PUBLIC ${MBF_PUBLIC_LIBRARIES})
    endif()
    if(MBF_PRIVATE_LIBRARIES)
        target_link_libraries(${target} PRIVATE ${MBF_PRIVATE_LIBRARIES})
    endif()
endfunction()
