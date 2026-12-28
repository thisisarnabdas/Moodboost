// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPoint>
#include <array>

namespace moodboost {

struct TetrisEngine {
    static constexpr int kCols = 10;
    static constexpr int kRows = 20;

    // 0 = empty, 1..7 = I, O, T, S, Z, J, L
    std::array<std::array<int, kCols>, kRows> board{};
    int activeType = 1; // 1..7
    int rotation = 0;   // 0..3
    QPoint pos{3, 0};
    int nextType = 2;
    int score = 0;
    int linesCleared = 0;
    int level = 1;
    bool gameOver = false;

    void reset();
    static std::array<QPoint, 4> shapeBlocks(int type, int rot);
    bool collides(int type, int rot, QPoint testPos) const;

    /// SRS rotation (+1 clockwise, -1 counter-clockwise) with standard wall-kick offset table.
    bool tryRotateSRS(int dir);
    bool tryMove(int dx, int dy);
    int lockAndClearLines();
    void hardDrop();
};

} // namespace moodboost
