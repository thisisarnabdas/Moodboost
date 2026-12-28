// SPDX-License-Identifier: GPL-3.0-or-later
#include "wellness/HomeBridge.h"
#include "core/MainBridge.h"

#include "ai/AIService.h"
#include "repositories/AchievementRepository.h"
#include "repositories/MoodRepository.h"
#include "repositories/SettingsRepository.h"
#include "services/AffirmationService.h"
#include "services/ArchiveService.h"
#include "services/StreakService.h"

#include <QDate>
#include <QLocale>
#include <QSharedPointer>
#include <QTimer>
#include <QVariantMap>
#include <QVector>

namespace moodboost::qml {

namespace {

QVariantMap moodMap(const moodboost::MoodDefinition& def)
{
    QVariantMap map;
    map.insert(QStringLiteral("key"), def.key);
    map.insert(QStringLiteral("label"), def.label);
    map.insert(QStringLiteral("emoji"), def.emoji);
    map.insert(QStringLiteral("valence"), def.valence);
    map.insert(QStringLiteral("primary"), def.primary);
    map.insert(QStringLiteral("display"), def.emoji + QStringLiteral("  ") + def.label);
    return map;
}

// Android HomePage.badgeFor(): mediaType lower-cased, unknown -> Pick.
QString suggestionBadgeForMediaType(const QString& mediaType)
{
    const QString mt = mediaType.trimmed().toLower();
    if (mt == QLatin1String("texts")) {
        return QStringLiteral("📖 Book");
    }
    if (mt == QLatin1String("movies")) {
        return QStringLiteral("🎬 Video");
    }
    if (mt == QLatin1String("audio")) {
        return QStringLiteral("🎧 Audio");
    }
    return QStringLiteral("✨ Pick");
}

QString suggestionIconForMediaType(const QString& mediaType)
{
    if (mediaType == QLatin1String("texts")) {
        return QStringLiteral("qrc:/icons/library.svg");
    }
    if (mediaType == QLatin1String("movies")) {
        return QStringLiteral("qrc:/icons/games.svg");
    }
    return QStringLiteral("qrc:/icons/ui/sound_on.svg");
}

// Android HomePage.thumbEmoji(): mediaType lower-cased, unknown -> sparkles.
QString suggestionThumbEmojiForMediaType(const QString& mediaType)
{
    const QString mt = mediaType.trimmed().toLower();
    if (mt == QLatin1String("texts")) {
        return QStringLiteral("📖");
    }
    if (mt == QLatin1String("movies")) {
        return QStringLiteral("🎬");
    }
    if (mt == QLatin1String("audio")) {
        return QStringLiteral("🎧");
    }
    return QStringLiteral("✨");
}

constexpr int kAiAffirmationTimeoutMs = 10000;

QString stripSurroundingQuotes(QString text)
{
    text = text.trimmed();
    auto isQuoteChar = [](QChar ch) {
        return ch == QLatin1Char('"') || ch == QLatin1Char('\'')
               || ch == QChar(0x201C) || ch == QChar(0x201D)
               || ch == QChar(0x2018) || ch == QChar(0x2019);
    };
    while (text.size() >= 2 && isQuoteChar(text.front()) && isQuoteChar(text.back())) {
        text = text.mid(1, text.size() - 2).trimmed();
    }
    while (!text.isEmpty() && isQuoteChar(text.front())) {
        text.remove(0, 1);
        text = text.trimmed();
    }
    while (!text.isEmpty() && isQuoteChar(text.back())) {
        text.chop(1);
        text = text.trimmed();
    }
    return text;
}

constexpr qint64 kSevenDaysMs = 7LL * 24LL * 3600LL * 1000LL;

} // namespace

HomeBridge::HomeBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
    buildMoodLists();
    ensureConnections();
}

void HomeBridge::buildMoodLists()
{
    for (const moodboost::MoodDefinition& def : moodboost::allMoodDefinitions()) {
        const QVariantMap map = moodMap(def);
        m_allMoods.append(map);
        if (def.primary) {
            m_primaryMoods.append(map);
        } else {
            m_secondaryMoods.append(map);
        }
    }
}

