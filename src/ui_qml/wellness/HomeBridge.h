// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "core/Types.h"
#include "wellness/SuggestionListModel.h"

#include <QAbstractListModel>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class AchievementRepository;
class AIService;
class AffirmationService;
class ArchiveService;
class MoodRepository;
class SettingsRepository;
class StreakService;
struct ArchiveSearchPage;
} // namespace moodboost

namespace moodboost::qml {

class MainBridge;

/// QML bridge for the Home dashboard (HomePage.qml).
class MOODBOOST_QML_API HomeBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QString displayName READ displayName NOTIFY changed)
    Q_PROPERTY(QString dateText READ dateText NOTIFY changed)
    Q_PROPERTY(bool supportBannerVisible READ supportBannerVisible NOTIFY changed)
    Q_PROPERTY(QVariantList primaryMoods READ primaryMoods CONSTANT)
    Q_PROPERTY(QVariantList secondaryMoods READ secondaryMoods CONSTANT)
    Q_PROPERTY(QVariantList allMoods READ allMoods CONSTANT)
    Q_PROPERTY(QString affirmationText READ affirmationText NOTIFY changed)
    Q_PROPERTY(bool affirmationFromAi READ affirmationFromAi NOTIFY changed)
    Q_PROPERTY(bool affirmationBusy READ affirmationBusy NOTIFY changed)
    Q_PROPERTY(int currentStreak READ currentStreak NOTIFY changed)
    Q_PROPERTY(int longestStreak READ longestStreak NOTIFY changed)
    Q_PROPERTY(int totalEntries READ totalEntries NOTIFY changed)
    Q_PROPERTY(QVariantList milestones READ milestones NOTIFY changed)
    Q_PROPERTY(QVariantMap nextMilestone READ nextMilestone NOTIFY changed)
    Q_PROPERTY(QString suggestionsMoodEmoji READ suggestionsMoodEmoji NOTIFY suggestionsChanged)
    Q_PROPERTY(QString suggestionsMoodLabel READ suggestionsMoodLabel NOTIFY suggestionsChanged)
    Q_PROPERTY(QAbstractListModel* suggestions READ suggestions CONSTANT)
    Q_PROPERTY(QString suggestionsState READ suggestionsState NOTIFY suggestionsChanged)
    Q_PROPERTY(QString suggestionsError READ suggestionsError NOTIFY suggestionsChanged)
    Q_PROPERTY(bool suggestionsBusy READ suggestionsBusy NOTIFY suggestionsChanged)

public:
    explicit HomeBridge(MainBridge* app, QObject* parent = nullptr);

    QString displayName() const { return m_displayName; }
    QString dateText() const { return m_dateText; }
    bool supportBannerVisible() const { return m_supportBannerVisible; }
    QVariantList primaryMoods() const { return m_primaryMoods; }
    QVariantList secondaryMoods() const { return m_secondaryMoods; }
    QVariantList allMoods() const { return m_allMoods; }
    QString affirmationText() const { return m_affirmationText; }
    bool affirmationFromAi() const { return m_affirmationFromAi; }
    bool affirmationBusy() const { return m_affirmationBusy; }
    int currentStreak() const { return m_currentStreak; }
    int longestStreak() const { return m_longestStreak; }
    int totalEntries() const { return m_totalEntries; }
    QVariantList milestones() const { return m_milestones; }
    QVariantMap nextMilestone() const { return m_nextMilestone; }
    QString suggestionsMoodEmoji() const { return m_suggestionsMoodEmoji; }
    QString suggestionsMoodLabel() const { return m_suggestionsMoodLabel; }
    QAbstractListModel* suggestions() { return &m_suggestionModel; }
    QString suggestionsState() const { return m_suggestionsState; }
    QString suggestionsError() const { return m_suggestionsError; }
    bool suggestionsBusy() const { return m_suggestionsInFlight; }

    Q_INVOKABLE void refreshDashboard();
    Q_INVOKABLE void logQuickMood(const QString& key, const QString& note);
    Q_INVOKABLE void dismissSupportBanner();
    Q_INVOKABLE void refreshAffirmation();
    Q_INVOKABLE void refreshSuggestions();
    Q_INVOKABLE void openSuggestion(int index);
    Q_INVOKABLE void clearForLock();

signals:
    void changed();
    void suggestionsChanged();
    void moodSaved();

private:
    void buildMoodLists();
    void ensureConnections();
    void updateSupportBannerVisibility();
    void fetchMoodSuggestionsIfNeeded(const QString& latestMoodKey, bool force);
    void resetSuggestionModel();
    QString latestMoodKey() const;
    void onMoodSuggestionsReady(const moodboost::ArchiveSearchPage& page, const QString& moodKey);
    void onMoodSuggestionsFailed(const QString& errorMessage);
    void onAffirmationReady(const QString& text, bool fromAi);
    void requestAiAffirmation(const QString& latestMoodKey,
                              moodboost::AffirmationService* affirmationService,
                              moodboost::AIService* aiService);

    MainBridge* m_app = nullptr;

    QPointer<moodboost::MoodRepository> m_connectedMoodRepository;
    QPointer<moodboost::SettingsRepository> m_connectedSettingsRepository;
    QPointer<moodboost::AchievementRepository> m_connectedAchievementRepository;
    QPointer<moodboost::ArchiveService> m_connectedArchiveService;
    QPointer<moodboost::AffirmationService> m_connectedAffirmationService;

    QVariantList m_primaryMoods;
    QVariantList m_secondaryMoods;
    QVariantList m_allMoods;

    QString m_displayName;
    QString m_dateText;
    bool m_supportBannerVisible = false;

    QString m_affirmationText;
    bool m_affirmationFromAi = false;
    bool m_affirmationBusy = false;
    bool m_affirmationPending = false;

    int m_currentStreak = 0;
    int m_longestStreak = 0;
    int m_totalEntries = 0;
    QVariantList m_milestones;
    QVariantMap m_nextMilestone;

    QString m_suggestionsMoodEmoji;
    QString m_suggestionsMoodLabel;
    QVector<moodboost::CachedContentItem> m_suggestedItems;
    SuggestionListModel m_suggestionModel;
    QHash<QString, QString> m_thumbnailDataUrls;
    QString m_suggestionsState = QStringLiteral("idle");
    QString m_suggestionsError;
    bool m_suggestionsInFlight = false;
    bool m_hasLoadedSuggestions = false;
    QString m_lastSuggestedMood;

    bool m_cleared = false;
    bool m_inQuickLog = false;
};

} // namespace moodboost::qml
