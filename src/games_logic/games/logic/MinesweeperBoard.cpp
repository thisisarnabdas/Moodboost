// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/logic/MinesweeperBoard.h"

#include <QPoint>
#include <QRandomGenerator>
#include <algorithm>
#include <cmath>
#include <queue>
#include <random>

namespace moodboost {

void MinesweeperBoard::reset(int c, int r, int mines) {
    cols = std::max(1, c);
    rows = std::max(1, r);
    totalMines = std::clamp(mines, 0, cols * rows - 1);
    minesPlaced = false;
    exploded = false;
    won = false;
    cells.fill(Cell{}, cols * rows);
}

void MinesweeperBoard::placeMinesSafeFirstClick(int safeX, int safeY) {
    const int totalCells = cols * rows;
    const bool exclude3x3 = (totalCells - totalMines >= 9);

    QVector<int> candidates;
    candidates.reserve(totalCells);

    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            if (exclude3x3) {
                if (std::abs(x - safeX) <= 1 && std::abs(y - safeY) <= 1) {
                    continue;
                }
            } else if (x == safeX && y == safeY) {
                continue;
            }
            candidates.push_back(idx(x, y));
        }
    }

    std::mt19937 rng(QRandomGenerator::global()->generate());
    std::shuffle(candidates.begin(), candidates.end(), rng);

    const int toPlace = std::min<int>(totalMines, candidates.size());
    for (int i = 0; i < toPlace; ++i) {
        cells[candidates[i]].hasMine = true;
    }

    minesPlaced = true;
    recomputeAdjacency();
}

void MinesweeperBoard::recomputeAdjacency() {
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            Cell& c = cells[idx(x, y)];
            if (c.hasMine) {
                c.adjacentMines = 0;
                continue;
            }
            int count = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (dx == 0 && dy == 0) {
                        continue;
                    }
                    const int nx = x + dx;
                    const int ny = y + dy;
                    if (inBounds(nx, ny) && cells[idx(nx, ny)].hasMine) {
                        ++count;
                    }
                }
            }
            c.adjacentMines = count;
        }
    }
}

int MinesweeperBoard::revealIterative(int x, int y) {
    if (!inBounds(x, y) || exploded || won) {
        return 0;
    }

    Cell& start = cells[idx(x, y)];
    if (start.revealed || start.flagged) {
        return 0;
    }

    if (!minesPlaced) {
        placeMinesSafeFirstClick(x, y);
    }

    if (cells[idx(x, y)].hasMine) {
        cells[idx(x, y)].revealed = true;
        exploded = true;
        return -1;
    }

    // Strictly iterative BFS queue flood fill (zero recursion).
    std::queue<QPoint> queue;
    cells[idx(x, y)].revealed = true;
    queue.push(QPoint(x, y));
    int revealedCount = 1;

    while (!queue.empty()) {
        const QPoint cur = queue.front();
        queue.pop();

        if (cells[idx(cur.x(), cur.y())].adjacentMines != 0) {
            continue;
        }

        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) {
                    continue;
                }
                const int nx = cur.x() + dx;
                const int ny = cur.y() + dy;
                if (!inBounds(nx, ny)) {
                    continue;
                }
                Cell& neighbor = cells[idx(nx, ny)];
                if (neighbor.revealed || neighbor.flagged || neighbor.hasMine) {
                    continue;
                }
                neighbor.revealed = true;
                ++revealedCount;
                if (neighbor.adjacentMines == 0) {
                    queue.push(QPoint(nx, ny));
                }
            }
        }
    }

    return revealedCount;
}

void MinesweeperBoard::toggleFlag(int x, int y) {
    if (!inBounds(x, y) || exploded || won) {
        return;
    }
    Cell& c = cells[idx(x, y)];
    if (c.revealed) {
        return;
    }
    c.flagged = !c.flagged;
}

int MinesweeperBoard::flaggedCount() const {
    int count = 0;
    for (const Cell& c : cells) {
        if (c.flagged) {
            ++count;
        }
    }
    return count;
}

bool MinesweeperBoard::checkWinCondition() {
    if (exploded) {
        return false;
    }
    for (const Cell& c : cells) {
        if (!c.hasMine && !c.revealed) {
            return false;
        }
    }
    won = true;
    return true;
}

} // namespace moodboost
