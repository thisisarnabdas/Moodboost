// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/logic/TetrisEngine.h"

#include <QRandomGenerator>
#include <QVector>
#include <algorithm>

namespace moodboost {

namespace {

// Standard SRS kick tables converted to screen coordinates (+x right, +y down).
QVector<QPoint> srsKickOffsets(int type, int fromRot, int toRot) {
    if (type == 2) { // O piece
        return {QPoint(0, 0)};
    }

    if (type == 1) { // I piece
        if ((fromRot == 0 && toRot == 1) || (fromRot == 3 && toRot == 2)) {
            return {QPoint(0, 0), QPoint(-2, 0), QPoint(1, 0), QPoint(-2, 1), QPoint(1, -2)};
        }
        if ((fromRot == 1 && toRot == 0) || (fromRot == 2 && toRot == 3)) {
            return {QPoint(0, 0), QPoint(2, 0), QPoint(-1, 0), QPoint(2, -1), QPoint(-1, 2)};
        }
        if ((fromRot == 1 && toRot == 2) || (fromRot == 0 && toRot == 3)) {
            return {QPoint(0, 0), QPoint(-1, 0), QPoint(2, 0), QPoint(-1, -2), QPoint(2, 1)};
        }
        if ((fromRot == 2 && toRot == 1) || (fromRot == 3 && toRot == 0)) {
            return {QPoint(0, 0), QPoint(1, 0), QPoint(-2, 0), QPoint(1, 2), QPoint(-2, -1)};
        }
        return {QPoint(0, 0)};
    }

    // J, L, S, T, Z pieces
    if ((fromRot == 0 && toRot == 1) || (fromRot == 2 && toRot == 1)) {
        return {QPoint(0, 0), QPoint(-1, 0), QPoint(-1, -1), QPoint(0, 2), QPoint(-1, 2)};
    }
    if ((fromRot == 1 && toRot == 0) || (fromRot == 1 && toRot == 2)) {
        return {QPoint(0, 0), QPoint(1, 0), QPoint(1, 1), QPoint(0, -2), QPoint(1, -2)};
    }
    if ((fromRot == 2 && toRot == 3) || (fromRot == 0 && toRot == 3)) {
        return {QPoint(0, 0), QPoint(1, 0), QPoint(1, -1), QPoint(0, 2), QPoint(1, 2)};
    }
    if ((fromRot == 3 && toRot == 2) || (fromRot == 3 && toRot == 0)) {
        return {QPoint(0, 0), QPoint(-1, 0), QPoint(-1, 1), QPoint(0, -2), QPoint(-1, -2)};
    }
    return {QPoint(0, 0)};
}

} // namespace

void TetrisEngine::reset() {
    for (auto& row : board) {
        row.fill(0);
    }
    score = 0;
    linesCleared = 0;
    level = 1;
    gameOver = false;
    activeType = 1 + QRandomGenerator::global()->bounded(7);
    nextType = 1 + QRandomGenerator::global()->bounded(7);
    rotation = 0;
    pos = QPoint(3, 0);
}

std::array<QPoint, 4> TetrisEngine::shapeBlocks(int type, int rot) {
    const int r = ((rot % 4) + 4) % 4;
    switch (type) {
    case 1: { // I
        static constexpr std::array<std::array<QPoint, 4>, 4> kI{{
            {{QPoint(0, 1), QPoint(1, 1), QPoint(2, 1), QPoint(3, 1)}},
            {{QPoint(2, 0), QPoint(2, 1), QPoint(2, 2), QPoint(2, 3)}},
            {{QPoint(0, 2), QPoint(1, 2), QPoint(2, 2), QPoint(3, 2)}},
            {{QPoint(1, 0), QPoint(1, 1), QPoint(1, 2), QPoint(1, 3)}}
        }};
        return kI[r];
    }
    case 2: // O
        return {{QPoint(1, 0), QPoint(2, 0), QPoint(1, 1), QPoint(2, 1)}};
    case 3: { // T
        static constexpr std::array<std::array<QPoint, 4>, 4> kT{{
            {{QPoint(1, 0), QPoint(0, 1), QPoint(1, 1), QPoint(2, 1)}},
            {{QPoint(1, 0), QPoint(1, 1), QPoint(2, 1), QPoint(1, 2)}},
            {{QPoint(0, 1), QPoint(1, 1), QPoint(2, 1), QPoint(1, 2)}},
            {{QPoint(1, 0), QPoint(0, 1), QPoint(1, 1), QPoint(1, 2)}}
        }};
        return kT[r];
    }
    case 4: { // S
        static constexpr std::array<std::array<QPoint, 4>, 4> kS{{
            {{QPoint(1, 0), QPoint(2, 0), QPoint(0, 1), QPoint(1, 1)}},
            {{QPoint(1, 0), QPoint(1, 1), QPoint(2, 1), QPoint(2, 2)}},
            {{QPoint(1, 1), QPoint(2, 1), QPoint(0, 2), QPoint(1, 2)}},
            {{QPoint(0, 0), QPoint(0, 1), QPoint(1, 1), QPoint(1, 2)}}
        }};
        return kS[r];
    }
    case 5: { // Z
        static constexpr std::array<std::array<QPoint, 4>, 4> kZ{{
            {{QPoint(0, 0), QPoint(1, 0), QPoint(1, 1), QPoint(2, 1)}},
            {{QPoint(2, 0), QPoint(1, 1), QPoint(2, 1), QPoint(1, 2)}},
            {{QPoint(0, 1), QPoint(1, 1), QPoint(1, 2), QPoint(2, 2)}},
            {{QPoint(1, 0), QPoint(0, 1), QPoint(1, 1), QPoint(0, 2)}}
        }};
        return kZ[r];
    }
    case 6: { // J
        static constexpr std::array<std::array<QPoint, 4>, 4> kJ{{
            {{QPoint(0, 0), QPoint(0, 1), QPoint(1, 1), QPoint(2, 1)}},
            {{QPoint(1, 0), QPoint(2, 0), QPoint(1, 1), QPoint(1, 2)}},
            {{QPoint(0, 1), QPoint(1, 1), QPoint(2, 1), QPoint(2, 2)}},
            {{QPoint(1, 0), QPoint(1, 1), QPoint(0, 2), QPoint(1, 2)}}
        }};
        return kJ[r];
    }
    case 7:
    default: { // L
        static constexpr std::array<std::array<QPoint, 4>, 4> kL{{
            {{QPoint(2, 0), QPoint(0, 1), QPoint(1, 1), QPoint(2, 1)}},
            {{QPoint(1, 0), QPoint(1, 1), QPoint(1, 2), QPoint(2, 2)}},
            {{QPoint(0, 1), QPoint(1, 1), QPoint(2, 1), QPoint(0, 2)}},
            {{QPoint(0, 0), QPoint(1, 0), QPoint(1, 1), QPoint(1, 2)}}
        }};
        return kL[r];
    }
    }
}

bool TetrisEngine::collides(int type, int rot, QPoint testPos) const {
    const auto blocks = shapeBlocks(type, rot);
    for (const QPoint& b : blocks) {
        const int gx = testPos.x() + b.x();
        const int gy = testPos.y() + b.y();
        if (gx < 0 || gx >= kCols || gy < 0 || gy >= kRows) {
            return true;
        }
        if (board[gy][gx] != 0) {
            return true;
        }
    }
    return false;
}

bool TetrisEngine::tryRotateSRS(int dir) {
    if (gameOver) {
        return false;
    }
    const int step = (dir >= 0) ? 1 : 3;
    const int nextRot = (rotation + step) % 4;
    const QVector<QPoint> kicks = srsKickOffsets(activeType, rotation, nextRot);
    for (const QPoint& kick : kicks) {
        const QPoint candidate = pos + kick;
        if (!collides(activeType, nextRot, candidate)) {
            pos = candidate;
            rotation = nextRot;
            return true;
        }
    }
    return false;
}

bool TetrisEngine::tryMove(int dx, int dy) {
    if (gameOver) {
        return false;
    }
    const QPoint candidate = pos + QPoint(dx, dy);
    if (!collides(activeType, rotation, candidate)) {
        pos = candidate;
        return true;
    }
    return false;
}

int TetrisEngine::lockAndClearLines() {
    const auto blocks = shapeBlocks(activeType, rotation);
    for (const QPoint& b : blocks) {
        const int gx = pos.x() + b.x();
        const int gy = pos.y() + b.y();
        if (gx >= 0 && gx < kCols && gy >= 0 && gy < kRows) {
            board[gy][gx] = activeType;
        }
    }

    int cleared = 0;
    int writeRow = kRows - 1;
    for (int r = kRows - 1; r >= 0; --r) {
        bool full = true;
        for (int c = 0; c < kCols; ++c) {
            if (board[r][c] == 0) {
                full = false;
                break;
            }
        }
        if (full) {
            ++cleared;
        } else {
            if (writeRow != r) {
                board[writeRow] = board[r];
            }
            --writeRow;
        }
    }
    while (writeRow >= 0) {
        board[writeRow].fill(0);
        --writeRow;
    }

    if (cleared > 0) {
        static constexpr int kLinePoints[5] = {0, 100, 300, 500, 800};
        score += kLinePoints[std::min(cleared, 4)] * level;
        linesCleared += cleared;
        level = 1 + (linesCleared / 10);
    }

    activeType = nextType;
    nextType = 1 + QRandomGenerator::global()->bounded(7);
    rotation = 0;
    pos = QPoint(3, 0);

    if (collides(activeType, rotation, pos)) {
        gameOver = true;
    }
    return cleared;
}

void TetrisEngine::hardDrop() {
    if (gameOver) {
        return;
    }
    while (tryMove(0, 1)) {
        score += 2;
    }
    lockAndClearLines();
}

} // namespace moodboost
