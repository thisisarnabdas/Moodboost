# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12.0 EXACT REQUIRED COMPONENTS Core)

add_library(mb_games_logic STATIC
    games/GameAudio.h
    games/logic/GameMoodTuning.h
    games/logic/Board2048.h
    games/logic/Board2048.cpp
    games/logic/TetrisEngine.h
    games/logic/TetrisEngine.cpp
    games/logic/MinesweeperBoard.h
    games/logic/MinesweeperBoard.cpp
    games/logic/TicTacToeEngine.h
    games/logic/TicTacToeEngine.cpp
    games/logic/SnakeLogic.h
    games/logic/SnakeLogic.cpp
    games/logic/MemoryMatchLogic.h
    games/logic/MemoryMatchLogic.cpp
    games/logic/BreathingLogic.h
    games/logic/BreathingLogic.cpp
    games/logic/GratitudeLogic.h
    games/logic/GratitudeLogic.cpp
)
add_library(Moodboost::GamesLogic ALIAS mb_games_logic)
set_target_properties(mb_games_logic PROPERTIES POSITION_INDEPENDENT_CODE ON)
moodboost_harden_target(mb_games_logic)
target_include_directories(mb_games_logic PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(mb_games_logic PUBLIC mb_foundation Qt6::Core)