void HomeBridge::ensureConnections()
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
                if (m_cleared || m_inQuickLog) {
                    return;
                }
                refreshDashboard();
            });
        }
    }

    moodboost::SettingsRepository* settingsRepo = m_app->settingsRepository();
    if (m_connectedSettingsRepository.data() != settingsRepo) {
        if (m_connectedSettingsRepository) {
            QObject::disconnect(m_connectedSettingsRepository.data(), nullptr, this, nullptr);
        }
        m_connectedSettingsRepository = settingsRepo;
        if (settingsRepo) {
            connect(settingsRepo, &moodboost::SettingsRepository::settingChanged, this,
                    [this](const QString& key) {
                        if (m_cleared) {
                            return;
                        }
                        if (key == QStringLiteral("display_name")
                            || key == QStringLiteral("support_banner_dismissed_at")
                            || key == QStringLiteral("support_banner_dismissed_at_ms")
                            || key == QStringLiteral("online_content_enabled")) {
                            refreshDashboard();
                        }
                    });
        }
    }

    moodboost::AchievementRepository* achievementRepo = m_app->achievementRepository();
    if (m_connectedAchievementRepository.data() != achievementRepo) {
        if (m_connectedAchievementRepository) {
            QObject::disconnect(m_connectedAchievementRepository.data(), nullptr, this, nullptr);
        }
        m_connectedAchievementRepository = achievementRepo;
        if (achievementRepo) {
            connect(achievementRepo, &moodboost::AchievementRepository::achievementUnlocked, this,
                    [this](const QString&) {
                        if (m_cleared || m_inQuickLog) {
                            return;
                        }
                        refreshDashboard();
                    });
        }
    }

    moodboost::ArchiveService* archiveService = m_app->archiveService();
    if (m_connectedArchiveService.data() != archiveService) {
        if (m_connectedArchiveService) {
            QObject::disconnect(m_connectedArchiveService.data(), nullptr, this, nullptr);
        }
        m_connectedArchiveService = archiveService;
        if (archiveService) {
            connect(archiveService, &moodboost::ArchiveService::moodSuggestionsReady, this,
                    [this](const moodboost::ArchiveSearchPage& page, const QString& moodKey) {
                        onMoodSuggestionsReady(page, moodKey);
                    });
            connect(archiveService, &moodboost::ArchiveService::moodSuggestionsFailed, this,
                    [this](const QString& errorMessage) { onMoodSuggestionsFailed(errorMessage); });
            connect(archiveService, &moodboost::ArchiveService::thumbnailReady, this,
                    [this](const QString& identifier, const QString& dataUrl) {
                        if (m_cleared) {
                            return;
                        }
                        if (!dataUrl.isEmpty()) {
                            m_thumbnailDataUrls.insert(identifier, dataUrl);
                        }
                        // In-place row update: delegates are not rebuilt and no
                        // other Home binding re-evaluates (scroll stays smooth
                        // while thumbnails stream in on first load).
                        m_suggestionModel.setThumbnail(identifier, dataUrl);
                    });
        }
    }

}

QString HomeBridge::latestMoodKey() const
{
    if (!m_app) {
        return {};
    }
    if (auto* repo = m_app->moodRepository()) {
        if (const auto latest = repo->latest()) {
            return latest->moodKey;
        }
    }
    return {};
}

