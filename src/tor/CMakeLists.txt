# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Core Network Concurrent)

add_library(mb_tor STATIC
    services/TorDaemonManager.h
    services/TorDaemonManager.cpp
    services/TorChatService.h
    services/TorChatService.cpp
    ai/ChatModeration.h
    ai/ChatModeration.cpp
)
add_library(Moodboost::Tor ALIAS mb_tor)
set_target_properties(mb_tor PROPERTIES POSITION_INDEPENDENT_CODE ON)
moodboost_harden_target(mb_tor)
target_include_directories(mb_tor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
# mb_foundation is PRIVATE: no mb_tor public header includes core/Types.h
# (only ChatModeration.cpp does).
target_link_libraries(mb_tor
    PUBLIC
        Qt6::Core
        Qt6::Network
    PRIVATE
        mb_foundation
        Qt6::Concurrent
)
