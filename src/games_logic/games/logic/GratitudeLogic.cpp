// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/logic/GratitudeLogic.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

namespace moodboost {

QStringList GratitudeLogic::loadPrompts() {
    QStringList prompts;
    QFile f(QStringLiteral(":/content/gratitude_prompts.json"));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isArray()) {
            const QJsonArray arr = doc.array();
            prompts.reserve(arr.size());
            for (const QJsonValue& val : arr) {
                const QString s = val.toString().trimmed();
                if (!s.isEmpty()) {
                    prompts.push_back(s);
                }
            }
        }
    }

    if (prompts.isEmpty()) {
        prompts = {
            QCoreApplication::translate("GratitudeJournalWidget", "What is one small kindness you noticed today?"),
            QCoreApplication::translate("GratitudeJournalWidget", "Name three things in your surroundings that bring you comfort."),
            QCoreApplication::translate("GratitudeJournalWidget", "What is a personal strength you relied on recently?")
        };
    }
    return prompts;
}

int GratitudeLogic::initialPromptIndex(int promptCount, const QDate& date) {
    if (promptCount <= 0) {
        return 0;
    }
    return date.dayOfYear() % promptCount;
}

int GratitudeLogic::nextPromptIndex(int currentIndex, int promptCount) {
    if (promptCount <= 0) {
        return 0;
    }
    return (currentIndex + 1) % promptCount;
}

QString GratitudeLogic::formatSessionClock(int seconds) {
    const int clamped = seconds < 0 ? 0 : seconds;
    return QStringLiteral("%1:%2")
        .arg(clamped / 60, 2, 10, QLatin1Char('0'))
        .arg(clamped % 60, 2, 10, QLatin1Char('0'));
}

QString GratitudeLogic::formatHistorySummary(const GratitudeEntry& e) {
    const QDateTime localDt = utcMsToLocalDateTime(e.createdAt, e.tzOffsetMin);
    QString summary = QStringLiteral("%1  ·  %2\n%3")
                          .arg(localDt.toString(QStringLiteral("yyyy-MM-dd HH:mm")),
                               e.prompt,
                               e.response);
    if (!e.reflection.trimmed().isEmpty()) {
        summary += QStringLiteral("\n") + QCoreApplication::translate("GratitudeJournalWidget", "Reflection: %1")
                                             .arg(e.reflection.trimmed());
    }
    return summary;
}

} // namespace moodboost
