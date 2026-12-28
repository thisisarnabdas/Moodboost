// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/logic/Board2048.h"

#include <QPoint>
#include <QRandomGenerator>
#include <QVector>
#include <algorithm>

namespace moodboost {

bool Board2048::slideAndMergeRowLeft(std::array<int, 4>& row, int& scoreDeltaOut) {
    scoreDeltaOut = 0;

    std::array<int, 4> compacted{};
    int writeIdx = 0;
    for (int v : row) {
        if (v != 0) {
            compacted[writeIdx++] = v;
        }
    }

    std::array<int, 4> result{};
    int outIdx = 0;
    for (int i = 0; i < 4; ++i) {
        if (compacted[i] == 0) {
            break;
        }
        if (i + 1 < 4 && compacted[i] == compacted[i + 1]) {
            const int merged = compacted[i] * 2;
            result[outIdx++] = merged;
            scoreDeltaOut += merged;
            ++i; // Each merged tile merges at most once per move.
        } else {
            result[outIdx++] = compacted[i];
        }
    }

    const bool changed = (result != row);
    row = result;
    return changed;
}

bool Board2048::move(Direction dir) {
    bool moved = false;

    if (dir == Direction::Left || dir == Direction::Right) {
        for (int r = 0; r < 4; ++r) {
            std::array<int, 4> row = grid[r];
            if (dir == Direction::Right) {
                std::reverse(row.begin(), row.end());
            }
            int delta = 0;
            if (slideAndMergeRowLeft(row, delta)) {
                moved = true;
            }
            score += delta;
            if (dir == Direction::Right) {
                std::reverse(row.begin(), row.end());
            }
            grid[r] = row;
        }
    } else {
        for (int c = 0; c < 4; ++c) {
            std::array<int, 4> col{grid[0][c], grid[1][c], grid[2][c], grid[3][c]};
            if (dir == Direction::Down) {
                std::reverse(col.begin(), col.end());
            }
            int delta = 0;
            if (slideAndMergeRowLeft(col, delta)) {
                moved = true;
            }
            score += delta;
            if (dir == Direction::Down) {
                std::reverse(col.begin(), col.end());
            }
            for (int r = 0; r < 4; ++r) {
                grid[r][c] = col[r];
            }
        }
    }

    return moved;
}

bool Board2048::canMove() const {
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (grid[r][c] == 0) {
                return true;
            }
            if (c + 1 < 4 && grid[r][c] == grid[r][c + 1]) {
                return true;
            }
            if (r + 1 < 4 && grid[r][c] == grid[r + 1][c]) {
                return true;
            }
        }
    }
    return false;
}

int Board2048::maxTile() const {
    int best = 0;
    for (const auto& row : grid) {
        for (int v : row) {
            best = std::max(best, v);
        }
    }
    return best;
}

bool Board2048::spawnRandomTile() {
    QVector<QPoint> empties;
    empties.reserve(16);
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (grid[r][c] == 0) {
                empties.push_back(QPoint(c, r));
            }
        }
    }
    if (empties.isEmpty()) {
        return false;
    }
    const QPoint pt = empties.at(QRandomGenerator::global()->bounded(empties.size()));
    grid[pt.y()][pt.x()] = (QRandomGenerator::global()->bounded(10) == 0) ? 4 : 2;
    return true;
}

} // namespace moodboost
