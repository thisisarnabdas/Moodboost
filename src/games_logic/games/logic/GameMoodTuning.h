// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace moodboost {

struct GameMoodTuning {
    double speedMultiplier = 1.0; // -20% (0.80) for anxious/stressed, +15% (1.15) for bored
    bool calmPalette = false;
};

inline GameMoodTuning computeGameMoodTuning(const QString& latestMoodKey, bool tuningEnabled) {
    GameMoodTuning t;
    if (!tuningEnabled) {
        return t;
    }
    if (latestMoodKey == QStringLiteral("anxious") || latestMoodKey == QStringLiteral("stressed")) {
        t.speedMultiplier = 0.80;
        t.calmPalette = true;
    } else if (latestMoodKey == QStringLiteral("bored")) {
        t.speedMultiplier = 1.15;
    }
    return t;
}

} // namespace moodboost
