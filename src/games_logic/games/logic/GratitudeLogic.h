// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Types.h"

#include <QDate>
#include <QString>
#include <QStringList>

namespace moodboost {

class GratitudeLogic {
public:
    /// Loads prompts from :/content/gratitude_prompts.json. Falls back to the three
    /// bundled default prompts (translated with the GratitudeJournalWidget context).
    static QStringList loadPrompts();

    /// Deterministic daily prompt index: dayOfYear % promptCount.
    static int initialPromptIndex(int promptCount, const QDate& date = QDate::currentDate());

    /// Next prompt index, wrapping around.
    static int nextPromptIndex(int currentIndex, int promptCount);

    /// "mm:ss" clock text.
    static QString formatSessionClock(int seconds);

    /// Exact legacy list item summary: "date  ·  prompt\nresponse[\nReflection: ...]".
    static QString formatHistorySummary(const GratitudeEntry& entry);
};

} // namespace moodboost
