// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPoint>
#include <deque>

namespace moodboost {

class SnakeLogic {
public:
    static constexpr int kCols = 20;
    static constexpr int kRows = 20;

    enum class StepOutcome {
        Moved,   // normal move, snake moved forward
        Ate,     // food eaten, score += 10; check boardFilled/gameOver
        WallHit, // collision with wall, gameOver = true
        SelfHit  // collision with self, gameOver = true
    };

    SnakeLogic();

    void reset();

    /// Advances one tick using nextDir. Updates snake/score/food/gameOver.
    StepOutcome advance();

    /// Places food on a random free cell. Returns false (and marks boardFilled + gameOver) if none.
    bool spawnFood();

    /// Tick interval in milliseconds for the given mood speed multiplier.
    int intervalMs(double speedMultiplier) const;

    std::deque<QPoint> snake;
    QPoint dir{1, 0};
    QPoint nextDir{1, 0};
    QPoint food{10, 10};
    int score = 0;
    bool gameOver = false;
    bool boardFilled = false;
};

} // namespace moodboost
