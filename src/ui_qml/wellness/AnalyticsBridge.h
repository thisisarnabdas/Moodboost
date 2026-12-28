// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class MoodRepository;
}

namespace moodboost::qml {

class MainBridge;

/// QML bridge for the Analytics page (AnalyticsPage.qml).
class MOODBOOST_QML_API AnalyticsBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(int currentStreak READ currentStreak NOTIFY analyticsChanged)
    Q_PROPERTY(int longestStreak READ longestStreak NOTIFY analyticsChanged)
    Q_PROPERTY(int totalEntries READ totalEntries NOTIFY analyticsChanged)
    Q_PROPERTY(int daysSinceFirstEntry READ daysSinceFirstEntry NOTIFY analyticsChanged)
    Q_PROPERTY(double averageEntriesPerDay READ averageEntriesPerDay NOTIFY analyticsChanged)
    Q_PROPERTY(QVariantList distribution READ distribution NOTIFY analyticsChanged)
    Q_PROPERTY(QVariantList trend READ trend NOTIFY analyticsChanged)
    Q_PROPERTY(QVariantList recentEntries READ recentEntries NOTIFY analyticsChanged)

public:
    explicit AnalyticsBridge(MainBridge* app, QObject* parent = nullptr);

    int currentStreak() const { return m_currentStreak; }
    int longestStreak() const { return m_longestStreak; }
    int totalEntries() const { return m_totalEntries; }
    int daysSinceFirstEntry() const { return m_daysSinceFirstEntry; }
    double averageEntriesPerDay() const { return m_averageEntriesPerDay; }
    QVariantList distribution() const { return m_distribution; }
    QVariantList trend() const { return m_trend; }
    QVariantList recentEntries() const { return m_recentEntries; }

    Q_INVOKABLE void refreshAnalytics();
    Q_INVOKABLE void clearForLock();

signals:
    void analyticsChanged();

private:
    void ensureConnections();
    void clearData();

    MainBridge* m_app = nullptr;
    QPointer<moodboost::MoodRepository> m_connectedMoodRepository;

    int m_currentStreak = 0;
    int m_longestStreak = 0;
    int m_totalEntries = 0;
    int m_daysSinceFirstEntry = 0;
    double m_averageEntriesPerDay = 0.0;
    QVariantList m_distribution;
    QVariantList m_trend;
    QVariantList m_recentEntries;
    bool m_cleared = false;
};

} // namespace moodboost::qml
