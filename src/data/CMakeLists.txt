# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Core Gui)

add_library(mb_data STATIC
    JsonHelpers.h
    repositories/AchievementRepository.h
    repositories/AchievementRepository.cpp
    repositories/ContentRepository.h
    repositories/ContentRepository.cpp
    repositories/FeedbackRepository.h
    repositories/FeedbackRepository.cpp
    repositories/GameStatsRepository.h
    repositories/GameStatsRepository.cpp
    repositories/GratitudeRepository.h
    repositories/GratitudeRepository.cpp
    repositories/MoodRepository.h
    repositories/MoodRepository.cpp
    repositories/SettingsRepository.h
    repositories/SettingsRepository.cpp
    repositories/TaskRepository.h
    repositories/TaskRepository.cpp
    models/TaskModel.h
    models/TaskModel.cpp
    models/ContentResultsModel.h
    models/ContentResultsModel.cpp
)
add_library(Moodboost::Data ALIAS mb_data)
set_target_properties(mb_data PROPERTIES POSITION_INDEPENDENT_CODE ON)
moodboost_harden_target(mb_data)
target_include_directories(mb_data PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(mb_data
    PUBLIC
        mb_foundation
        mb_vault
        Qt6::Core
        Qt6::Gui
)
