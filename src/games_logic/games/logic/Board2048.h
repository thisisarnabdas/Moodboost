// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>

namespace moodboost {

struct Board2048 {
    enum class Direction { Left, Right, Up, Down };

    std::array<std::array<int, 4>, 4> grid{};
    int score = 0;

    /// Slides and merges one row of 4 tiles to the left; adds merged values to `scoreDeltaOut`.
    /// Returns true if any tile moved or merged. Exposed for unit tests.
    static bool slideAndMergeRowLeft(std::array<int, 4>& row, int& scoreDeltaOut);

    bool move(Direction dir);
    bool canMove() const;
    int maxTile() const;

    /// Spawns a 2 (90%) or 4 (10%) tile in a random empty cell. Returns false if the board is full.
    bool spawnRandomTile();
};

} // namespace moodboost