void HomeBridge::refreshDashboard()
{
    if (!m_app) {
        return;
    }
    // Before unlock both repositories are null; keep the cleared state until the
    // vault is available, then the page / MainBridge refreshes on unlock.
    if (!m_app->moodRepository() && !m_app->settingsRepository()) {
        return;
    }

    m_cleared = false;
    ensureConnections();

    auto* settingsRepo = m_app->settingsRepository();
    auto* moodRepo = m_app->moodRepository();
    auto* streakService = m_app->streakService();
    auto* achievementRepo = m_app->achievementRepository();
    auto* affirmationService = m_app->affirmationService();

    m_displayName = settingsRepo ? settingsRepo->displayName().trimmed() : QString();
    m_dateText = QLocale().toString(QDate::currentDate(), QLocale::LongFormat);

    const QString latestKey = latestMoodKey();

    if (affirmationService && m_affirmationText.isEmpty()) {
        m_affirmationText = affirmationService->dailyCuratedAffirmation(latestKey, QDate::currentDate());
        m_affirmationFromAi = false;
    }

    if (moodRepo && streakService) {
        // Light columns only: fetchAll() would load every note/reflection.
        const moodboost::StreakMetrics metrics = moodboost::StreakService::calculateMetrics(
            moodRepo->distinctLoggedLocalDatesAsc(), moodRepo->totalCount(),
            QDate::currentDate());
        m_currentStreak = metrics.currentStreak;
        m_longestStreak = metrics.longestStreak;
        m_totalEntries = metrics.totalEntries;
    } else {
        m_currentStreak = 0;
        m_longestStreak = 0;
        m_totalEntries = 0;
    }

    m_milestones.clear();
    m_nextMilestone.clear();
    if (achievementRepo) {
        const QVector<moodboost::AchievementRecord> unlocked = achievementRepo->fetchUnlockedDesc();
        const int count = qMin(5, unlocked.size());
        for (int i = 0; i < count; ++i) {
            const moodboost::AchievementDefinition def =
                moodboost::AchievementRepository::definitionFor(unlocked.at(i).achievementId);
            QVariantMap map;
            map.insert(QStringLiteral("id"), def.id);
            map.insert(QStringLiteral("title"), def.title);
            map.insert(QStringLiteral("description"), def.description);
            map.insert(QStringLiteral("emoji"), def.badgeEmoji);
            m_milestones.append(map);
        }
    }

    int nextTarget = 0;
    moodboost::AchievementDefinition nextDef;
    for (const moodboost::AchievementDefinition& def
         : moodboost::AchievementRepository::allDefinitions()) {
        if (!def.id.startsWith(QLatin1String("streak_"))) {
            continue;
        }
        bool ok = false;
        const int target = def.id.mid(7).toInt(&ok);
        if (!ok || target <= m_currentStreak) {
            continue;
        }
        if (nextTarget == 0 || target < nextTarget) {
            nextTarget = target;
            nextDef = def;
        }
    }
    if (nextTarget > 0) {
        QVariantMap next;
        next.insert(QStringLiteral("id"), nextDef.id);
        next.insert(QStringLiteral("title"), nextDef.title);
        next.insert(QStringLiteral("description"), nextDef.description);
        next.insert(QStringLiteral("emoji"), nextDef.badgeEmoji);
        next.insert(QStringLiteral("target"), nextTarget);
        next.insert(QStringLiteral("remaining"), nextTarget - m_currentStreak);
        next.insert(QStringLiteral("progress"),
                    static_cast<double>(m_currentStreak) / static_cast<double>(nextTarget));
        m_nextMilestone = next;
    }

    if (const auto def = moodboost::findMoodDefinition(latestKey)) {
        m_suggestionsMoodEmoji = def->emoji;
        m_suggestionsMoodLabel = def->label;
    } else {
        m_suggestionsMoodEmoji.clear();
        m_suggestionsMoodLabel.clear();
    }

    updateSupportBannerVisibility();
    fetchMoodSuggestionsIfNeeded(latestKey, false);
    emit suggestionsChanged();
    emit changed();
}

void HomeBridge::updateSupportBannerVisibility()
{
    if (!m_app) {
        m_supportBannerVisible = false;
        return;
    }
    auto* moodRepo = m_app->moodRepository();
    auto* settingsRepo = m_app->settingsRepository();
    if (!moodRepo || !settingsRepo) {
        m_supportBannerVisible = false;
        return;
    }

    const bool threeLowDays = moodRepo->hasThreeConsecutiveLowValenceLoggedDays(-1.5);
    const qint64 dismissedAt = settingsRepo->supportBannerDismissedAtMs();
    const bool cooldownElapsed = (dismissedAt <= 0)
                                 || ((moodboost::currentUtcMs() - dismissedAt) >= kSevenDaysMs);
    m_supportBannerVisible = threeLowDays && cooldownElapsed;
}

void HomeBridge::fetchMoodSuggestionsIfNeeded(const QString& latestMoodKey, bool force)
{
    if (!m_app) {
        return;
    }

    auto* settingsRepo = m_app->settingsRepository();
    const bool online = settingsRepo && settingsRepo->onlineContentEnabled();
    if (!online) {
        m_suggestedItems.clear();
        m_suggestionModel.clear();
        m_suggestionsError.clear();
        m_suggestionsInFlight = false;
        m_suggestionsState = QStringLiteral("disabled");
        return;
    }

    auto* archiveService = m_app->archiveService();
    if (!archiveService) {
        return;
    }
    if (!force
        && (m_suggestionsInFlight
            || (m_hasLoadedSuggestions && m_lastSuggestedMood == latestMoodKey))) {
        return;
    }

    m_suggestionsInFlight = true;
    m_suggestionsError.clear();
    m_suggestionsState = QStringLiteral("loading");
    emit suggestionsChanged();
    archiveService->fetchMoodSuggestions(latestMoodKey, 8);
}

void HomeBridge::resetSuggestionModel()
{
    QVector<SuggestionRow> rows;
    rows.reserve(m_suggestedItems.size());
    for (const moodboost::CachedContentItem& item : m_suggestedItems) {
        SuggestionRow row;
        row.identifier = item.identifier;
        row.title = item.title;
        row.description = item.description;
        row.mediaType = item.mediaType;
        row.mediaUrl = item.mediaUrl;
        row.category = item.category;
        row.badge = suggestionBadgeForMediaType(item.mediaType);
        row.iconSource = suggestionIconForMediaType(item.mediaType);
        row.thumbEmoji = suggestionThumbEmojiForMediaType(item.mediaType);
        // ArchiveService fetches the thumbnail into in-memory cache only and
        // hands over a data URL; empty until ready so the emoji fallback
        // shows. Rows are created once; thumbnails update in place.
        row.thumbnail = m_thumbnailDataUrls.value(item.identifier);
        rows.append(row);
    }
    m_suggestionModel.setRows(std::move(rows));
}

