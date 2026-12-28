// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QVector>

namespace moodboost {

class MemoryMatchLogic {
public:
    static constexpr int kCardCount = 16;
    static constexpr int kPairs = 8;

    struct PickResult {
        bool accepted = false;
        bool matched = false;
        bool mismatch = false;
        bool completed = false;
    };

    MemoryMatchLogic();

    void reset();

    /// Reveals `index`. Caller starts the elapsed timer on accepted picks and
    /// resolves mismatches after the 700 ms hide delay via resolveMismatch().
    PickResult pick(int index);

    /// Clears a pending mismatch (after the hide delay), but only if it is still the
    /// same pair so a reset or newer pick is never disturbed.
    void resolveMismatch(int first, int second);

    bool isFaceUp(int index) const;

    QVector<QString> symbols;
    QVector<bool> matched;
    int firstPick = -1;
    int secondPick = -1;
    int attempts = 0;
    int pairsFound = 0;
    bool locked = false;
};

} // namespace moodboost
