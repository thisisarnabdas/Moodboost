// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/logic/MemoryMatchLogic.h"

#include <QRandomGenerator>
#include <algorithm>
#include <random>

namespace moodboost {

MemoryMatchLogic::MemoryMatchLogic() {
    reset();
}

void MemoryMatchLogic::reset() {
    symbols = {
        QStringLiteral("🌿"), QStringLiteral("🌿"),
        QStringLiteral("🌸"), QStringLiteral("🌸"),
        QStringLiteral("🌊"), QStringLiteral("🌊"),
        QStringLiteral("☀️"), QStringLiteral("☀️"),
        QStringLiteral("🌙"), QStringLiteral("🌙"),
        QStringLiteral("⭐"), QStringLiteral("⭐"),
        QStringLiteral("🦋"), QStringLiteral("🦋"),
        QStringLiteral("🕊️"), QStringLiteral("🕊️")
    };

    std::mt19937 rng(QRandomGenerator::global()->generate());
    std::shuffle(symbols.begin(), symbols.end(), rng);

    matched.fill(false, kCardCount);
    firstPick = -1;
    secondPick = -1;
    attempts = 0;
    pairsFound = 0;
    locked = false;
}

MemoryMatchLogic::PickResult MemoryMatchLogic::pick(int index) {
    PickResult result;
    if (locked || index < 0 || index >= kCardCount || matched[index] || index == firstPick) {
        return result;
    }

    result.accepted = true;
    if (firstPick == -1) {
        firstPick = index;
        return result;
    }

    secondPick = index;
    ++attempts;

    if (symbols[firstPick] == symbols[secondPick]) {
        matched[firstPick] = true;
        matched[secondPick] = true;
        firstPick = -1;
        secondPick = -1;
        ++pairsFound;
        result.matched = true;
        result.completed = (pairsFound == kPairs);
    } else {
        locked = true;
        result.mismatch = true;
    }
    return result;
}

void MemoryMatchLogic::resolveMismatch(int first, int second) {
    if (!locked || firstPick != first || secondPick != second) {
        return;
    }
    firstPick = -1;
    secondPick = -1;
    locked = false;
}

bool MemoryMatchLogic::isFaceUp(int index) const {
    if (index < 0 || index >= kCardCount) {
        return false;
    }
    return matched[index] || index == firstPick || index == secondPick;
}

} // namespace moodboost