void HomeBridge::logQuickMood(const QString& key, const QString& note)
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

    const auto def = moodboost::findMoodDefinition(key);
    if (!def) {
        return;
    }

    moodboost::MoodEntry entry;
    entry.moodKey = key;
    entry.valence = def->valence;
    entry.note = note.trimmed();
    entry.createdAt = moodboost::currentUtcMs();
    entry.tzOffsetMin = moodboost::currentTzOffsetMinutes();

    m_inQuickLog = true;
    const qint64 id = moodRepo->insert(entry);
    if (id <= 0) {
        m_inQuickLog = false;
        return;
    }
    auto* streakService = m_app->streakService();
    auto* achievementRepo = m_app->achievementRepository();
    if (streakService && achievementRepo) {
        streakService->evaluateAndAwardMilestones(*moodRepo, *achievementRepo);
    }
    m_inQuickLog = false;

    // Force-refresh suggestions immediately for the newly logged mood.
    m_hasLoadedSuggestions = false;
    refreshDashboard();
    emit moodSaved();
}

void HomeBridge::refreshAffirmation()
{
    if (!m_app) {
        return;
    }
    ensureConnections();
    auto* affirmationService = m_app->affirmationService();
    if (!affirmationService) {
        return;
    }

    const QString latestKey = latestMoodKey();
    auto* settingsRepo = m_app->settingsRepository();
    auto* aiService = m_app->aiService();
    const bool preferAi = settingsRepo && settingsRepo->aiEnabled() && aiService
                          && aiService->isModelReadyOnDisk();
    if (preferAi) {
        m_affirmationPending = true;
        m_affirmationBusy = true;
        emit changed();
        requestAiAffirmation(latestKey, affirmationService, aiService);
    } else {
        m_affirmationPending = false;
        m_affirmationBusy = false;
        m_affirmationFromAi = false;
        m_affirmationText = affirmationService->refreshCuratedAffirmation(latestKey);
        emit changed();
    }
}

void HomeBridge::requestAiAffirmation(const QString& latestMoodKey,
                                    moodboost::AffirmationService* affirmationService,
                                    moodboost::AIService* aiService)
{
    if (!affirmationService || !aiService) {
        onAffirmationReady(affirmationService ? affirmationService->dailyCuratedAffirmation(latestMoodKey)
                                              : QString(), false);
        return;
    }

    QString moodLabel = latestMoodKey.trimmed();
    if (const auto def = moodboost::findMoodDefinition(moodLabel.toLower())) {
        moodLabel = def->label;
    } else if (moodLabel.isEmpty()) {
        moodLabel = QStringLiteral("Neutral");
    }

    const quint64 reqId = aiService->requestAffirmation(moodLabel);
    if (reqId == 0) {
        onAffirmationReady(affirmationService->dailyCuratedAffirmation(latestMoodKey), false);
        return;
    }

    auto completed = QSharedPointer<bool>::create(false);
    auto* timeoutTimer = new QTimer(this);
    timeoutTimer->setSingleShot(true);
    auto conns = QSharedPointer<QVector<QMetaObject::Connection>>::create();
    auto cleanup = [completed, timeoutTimer, conns]() {
        *completed = true;
        for (const QMetaObject::Connection& c : *conns) {
            QObject::disconnect(c);
        }
        conns->clear();
        timeoutTimer->stop();
        timeoutTimer->deleteLater();
    };

    conns->append(connect(aiService, &moodboost::AIService::affirmationFinished, this,
                          [this, reqId, latestMoodKey, affirmationService, completed, cleanup](
                              quint64 finishedId, const QString& text) {
                              if (finishedId != reqId || *completed) {
                                  return;
                              }
                              cleanup();
                              const QString trimmed = stripSurroundingQuotes(text);
                              if (trimmed.isEmpty()) {
                                  onAffirmationReady(
                                      affirmationService->dailyCuratedAffirmation(latestMoodKey), false);
                              } else {
                                  onAffirmationReady(trimmed, true);
                              }
                          }));

    conns->append(connect(aiService, &moodboost::AIService::requestFailed, this,
                          [this, reqId, latestMoodKey, affirmationService, completed, cleanup](
                              quint64 failedId, const QString&) {
                              if (failedId != reqId || *completed) {
                                  return;
                              }
                              cleanup();
                              onAffirmationReady(
                                  affirmationService->dailyCuratedAffirmation(latestMoodKey), false);
                          }));

    conns->append(connect(timeoutTimer, &QTimer::timeout, this,
                          [this, latestMoodKey, affirmationService, completed, cleanup]() {
                              if (*completed) {
                                  return;
                              }
                              cleanup();
                              onAffirmationReady(
                                  affirmationService->dailyCuratedAffirmation(latestMoodKey), false);
                          }));

    timeoutTimer->start(kAiAffirmationTimeoutMs);
}

