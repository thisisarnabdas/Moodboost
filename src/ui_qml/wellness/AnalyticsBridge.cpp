// SPDX-License-Identifier: GPL-3.0-or-later
#include "wellness/AnalyticsBridge.h"
#include "core/MainBridge.h"

#include "core/Types.h"
#include "repositories/MoodRepository.h"
#include "services/StreakService.h"

#include <QDate>
#include <QMap>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <algorithm>
#include <limits>

namespace moodboost::qml {

namespace {

struct DistributionSlice {
    QString key;
    QString label;
    QString emoji;
    int count = 0;
};

QVariantList buildDistribution(const QMap<QString, int>& countsByMoodKey)
{
    QVector<DistributionSlice> slices;
    for (auto it = countsByMoodKey.cbegin(); it != countsByMoodKey.cend(); ++it) {
        if (it.value() <= 0) {
            continue;
        }
        DistributionSlice slice;
        slice.key = it.key();
        slice.count = it.value();
        if (const auto def = moodboost::findMoodDefinition(slice.key)) {
            slice.label = def->label;
            slice.emoji = def->emoji;
        } else {
            slice.label = slice.key;
            slice.emoji = QStringLiteral("🙂");
        }
        slices.append(slice);
    }

    std::sort(slices.begin(), slices.end(),
              [](const DistributionSlice& a, const DistributionSlice& b) {
                  if (a.count != b.count) {
                      return a.count > b.count;
                  }
                  return a.label < b.label;
              });

    QVariantList result;
    result.reserve(slices.size());
    for (const DistributionSlice& slice : slices) {
        QVariantMap map;
        map.insert(QStringLiteral("key"), slice.key);
        map.insert(QStringLiteral("label"), slice.label);
        map.insert(QStringLiteral("emoji"), slice.emoji);
        map.insert(QStringLiteral("count"), slice.count);
        result.append(map);
    }
    return result;
}

QVariantList buildTrend(const QVector<moodboost::DailyValencePoint>& points)
{
    int bestIndex = -1;
    double bestValence = -std::numeric_limits<double>::infinity();
    for (int i = 0; i < points.size(); ++i) {
        if (points.at(i).hasEntries && points.at(i).averageValence > bestValence) {
            bestValence = points.at(i).averageValence;
            bestIndex = i;
        }
    }

    QVariantList result;
    result.reserve(points.size());
    for (int i = 0; i < points.size(); ++i) {
        const moodboost::DailyValencePoint& point = points.at(i);
        QVariantMap map;
        map.insert(QStringLiteral("date"),
                   point.date.isValid() ? point.date.toString(Qt::ISODate) : QString());
        map.insert(QStringLiteral("label"),
                   point.date.isValid() ? point.date.toString(QStringLiteral("MMM d")) : QString());
        map.insert(QStringLiteral("tooltipDate"),
                   point.date.isValid() ? point.date.toString(QStringLiteral("ddd, MMM d"))
                                        : QString());
        map.insert(QStringLiteral("average"), point.averageValence);
        map.insert(QStringLiteral("count"), point.entryCount);
        map.insert(QStringLiteral("hasEntries"), point.hasEntries);
        map.insert(QStringLiteral("isBest"), i == bestIndex);
        result.append(map);
    }
    return result;
}

QVariantList buildRecentEntries(const QVector<moodboost::MoodEntry>& entries)
{
    QVariantList result;
    result.reserve(entries.size());
    for (const moodboost::MoodEntry& entry : entries) {
        const auto def = moodboost::findMoodDefinition(entry.moodKey);
        QVariantMap map;
        map.insert(QStringLiteral("id"), entry.id);
        map.insert(QStringLiteral("moodKey"), entry.moodKey);
        map.insert(QStringLiteral("label"), def ? def->label : entry.moodKey);
        map.insert(QStringLiteral("emoji"), def ? def->emoji : QStringLiteral("🙂"));
        map.insert(QStringLiteral("valence"), entry.valence);
        map.insert(QStringLiteral("note"), entry.note);
        map.insert(QStringLiteral("reflection"), entry.reflection);
        map.insert(QStringLiteral("createdAt"), entry.createdAt);
        map.insert(QStringLiteral("dateTimeText"),
                   entry.localDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
        result.append(map);
    }
    return result;
}

} // namespace

AnalyticsBridge::AnalyticsBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
    ensureConnections();
}

void AnalyticsBridge::ensureConnections()
{
    if (!m_app) {
        return;
    }
    moodboost::MoodRepository* moodRepo = m_app->moodRepository();
    if (m_connectedMoodRepository.data() != moodRepo) {
        if (m_connectedMoodRepository) {
            QObject::disconnect(m_connectedMoodRepository.data(), nullptr, this, nullptr);
        }
        m_connectedMoodRepository = moodRepo;
        if (moodRepo) {
            connect(moodRepo, &moodboost::MoodRepository::moodsChanged, this, [this]() {
                if (m_cleared) {
                    return;
                }
                refreshAnalytics();
            });
        }
    }
}

void AnalyticsBridge::clearData()
{
    m_currentStreak = 0;
    m_longestStreak = 0;
    m_totalEntries = 0;
    m_daysSinceFirstEntry = 0;
    m_averageEntriesPerDay = 0.0;
    m_distribution.clear();
    m_trend.clear();
    m_recentEntries.clear();
}

void AnalyticsBridge::refreshAnalytics()
{
    if (!m_app) {
        return;
    }
    auto* moodRepo = m_app->moodRepository();
    if (!moodRepo) {
        return;
    }

    m_cleared = false;
    ensureConnections();

    const QVector<moodboost::MoodEntry> entries = moodRepo->fetchAll();
    const moodboost::StreakMetrics metrics =
        moodboost::StreakService::calculateMetrics(entries, QDate::currentDate());

    m_currentStreak = metrics.currentStreak;
    m_longestStreak = metrics.longestStreak;
    m_totalEntries = metrics.totalEntries;
    m_daysSinceFirstEntry = metrics.daysSinceFirstEntry;
    m_averageEntriesPerDay = metrics.averageEntriesPerDay;
    m_distribution = buildDistribution(moodRepo->distributionByMoodKey());
    m_trend = buildTrend(moodRepo->dailyAverageValence(QDate::currentDate(), 7));
    m_recentEntries = buildRecentEntries(entries);

    emit analyticsChanged();
}

void AnalyticsBridge::clearForLock()
{
    m_cleared = true;
    clearData();
    emit analyticsChanged();
}

} // namespace moodboost::qml
