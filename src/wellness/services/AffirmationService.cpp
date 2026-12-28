// SPDX-License-Identifier: GPL-3.0-or-later
#include "services/AffirmationService.h"

#include "core/Types.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace moodboost {

AffirmationService::AffirmationService(QObject* parent)
    : QObject(parent) {
    loadFromResource();
}

void AffirmationService::loadFromResource() {
    m_byGroup.clear();

    QFile file(QStringLiteral(":/content/affirmations.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray()) {
        return;
    }

    const QJsonArray arr = doc.array();
    for (const QJsonValue& val : arr) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject obj = val.toObject();
        const QString group = obj.value(QStringLiteral("group")).toString().trimmed().toLower();
        const QString text = obj.value(QStringLiteral("text")).toString().trimmed();
        if (!group.isEmpty() && !text.isEmpty()) {
            m_byGroup[group].append(text);
        }
    }
}

QString AffirmationService::groupForMoodKey(const QString& moodKey) {
    const QString key = moodKey.trimmed().toLower();
    if (const auto def = findMoodDefinition(key)) {
        return def->affirmationGroup;
    }
    return QStringLiteral("balance");
}

QString AffirmationService::dailyCuratedAffirmation(const QString& latestMoodKey, const QDate& date) const {
    const QString group = groupForMoodKey(latestMoodKey);
    QStringList list = m_byGroup.value(group);
    if (list.isEmpty()) {
        list = m_byGroup.value(QStringLiteral("balance"));
    }
    if (list.isEmpty() && !m_byGroup.isEmpty()) {
        list = m_byGroup.constBegin().value();
    }
    if (list.isEmpty()) {
        return tr("You are doing the best you can, and that is enough today.");
    }

    const quint64 seed = static_cast<quint64>(qHash(group)) ^ static_cast<quint64>(date.toJulianDay());
    const qsizetype index = static_cast<qsizetype>(seed % static_cast<quint64>(list.size()));
    return list.at(index);
}

QString AffirmationService::refreshCuratedAffirmation(const QString& latestMoodKey) {
    const QString group = groupForMoodKey(latestMoodKey);
    QStringList list = m_byGroup.value(group);
    if (list.isEmpty()) {
        list = m_byGroup.value(QStringLiteral("balance"));
    }
    if (list.isEmpty() && !m_byGroup.isEmpty()) {
        list = m_byGroup.constBegin().value();
    }
    if (list.isEmpty()) {
        return tr("You are doing the best you can, and that is enough today.");
    }

    ++m_refreshCounter;
    const quint64 seed =
        (static_cast<quint64>(qHash(group)) ^ static_cast<quint64>(QDate::currentDate().toJulianDay())) +
        static_cast<quint64>(m_refreshCounter);
    const qsizetype index = static_cast<qsizetype>(seed % static_cast<quint64>(list.size()));
    return list.at(index);
}

int AffirmationService::totalLoadedCount() const {
    int total = 0;
    for (auto it = m_byGroup.cbegin(); it != m_byGroup.cend(); ++it) {
        total += static_cast<int>(it.value().size());
    }
    return total;
}

} // namespace moodboost