void HomeBridge::refreshSuggestions()
{
    if (!m_app) {
        return;
    }
    ensureConnections();
    fetchMoodSuggestionsIfNeeded(latestMoodKey(), true);
    emit suggestionsChanged();
}

void HomeBridge::openSuggestion(int index)
{
    if (!m_app || index < 0 || index >= m_suggestedItems.size()) {
        return;
    }
    const moodboost::CachedContentItem item = m_suggestedItems.at(index);
    m_app->openArchiveSuggestion(item.identifier,
                                 item.title,
                                 item.description,
                                 item.mediaType,
                                 item.mediaUrl,
                                 item.category);
}

void HomeBridge::dismissSupportBanner()
{
    if (m_app) {
        if (auto* settingsRepo = m_app->settingsRepository()) {
            settingsRepo->setSupportBannerDismissedAtMs(moodboost::currentUtcMs());
        }
    }
    updateSupportBannerVisibility();
    emit changed();
}

void HomeBridge::onMoodSuggestionsReady(const moodboost::ArchiveSearchPage& page,
                                        const QString& moodKey)
{
    if (m_cleared) {
        return;
    }
    m_suggestionsInFlight = false;

    auto* settingsRepo = m_app ? m_app->settingsRepository() : nullptr;
    if (!settingsRepo || !settingsRepo->onlineContentEnabled()) {
        return;
    }

    const QString currentMood = latestMoodKey();
    if (moodKey != currentMood) {
        // Stale response for a previous mood; fetch the latest mood instead.
        fetchMoodSuggestionsIfNeeded(currentMood, false);
        emit changed();
        return;
    }

    m_hasLoadedSuggestions = true;
    m_lastSuggestedMood = moodKey;
    m_suggestedItems = page.items;
    if (auto* archiveService = m_app->archiveService()) {
        for (const auto& item : m_suggestedItems) {
            archiveService->requestThumbnail(item.identifier);
        }
    }
    resetSuggestionModel();
    m_suggestionsError.clear();
    m_suggestionsState = m_suggestedItems.isEmpty() ? QStringLiteral("empty")
                                                    : QStringLiteral("ready");
    emit suggestionsChanged();
}

void HomeBridge::onMoodSuggestionsFailed(const QString& errorMessage)
{
    if (m_cleared) {
        return;
    }
    m_suggestionsInFlight = false;
    m_suggestedItems.clear();
    m_suggestionModel.clear();
    m_thumbnailDataUrls.clear();
    m_suggestionsError = errorMessage;
    m_suggestionsState = QStringLiteral("failed");
    emit suggestionsChanged();
}

void HomeBridge::onAffirmationReady(const QString& text, bool fromAi)
{
    if (m_cleared || !m_affirmationPending) {
        return;
    }
    m_affirmationPending = false;
    m_affirmationBusy = false;
    m_affirmationText = text;
    m_affirmationFromAi = fromAi;
    emit changed();
}

void HomeBridge::clearForLock()
{
    m_cleared = true;
    m_inQuickLog = false;
    m_affirmationPending = false;
    m_affirmationBusy = false;
    m_affirmationText.clear();
    m_affirmationFromAi = false;
    m_displayName.clear();
    m_dateText.clear();
    m_supportBannerVisible = false;
    m_currentStreak = 0;
    m_longestStreak = 0;
    m_totalEntries = 0;
    m_milestones.clear();
    m_nextMilestone.clear();
    m_suggestionsMoodEmoji.clear();
    m_suggestionsMoodLabel.clear();
    m_suggestedItems.clear();
    m_suggestionModel.clear();
    m_thumbnailDataUrls.clear();
    m_suggestionsState = QStringLiteral("idle");
    m_suggestionsError.clear();
    m_suggestionsInFlight = false;
    m_hasLoadedSuggestions = false;
    m_lastSuggestedMood.clear();
    emit suggestionsChanged();
    emit changed();
}

} // namespace moodboost::qml
