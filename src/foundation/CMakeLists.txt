# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Core)

add_library(mb_foundation STATIC
    core/Types.h
)
add_library(Moodboost::Foundation ALIAS mb_foundation)
# Header-only (core/Types.h, no Q_OBJECT): never moc-scan it. Explicit CXX
# linker language keeps CMake happy when AUTOMOC produces no compilation unit.
set_target_properties(mb_foundation PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    AUTOMOC OFF
    LINKER_LANGUAGE CXX
)
moodboost_harden_target(mb_foundation)
target_include_directories(mb_foundation PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(mb_foundation PUBLIC
    QT_NO_CAST_FROM_BYTEARRAY
    MOODBOOST_VERSION="${PROJECT_VERSION}"
    MOODBOOST_IA_COLLECTION="${MOODBOOST_IA_COLLECTION}"
    MOODBOOST_FEEDBACK_EMAIL="${MOODBOOST_FEEDBACK_EMAIL}"
    MOODBOOST_TOR_CHAT_HOST="${MOODBOOST_TOR_CHAT_HOST}"
    MOODBOOST_TOR_CHAT_PORT=${MOODBOOST_TOR_CHAT_PORT}
    MOODBOOST_TOR_CHAT_CHANNEL="${MOODBOOST_TOR_CHAT_CHANNEL}"
)
target_link_libraries(mb_foundation PUBLIC Qt6::Core)
target_sources(mb_foundation INTERFACE $<TARGET_OBJECTS:mb_resources_core>)
