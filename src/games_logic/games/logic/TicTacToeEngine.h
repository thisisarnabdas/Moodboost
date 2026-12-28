// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <array>

namespace moodboost {

class TicTacToeEngine {
public:
    enum class Difficulty {
        Easy,   // 100% random
        Medium, // 60% best move / 40% random
        Hard    // 100% optimal minimax
    };

    /// Board values: 0 = empty, 1 = human ('X'), 2 = AI ('O').
    /// Returns 1 if X won, 2 if O won, 3 if draw, 0 if ongoing.
    static int evaluateBoardStatus(const std::array<int, 9>& board);

    /// Optimal minimax move for `aiPlayer` (default 2 = 'O').
    static int computeBestMoveMinimax(const std::array<int, 9>& board, int aiPlayer = 2);

    /// Difficulty-based computer move: Easy random, Medium 60% minimax / 40% random, Hard minimax.
    static int chooseComputerMove(const std::array<int, 9>& board, Difficulty difficulty);

    /// Stable stats variant key: "easy", "medium", "hard".
    static QString difficultyVariantKey(Difficulty difficulty);
};

// Compatibility alias for existing callers that use the older engine name.
using TicTacToeWidget = TicTacToeEngine;

} // namespace moodboost
