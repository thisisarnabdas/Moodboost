// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/logic/SnakeLogic.h"

#include <QRandomGenerator>
#include <QVector>
#include <algorithm>

namespace moodboost {

SnakeLogic::SnakeLogic() {
    reset();
}

void SnakeLogic::reset() {
    snake.clear();
    snake.push_back(QPoint(10, 10));
    snake.push_back(QPoint(9, 10));
    snake.push_back(QPoint(8, 10));
    dir = QPoint(1, 0);
    nextDir = QPoint(1, 0);
    score = 0;
    gameOver = false;
    boardFilled = false;
    spawnFood();
}

bool SnakeLogic::spawnFood() {
    QVector<QPoint> freeCells;
    freeCells.reserve(kCols * kRows);

    for (int y = 0; y < kRows; ++y) {
        for (int x = 0; x < kCols; ++x) {
            const QPoint pt(x, y);
            bool occupied = false;
            for (const QPoint& seg : snake) {
                if (seg == pt) {
                    occupied = true;
                    break;
                }
            }
            if (!occupied) {
                freeCells.push_back(pt);
            }
        }
    }

    if (freeCells.isEmpty()) {
        // Board completely filled!
        boardFilled = true;
        gameOver = true;
        return false;
    }

    const int pick = QRandomGenerator::global()->bounded(freeCells.size());
    food = freeCells.at(pick);
    return true;
}

SnakeLogic::StepOutcome SnakeLogic::advance() {
    if (gameOver || snake.empty()) {
        return StepOutcome::Moved;
    }

    dir = nextDir;
    const QPoint nextHead = snake.front() + dir;

    if (nextHead.x() < 0 || nextHead.x() >= kCols || nextHead.y() < 0 || nextHead.y() >= kRows) {
        gameOver = true;
        return StepOutcome::WallHit;
    }

    const bool willEat = (nextHead == food);
    // Tail moves away on non-eating ticks, so exclude it from self-collision check.
    const std::size_t checkLimit = willEat ? snake.size() : (snake.size() - 1);
    for (std::size_t i = 0; i < checkLimit; ++i) {
        if (snake[i] == nextHead) {
            gameOver = true;
            return StepOutcome::SelfHit;
        }
    }

    snake.push_front(nextHead);
    if (willEat) {
        score += 10;
        spawnFood(); // may set gameOver/boardFilled when the board is full
        return StepOutcome::Ate;
    }

    snake.pop_back();
    return StepOutcome::Moved;
}

int SnakeLogic::intervalMs(double speedMultiplier) const {
    const int baseMs = std::max(60, 150 - (score / 20) * 5);
    const double mult = (speedMultiplier > 0.1) ? speedMultiplier : 1.0;
    return std::clamp(static_cast<int>(baseMs / mult), 45, 400);
}

} // namespace moodboost
