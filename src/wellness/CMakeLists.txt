# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Core)

add_library(mb_wellness STATIC
    services/AffirmationService.h
    services/AffirmationService.cpp
    services/IdleLockService.h
    services/IdleLockService.cpp
    services/RecommendationService.h
    services/RecommendationService.cpp
    services/ReminderService.h
    services/ReminderService.cpp
    services/StreakService.h
    services/StreakService.cpp
)
add_library(Moodboost::Wellness ALIAS mb_wellness)
set_target_properties(mb_wellness PROPERTIES POSITION_INDEPENDENT_CODE ON)
moodboost_harden_target(mb_wellness)
target_include_directories(mb_wellness PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(mb_wellness
    PUBLIC
        mb_foundation
        mb_data
        Qt6::Core
)
