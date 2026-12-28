// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/logic/TicTacToeEngine.h"

#include <QRandomGenerator>
#include <QVector>
#include <algorithm>

namespace moodboost {

namespace {

int minimaxScore(std::array<int, 9>& board,
                 int depth,
                 bool isMaximizing,
                 int aiPlayer,
                 int humanPlayer,
                 int alpha,
                 int beta) {
    const int status = TicTacToeEngine::evaluateBoardStatus(board);
    if (status == aiPlayer) {
        return 10 - depth;
    }
    if (status == humanPlayer) {
        return depth - 10;
    }
    if (status == 3) {
        return 0;
    }

    if (isMaximizing) {
        int best = -1000;
        for (int i = 0; i < 9; ++i) {
            if (board[i] != 0) {
                continue;
            }
            board[i] = aiPlayer;
            const int score = minimaxScore(board, depth + 1, false, aiPlayer, humanPlayer, alpha, beta);
            board[i] = 0;
            best = std::max(best, score);
            alpha = std::max(alpha, best);
            if (beta <= alpha) {
                break;
            }
        }
        return best;
    }

    int best = 1000;
    for (int i = 0; i < 9; ++i) {
        if (board[i] != 0) {
            continue;
        }
        board[i] = humanPlayer;
        const int score = minimaxScore(board, depth + 1, true, aiPlayer, humanPlayer, alpha, beta);
        board[i] = 0;
        best = std::min(best, score);
        beta = std::min(beta, best);
        if (beta <= alpha) {
            break;
        }
    }
    return best;
}

} // namespace

int TicTacToeEngine::evaluateBoardStatus(const std::array<int, 9>& board) {
    static constexpr int kLines[8][3] = {
        {0, 1, 2}, {3, 4, 5}, {6, 7, 8},
        {0, 3, 6}, {1, 4, 7}, {2, 5, 8},
        {0, 4, 8}, {2, 4, 6}
    };

    for (const auto& line : kLines) {
        const int a = board[line[0]];
        if (a != 0 && a == board[line[1]] && a == board[line[2]]) {
            return a;
        }
    }

    for (int cell : board) {
        if (cell == 0) {
            return 0;
        }
    }
    return 3;
}

int TicTacToeEngine::computeBestMoveMinimax(const std::array<int, 9>& board, int aiPlayer) {
    if (evaluateBoardStatus(board) != 0) {
        return -1;
    }

    const int humanPlayer = (aiPlayer == 1) ? 2 : 1;
    std::array<int, 9> scratch = board;
    int bestMove = -1;
    int bestScore = -1000;

    for (int i = 0; i < 9; ++i) {
        if (scratch[i] != 0) {
            continue;
        }
        scratch[i] = aiPlayer;
        const int score = minimaxScore(scratch, 0, false, aiPlayer, humanPlayer, -1000, 1000);
        scratch[i] = 0;
        if (score > bestScore) {
            bestScore = score;
            bestMove = i;
        }
    }
    return bestMove;
}

int TicTacToeEngine::chooseComputerMove(const std::array<int, 9>& board, Difficulty difficulty) {
    QVector<int> emptyCells;
    for (int i = 0; i < 9; ++i) {
        if (board[i] == 0) {
            emptyCells.push_back(i);
        }
    }
    if (emptyCells.isEmpty()) {
        return -1;
    }

    int chosen = -1;
    if (difficulty == Difficulty::Easy) {
        chosen = emptyCells.at(QRandomGenerator::global()->bounded(emptyCells.size()));
    } else if (difficulty == Difficulty::Medium) {
        if (QRandomGenerator::global()->bounded(100) < 60) {
            chosen = computeBestMoveMinimax(board, 2);
        } else {
            chosen = emptyCells.at(QRandomGenerator::global()->bounded(emptyCells.size()));
        }
    } else {
        chosen = computeBestMoveMinimax(board, 2);
    }

    if (chosen < 0 || chosen >= 9 || board[chosen] != 0) {
        chosen = emptyCells.first();
    }
    return chosen;
}

QString TicTacToeEngine::difficultyVariantKey(Difficulty difficulty) {
    switch (difficulty) {
    case Difficulty::Easy:
        return QStringLiteral("easy");
    case Difficulty::Medium:
        return QStringLiteral("medium");
    case Difficulty::Hard:
        return QStringLiteral("hard");
    }
    return QStringLiteral("medium");
}

} // namespace moodboost
