// SPDX-License-Identifier: GPL-3.0-or-later
#include "content/LibraryBridge.h"

#include "ai/AIService.h"
#include "models/ContentResultsModel.h"
#include "repositories/ContentRepository.h"
#include "repositories/MoodRepository.h"
#include "repositories/SettingsRepository.h"
#include "services/ArchiveService.h"
#include "services/RecommendationService.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QUrl>

#include <optional>

namespace moodboost::qml {

namespace {

QString trLib(const char* sourceText)
{
    return QCoreApplication::translate("LibraryWidget", sourceText);
}

QString displayTypeForMediaType(const QString& mediaType)
{
    if (mediaType == QLatin1String("movies")) {
        return QStringLiteral("Video");
    }
    if (mediaType == QLatin1String("texts")) {
        return QStringLiteral("Book / Text");
    }
    return QStringLiteral("Audio");
}

UnifiedContentItem cachedToUnified(const CachedContentItem& cached, bool isOfflineStub = false)
{
    UnifiedContentItem item;
    item.isOnline = true;
    item.isSavedOfflineStub = isOfflineStub;
    item.idOrIdentifier = cached.identifier;
    item.title = cached.title;
    item.summaryOrDescription = cached.description;
    item.category = cached.category.isEmpty() ? QStringLiteral("Mindfulness") : cached.category;
    item.mediaType = cached.mediaType.isEmpty() ? QStringLiteral("audio") : cached.mediaType;
    item.type = displayTypeForMediaType(item.mediaType);
    item.resourceOrMediaUrl = cached.mediaUrl;
    item.licenseUrl = cached.licenseUrl;
    item.durationOrReadingSec = cached.runtimeSec.value_or(0);
    item.isFavorite = cached.isFavorite;
    return item;
}

QString formatDurationText(int totalSeconds)
{
    if (totalSeconds <= 0) {
        return {};
    }
    const qint64 total = totalSeconds;
    const qint64 hours = total / 3600;
    const qint64 mins = (total % 3600) / 60;
    const qint64 secs = total % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(mins, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(mins, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

QString archiveDetailsUrl(const QString& identifier)
{
    return QStringLiteral("https://archive.org/details/%1")
        .arg(QString::fromUtf8(QUrl::toPercentEncoding(identifier)));
}

QString thumbEmojiForMediaType(const QString& mediaType)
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

QVariantMap unifiedItemToMap(const UnifiedContentItem& item, const QString& thumbnail = QString())
{
    QVariantMap map;
    map.insert(QStringLiteral("id"), item.idOrIdentifier);
    map.insert(QStringLiteral("title"), item.title);
    map.insert(QStringLiteral("summary"), item.summaryOrDescription);
    map.insert(QStringLiteral("category"), item.category);
    map.insert(QStringLiteral("type"), item.type);
    map.insert(QStringLiteral("mediaType"), item.mediaType);
    map.insert(QStringLiteral("isOnline"), item.isOnline);
    map.insert(QStringLiteral("isSavedOfflineStub"), item.isSavedOfflineStub);
    map.insert(QStringLiteral("isFavorite"), item.isFavorite);
    map.insert(QStringLiteral("durationSec"), item.durationOrReadingSec);
    map.insert(QStringLiteral("durationText"), formatDurationText(item.durationOrReadingSec));
    map.insert(QStringLiteral("mediaUrl"), item.resourceOrMediaUrl);
    map.insert(QStringLiteral("licenseUrl"), item.licenseUrl);
    map.insert(QStringLiteral("archiveUrl"), archiveDetailsUrl(item.idOrIdentifier));
    map.insert(QStringLiteral("thumbnail"), thumbnail);
    map.insert(QStringLiteral("thumbEmoji"), thumbEmojiForMediaType(item.mediaType));
    return map;
}

std::optional<UnifiedContentItem> findItemById(const ContentResultsModel* model, const QString& identifier)
{
    if (!model) {
        return std::nullopt;
    }
    for (int row = 0; row < model->rowCount(); ++row) {
        if (auto item = model->itemAt(row)) {
            if (item->idOrIdentifier == identifier) {
                return item;
            }
        }
    }
    return std::nullopt;
}

} // namespace

LibraryBridge::LibraryBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_resultsModel(new ContentResultsModel(this))
    , m_favoritesModel(new ContentResultsModel(this))
    , m_categoryFilter(QStringLiteral("All"))
    , m_formatFilter(QStringLiteral("All"))
{
}

LibraryBridge::~LibraryBridge() = default;

PlayerBridge* LibraryBridge::player()
{
    return ensurePlayer();
}

PlayerBridge* LibraryBridge::ensurePlayer()
{
    if (!m_player) {
        m_player = new PlayerBridge(m_app, this);
    }
    return m_player;
}

QStringList LibraryBridge::categoryFilters() const
{
    return {
        QStringLiteral("All"),
        QStringLiteral("Stress Relief"),
        QStringLiteral("Anxiety"),
        QStringLiteral("Motivation"),
        QStringLiteral("Mindfulness"),
        QStringLiteral("Quotes & Wisdom")
    };
}

QStringList LibraryBridge::formatFilters() const
{
    return {
        QStringLiteral("All"),
        QStringLiteral("Books & Quotes"),
        QStringLiteral("Songs & Audio"),
        QStringLiteral("Speeches & Talks"),
        QStringLiteral("Videos")
    };
}

bool LibraryBridge::onlineEnabled() const
{
    return computeOnlineEnabled();
}

bool LibraryBridge::canSuggest() const
{
    return computeCanSuggest();
}

QVariantMap LibraryBridge::activeItem() const
{
    return m_hasActiveItem ? buildActiveItemMap() : QVariantMap{};
}

bool LibraryBridge::activeIsText() const
{
    return m_hasActiveItem
           && (m_activeItem.mediaType == QLatin1String("texts")
               || m_activeItem.type == QLatin1String("Book / Text"));
}

QVariantMap LibraryBridge::buildActiveItemMap() const
{
    QVariantMap map = unifiedItemToMap(
        m_activeItem, moodboost::ContentResultsModel::thumbnailDataUrl(m_activeItem.idOrIdentifier));
    map.insert(QStringLiteral("isText"), activeIsText());
    return map;
}

bool LibraryBridge::computeOnlineEnabled() const
{
    return m_settingsRepo && m_settingsRepo->onlineContentEnabled();
}

bool LibraryBridge::computeCanSuggest() const
{
    return computeOnlineEnabled() && m_settingsRepo && m_settingsRepo->aiEnabled()
           && m_aiService && m_aiService->isModelReadyOnDisk();
}

void LibraryBridge::refreshFlags()
{
    emit flagsChanged();
}

void LibraryBridge::attachServices()
{
    if (!m_app) {
        return;
    }

    ContentRepository* content = m_app->contentRepository();
    if (m_contentRepo.data() != content) {
        if (m_contentRepo) {
            disconnect(m_contentRepo, nullptr, this, nullptr);
        }
        m_contentRepo = content;
    }

    MoodRepository* mood = m_app->moodRepository();
    if (m_moodRepo.data() != mood) {
        if (m_moodRepo) {
            disconnect(m_moodRepo, nullptr, this, nullptr);
        }
        m_moodRepo = mood;
    }

    SettingsRepository* settings = m_app->settingsRepository();
    if (m_settingsRepo.data() != settings) {
        if (m_settingsRepo) {
            disconnect(m_settingsRepo, nullptr, this, nullptr);
        }
        m_settingsRepo = settings;
        if (settings) {
            connect(settings, &SettingsRepository::settingChanged,
                    this, &LibraryBridge::onSettingChanged);
        }
    }

    AIService* ai = m_app->aiService();
    if (m_aiService.data() != ai) {
        if (m_aiService) {
            disconnect(m_aiService, nullptr, this, nullptr);
        }
        m_aiService = ai;
        if (ai) {
            connect(ai, &AIService::searchSuggestionsFinished,
                    this, &LibraryBridge::onSearchSuggestionsFinished);
            connect(ai, &AIService::requestFailed,
                    this, &LibraryBridge::onAiRequestFailed);
        }
    }

    ArchiveService* archive = m_app->archiveService();
    if (m_archiveService.data() != archive) {
        if (m_archiveService) {
            disconnect(m_archiveService, nullptr, this, nullptr);
        }
        m_archiveService = archive;
        if (archive) {
            connect(archive, &ArchiveService::searchFinished,
                    this, &LibraryBridge::onSearchFinished);
            connect(archive, &ArchiveService::searchFailed,
                    this, &LibraryBridge::onSearchFailed);
            connect(archive, &ArchiveService::mediaResolved,
                    this, &LibraryBridge::onMediaResolved);
            connect(archive, &ArchiveService::mediaResolveFailed,
                    this, &LibraryBridge::onMediaResolveFailed);
            connect(archive, &ArchiveService::thumbnailReady,
                    this, &LibraryBridge::onThumbnailReady);
            connect(archive, &ArchiveService::textContentReady,
                    this, &LibraryBridge::onTextContentReady);
            connect(archive, &ArchiveService::textContentFailed,
                    this, &LibraryBridge::onTextContentFailed);
        }
    }
}

void LibraryBridge::onSettingChanged(const QString& key)
{
    if (key != QLatin1String("online_content_enabled") && key != QLatin1String("ai_enabled")) {
        return;
    }
    m_hasLoadedInitialSearch = false;
    if (!computeCanSuggest()) {
        clearSuggestions();
    }
    refreshFlags();
    if (m_pageActive && !m_suppressSettingRefresh) {
        refreshLibrary();
    }
}

void LibraryBridge::setStatus(const QString& message)
{
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    emit statusMessageChanged();
}

void LibraryBridge::clearSuggestions()
{
    if (m_suggestionQueries.isEmpty()) {
        return;
    }
    m_suggestionQueries.clear();
    emit suggestionQueriesChanged();
}

void LibraryBridge::resetDetailText()
{
    const bool changed = !m_detailText.isEmpty() || !m_detailTextError.isEmpty()
                         || m_detailTextLoading || !m_detailSourceUrl.isEmpty();
    m_detailText.clear();
    m_detailTextError.clear();
    m_detailTextLoading = false;
    m_detailSourceUrl.clear();
    m_pendingTextIdentifier.clear();
    if (changed) {
        emit detailTextChanged();
    }
}

QString LibraryBridge::thumbnailDataUrlFor(const QString& identifier)
{
    QString thumbnail = m_thumbnailDataUrls.value(identifier);
    if (!thumbnail.isEmpty()) {
        return thumbnail;
    }
    thumbnail = moodboost::ContentResultsModel::thumbnailDataUrl(identifier);
    if (!thumbnail.isEmpty()) {
        m_thumbnailDataUrls.insert(identifier, thumbnail);
    }
    return thumbnail;
}

void LibraryBridge::requestThumbnailsFor(const QVector<UnifiedContentItem>& items)
{
    if (!m_archiveService || items.isEmpty()) {
        return;
    }
    m_requestingThumbnails = true;
    for (const UnifiedContentItem& item : items) {
        m_archiveService->requestThumbnail(item.idOrIdentifier);
    }
    m_requestingThumbnails = false;
}

void LibraryBridge::onThumbnailReady(const QString& identifier)
{
    if (m_requestingThumbnails) {
        return;
    }
    m_thumbnailDataUrls.remove(identifier);
    publishResults();
    publishFavorites();
}

void LibraryBridge::publishResults()
{
    QVariantList next;
    const int rows = m_resultsModel ? m_resultsModel->rowCount() : 0;
    next.reserve(rows);
    for (int row = 0; row < rows; ++row) {
        if (auto item = m_resultsModel->itemAt(row)) {
            next.append(unifiedItemToMap(*item, thumbnailDataUrlFor(item->idOrIdentifier)));
        }
    }
    if (next == m_results) {
        return;
    }
    m_results = next;
    emit resultsChanged();
}

void LibraryBridge::publishFavorites()
{
    QVariantList next;
    const int rows = m_favoritesModel ? m_favoritesModel->rowCount() : 0;
    next.reserve(rows);
    for (int row = 0; row < rows; ++row) {
        if (auto item = m_favoritesModel->itemAt(row)) {
            next.append(unifiedItemToMap(*item, thumbnailDataUrlFor(item->idOrIdentifier)));
        }
    }
    if (next == m_favorites) {
        return;
    }
    m_favorites = next;
    emit favoritesChanged();
}

QString LibraryBridge::currentMediaTypeFilter() const
{
    if (m_formatFilter == QLatin1String("Books & Quotes")) {
        return QStringLiteral("texts");
    }
    if (m_formatFilter == QLatin1String("Songs & Audio")
        || m_formatFilter == QLatin1String("Speeches & Talks")) {
        return QStringLiteral("audio");
    }
    if (m_formatFilter == QLatin1String("Videos")) {
        return QStringLiteral("movies");
    }
    return {};
}

QString LibraryBridge::effectiveSearchTerms(const QString& userQuery,
                                            const QString& category,
                                            const QString& formatFilter) const
{
    QString base = userQuery.trimmed();
    if (base.isEmpty()) {
        if (category == QLatin1String("All")) {
            QString latestMoodKey;
            if (m_moodRepo) {
                if (auto latest = m_moodRepo->latest()) {
                    latestMoodKey = latest->moodKey;
                }
            }
            if (!latestMoodKey.isEmpty() && formatFilter == QLatin1String("All")) {
                base = ArchiveService::queryForMood(latestMoodKey);
            } else {
                base = ArchiveService::fixedQueryForCategory(category);
            }
        } else {
            base = ArchiveService::fixedQueryForCategory(category);
        }
    }

    if (formatFilter == QLatin1String("Speeches & Talks")
        && !base.contains(QStringLiteral("speech"), Qt::CaseInsensitive)
        && !base.contains(QStringLiteral("talk"), Qt::CaseInsensitive)) {
        return userQuery.trimmed().isEmpty()
                   ? QStringLiteral("%1 OR motivational speech OR inspiring talk").arg(base)
                   : QStringLiteral("%1 speech").arg(base);
    }
    if (formatFilter == QLatin1String("Songs & Audio") && userQuery.trimmed().isEmpty()) {
        return QStringLiteral("%1 OR ambient OR relaxing music OR piano").arg(base);
    }
    if (formatFilter == QLatin1String("Books & Quotes") && userQuery.trimmed().isEmpty()) {
        return QStringLiteral("%1 OR quotes OR wisdom OR philosophy").arg(base);
    }
    return base;
}

void LibraryBridge::pageActivated()
{
    m_pageActive = true;
    refreshLibrary();
}

void LibraryBridge::pageDeactivated()
{
    m_pageActive = false;
}

void LibraryBridge::refreshLibrary()
{
    attachServices();
    refreshFlags();

    const bool online = computeOnlineEnabled();
    const bool aiReady = computeCanSuggest();
    if (!online || !aiReady) {
        clearSuggestions();
    }

    refreshFavoritesList();

    if (!online) {
        loadOfflineCachedFallback(
            trLib("Internet Archive is disabled in Settings. Showing previously cached items from your encrypted vault."));
        return;
    }

    if (!m_hasLoadedInitialSearch || m_resultsModel->rowCount() == 0) {
        runOnlineSearch(1);
    }
}

void LibraryBridge::refreshFavoritesList()
{
    if (!m_contentRepo) {
        m_favoritesModel->setItems({});
        publishFavorites();
        return;
    }
    const auto favorites = m_contentRepo->fetchAllCached(true);
    QVector<UnifiedContentItem> items;
    items.reserve(favorites.size());
    for (const auto& cached : favorites) {
        items.append(cachedToUnified(cached, true));
    }
    m_favoritesModel->setItems(items);
    if (computeOnlineEnabled()) {
        requestThumbnailsFor(items);
    }
    publishFavorites();
}

void LibraryBridge::setSearchQuery(const QString& query)
{
    if (m_searchQuery == query) {
        return;
    }
    m_searchQuery = query;
    emit searchQueryChanged();
}

void LibraryBridge::setCategoryFilter(const QString& category)
{
    attachServices();
    if (!categoryFilters().contains(category)) {
        return;
    }
    const bool changed = (m_categoryFilter != category);
    m_categoryFilter = category;
    if (changed) {
        emit filtersChanged();
    }
    onCategoryOrTypeChanged();
}

void LibraryBridge::setFormatFilter(const QString& format)
{
    attachServices();
    if (!formatFilters().contains(format)) {
        return;
    }
    const bool changed = (m_formatFilter != format);
    m_formatFilter = format;
    if (changed) {
        emit filtersChanged();
    }
    onCategoryOrTypeChanged();
}

void LibraryBridge::onCategoryOrTypeChanged()
{
    attachServices();
    const bool online = computeOnlineEnabled();
    if (online && m_archiveService) {
        runOnlineSearch(1);
    } else {
        loadOfflineCachedFallback(
            trLib("Internet Archive is disabled in Settings. Showing cached items from your encrypted vault."));
    }
}

void LibraryBridge::submitSearch()
{
    attachServices();
    const bool online = computeOnlineEnabled();
    if (online && m_archiveService) {
        runOnlineSearch(1);
    } else {
        loadOfflineCachedFallback(
            trLib("Internet Archive is disabled in Settings. Showing matching cached items."));
    }
}

void LibraryBridge::nextPage()
{
    attachServices();
    const bool online = computeOnlineEnabled();
    if (!online || !m_archiveService) {
        return;
    }
    runOnlineSearch(m_onlinePage + 1);
}

void LibraryBridge::runOnlineSearch(int page)
{
    attachServices();
    const bool online = computeOnlineEnabled();
    if (!online || !m_archiveService) {
        loadOfflineCachedFallback(
            trLib("Internet Archive is disabled in Settings. Showing cached vault items."));
        return;
    }

    const QString category = m_categoryFilter;
    const QString format = m_formatFilter;
    const QString mediaFilter = currentMediaTypeFilter();
    const QString query = m_searchQuery.trimmed();
    const QString terms = effectiveSearchTerms(query, category, format);

    m_onlinePage = qMax(1, page);
    m_lastOnlineTerms = terms;
    m_lastOnlineCategory = category;
    m_lastOnlineMediaFilter = mediaFilter;

    setStatus(trLib("Loading %1 from archive.org (page %2)…")
                  .arg(format == QLatin1String("All") ? trLib("books, audio & video") : format)
                  .arg(m_onlinePage));
    m_archiveService->search(terms, category, m_onlinePage, mediaFilter);
}

void LibraryBridge::loadOfflineCachedFallback(const QString& reasonBanner)
{
    if (!reasonBanner.isEmpty()) {
        setStatus(reasonBanner);
    }
    if (!m_contentRepo) {
        m_resultsModel->setItems({});
        publishResults();
        return;
    }

    QString typeFilter = QStringLiteral("All");
    if (m_formatFilter == QLatin1String("Books & Quotes")) {
        typeFilter = QStringLiteral("Book / Text");
    } else if (m_formatFilter == QLatin1String("Songs & Audio")
               || m_formatFilter == QLatin1String("Speeches & Talks")) {
        typeFilter = QStringLiteral("Audio");
    } else if (m_formatFilter == QLatin1String("Videos")) {
        typeFilter = QStringLiteral("Video");
    }

    const QVector<UnifiedContentItem> items =
        RecommendationService::buildCachedFeed(*m_contentRepo, m_categoryFilter, typeFilter, m_searchQuery.trimmed());
    m_resultsModel->setItems(items);
    if (computeOnlineEnabled()) {
        requestThumbnailsFor(items);
    }
    publishResults();
}

void LibraryBridge::enableOnlineContent()
{
    attachServices();
    if (!m_settingsRepo) {
        return;
    }
    if (!m_settingsRepo->onlineContentEnabled()) {
        m_suppressSettingRefresh = true;
        m_settingsRepo->setOnlineContentEnabled(true);
        m_suppressSettingRefresh = false;
    }
    m_hasLoadedInitialSearch = false;
    refreshFlags();
    refreshLibrary();
}

void LibraryBridge::filterToAudio()
{
    attachServices();
    const QString audioFormat = QStringLiteral("Songs & Audio");
    if (m_formatFilter != audioFormat) {
        m_formatFilter = audioFormat;
        emit filtersChanged();
    }
    onCategoryOrTypeChanged();
}

void LibraryBridge::suggestSearches()
{
    attachServices();
    refreshFlags();
    if (m_suggestBusy || !m_aiService || !computeCanSuggest()) {
        return;
    }

    const QString category = (m_categoryFilter == QLatin1String("All"))
                                 ? QStringLiteral("Mindfulness")
                                 : m_categoryFilter;
    m_suggestBusy = true;
    emit suggestBusyChanged();
    m_pendingSuggestReqId = m_aiService->requestSearchSuggestions(category);
    if (m_pendingSuggestReqId == 0) {
        m_suggestBusy = false;
        emit suggestBusyChanged();
    }
}

void LibraryBridge::onSearchSuggestionsFinished(quint64 requestId, const QStringList& queries)
{
    if (requestId != m_pendingSuggestReqId) {
        return;
    }
    m_pendingSuggestReqId = 0;
    if (m_suggestBusy) {
        m_suggestBusy = false;
        emit suggestBusyChanged();
    }
    clearSuggestions();
    if (queries.isEmpty()) {
        return;
    }
    m_suggestionQueries = queries;
    emit suggestionQueriesChanged();
}

void LibraryBridge::onAiRequestFailed(quint64 requestId, const QString& errorMessage)
{
    if (requestId != m_pendingSuggestReqId) {
        return;
    }
    m_pendingSuggestReqId = 0;
    if (m_suggestBusy) {
        m_suggestBusy = false;
        emit suggestBusyChanged();
    }
    setStatus(trLib("Could not suggest searches: %1").arg(errorMessage));
}

void LibraryBridge::onSearchFinished(const ArchiveSearchPage& page, const QString& categoryTag)
{
    m_hasLoadedInitialSearch = true;

    QVector<UnifiedContentItem> items;
    items.reserve(page.items.size());
    QVector<CachedContentItem> toCache;
    toCache.reserve(page.items.size());
    for (const auto& raw : page.items) {
        CachedContentItem item = raw;
        item.mediaType = ContentRepository::normalizeMediaType(item.mediaType);
        if (item.category.isEmpty() && categoryTag != QLatin1String("All")) {
            item.category = categoryTag;
        }
        if (m_contentRepo) {
            item.isFavorite = m_contentRepo->isFavorite(item.identifier);
        }
        toCache.append(item);
        items.append(cachedToUnified(item, false));
    }
    if (m_contentRepo && !toCache.isEmpty()) {
        m_contentRepo->upsertCachedBatch(toCache);
    }
    m_resultsModel->setItems(items);
    requestThumbnailsFor(items);
    publishResults();

    setStatus(items.isEmpty()
                  ? trLib("No archive.org items matched your search (%1 total found). Try broader terms.")
                        .arg(page.numFound)
                  : trLib("Showing %1 items from archive.org (page %2 of %3 total matches). Click any book, speech, song, or video to open.")
                        .arg(items.size())
                        .arg(m_onlinePage)
                        .arg(page.numFound));
}

void LibraryBridge::onSearchFailed(const QString& errorMessage)
{
    loadOfflineCachedFallback(
        trLib("Could not reach archive.org (%1). Showing previously cached items from your encrypted vault.")
            .arg(errorMessage));
}

void LibraryBridge::openResultItem(const QString& identifier)
{
    attachServices();
    if (auto item = findItemById(m_resultsModel, identifier)) {
        openOnlineItem(*item);
        return;
    }
    if (auto item = findItemById(m_favoritesModel, identifier)) {
        openOnlineItem(*item);
        return;
    }
    if (m_contentRepo) {
        if (auto cached = m_contentRepo->findCached(identifier)) {
            openOnlineItem(cachedToUnified(*cached, false));
        }
    }
}

void LibraryBridge::openFavoriteItem(const QString& identifier)
{
    attachServices();
    if (auto item = findItemById(m_favoritesModel, identifier)) {
        openOnlineItem(*item);
        return;
    }
    if (auto item = findItemById(m_resultsModel, identifier)) {
        openOnlineItem(*item);
        return;
    }
    if (m_contentRepo) {
        if (auto cached = m_contentRepo->findCached(identifier)) {
            openOnlineItem(cachedToUnified(*cached, true));
        }
    }
}

void LibraryBridge::openOnlineItem(const UnifiedContentItem& item)
{
    attachServices();

    m_activeItem = item;
    if (m_contentRepo) {
        m_activeItem.isFavorite = m_contentRepo->isFavorite(m_activeItem.idOrIdentifier);
    }
    m_hasActiveItem = true;
    emit activeItemChanged();

    if (!m_detailOpen) {
        m_detailOpen = true;
        emit detailOpenChanged();
    }

    if (m_contentRepo) {
        m_contentRepo->recordView(QStringLiteral("ia"), m_activeItem.idOrIdentifier);
    }

    resetDetailText();

    const bool online = computeOnlineEnabled();
    const bool isTextItem = activeIsText();

    if (isTextItem) {
        m_pendingPlayIdentifier.clear();
        m_pendingPlayTitle.clear();
        if (m_player) {
            m_player->stopAndClear();
        }

        if (!online) {
            setStatus(trLib("Internet Archive is disabled in Settings. Enable it to read books and quotes."));
            return;
        }

        setStatus(trLib("Fetching text excerpt from archive.org…"));
        m_pendingTextIdentifier = m_activeItem.idOrIdentifier;
        m_detailTextLoading = true;
        emit detailTextChanged();
        if (m_archiveService) {
            m_archiveService->fetchReadableText(m_activeItem.idOrIdentifier);
        }
        return;
    }

    // Audio / speech / video item.
    m_pendingTextIdentifier.clear();
    if (!online) {
        setStatus(trLib("Internet Archive is disabled in Settings. Enable it to stream audio and video."));
        return;
    }

    if (m_archiveService) {
        m_pendingPlayIdentifier = m_activeItem.idOrIdentifier;
        m_pendingPlayTitle = m_activeItem.title;
        setStatus(trLib("Resolving media stream from archive.org…"));
        m_archiveService->resolveMediaUrl(m_activeItem.idOrIdentifier, m_activeItem.mediaType);
    } else if (!m_activeItem.resourceOrMediaUrl.isEmpty()) {
        const QUrl cachedUrl(m_activeItem.resourceOrMediaUrl);
        if (cachedUrl.isValid() && cachedUrl.scheme() == QLatin1String("https")) {
            ensurePlayer()->playStream(cachedUrl, m_activeItem.title,
                                       m_activeItem.mediaType == QLatin1String("movies"));
        }
    }
}

void LibraryBridge::openArchiveSuggestion(const QString& identifier,
                                          const QString& title,
                                          const QString& description,
                                          const QString& mediaType,
                                          const QString& mediaUrl,
                                          const QString& category)
{
    attachServices();

    CachedContentItem item;
    item.identifier = identifier.trimmed();
    if (item.identifier.isEmpty()) {
        return;
    }
    item.title = title;
    item.description = description;
    item.mediaType = ContentRepository::normalizeMediaType(mediaType);
    item.mediaUrl = mediaUrl;
    item.category = category;

    if (m_contentRepo) {
        if (auto existing = m_contentRepo->findCached(item.identifier)) {
            if (item.title.isEmpty()) {
                item.title = existing->title;
            }
            if (item.description.isEmpty()) {
                item.description = existing->description;
            }
            if (item.mediaUrl.isEmpty()) {
                item.mediaUrl = existing->mediaUrl;
            }
            if (item.category.isEmpty()) {
                item.category = existing->category;
            }
            item.runtimeSec = existing->runtimeSec;
            item.licenseUrl = existing->licenseUrl;
        }
        item.isFavorite = m_contentRepo->isFavorite(item.identifier);
        m_contentRepo->upsertCachedContent(item);
    }

    openOnlineItem(cachedToUnified(item, false));
}

void LibraryBridge::onMediaResolved(const ArchiveResolvedMedia& resolved)
{
    if (resolved.identifier != m_pendingPlayIdentifier) {
        return;
    }

    bool isVideo = m_hasActiveItem && m_activeItem.idOrIdentifier == resolved.identifier
                   && m_activeItem.mediaType == QLatin1String("movies");

    if (m_contentRepo) {
        if (auto existing = m_contentRepo->findCached(resolved.identifier)) {
            CachedContentItem updated = *existing;
            updated.mediaUrl = resolved.downloadUrl.toString();
            m_contentRepo->upsertCachedContent(updated);
            isVideo = (updated.mediaType == QLatin1String("movies"));
        }
    }

    if (m_hasActiveItem && m_activeItem.idOrIdentifier == resolved.identifier) {
        m_activeItem.resourceOrMediaUrl = resolved.downloadUrl.toString();
        emit activeItemChanged();
    }

    const QString playTitle = m_pendingPlayTitle;
    m_pendingPlayIdentifier.clear();
    m_pendingPlayTitle.clear();
    setStatus(QString());
    ensurePlayer()->playStream(resolved.downloadUrl, playTitle, isVideo);
}

void LibraryBridge::onMediaResolveFailed(const QString& identifier, const QString& errorMessage)
{
    if (identifier != m_pendingPlayIdentifier) {
        return;
    }
    m_pendingPlayIdentifier.clear();
    m_pendingPlayTitle.clear();
    setStatus(trLib("Unable to resolve playable stream: %1").arg(errorMessage));
}

void LibraryBridge::onTextContentReady(const QString& identifier, const QString& excerptText, const QUrl& sourceUrl)
{
    if (identifier != m_pendingTextIdentifier) {
        return;
    }
    if (!m_hasActiveItem || m_activeItem.idOrIdentifier != identifier) {
        return;
    }
    m_pendingTextIdentifier.clear();
    setStatus(QString());
    m_detailText = excerptText;
    m_detailTextError.clear();
    m_detailTextLoading = false;
    m_detailSourceUrl = sourceUrl.toString();
    emit detailTextChanged();
}

void LibraryBridge::onTextContentFailed(const QString& identifier, const QString& errorMessage)
{
    if (identifier != m_pendingTextIdentifier) {
        return;
    }
    m_pendingTextIdentifier.clear();
    const QString message =
        trLib("No plain-text excerpt available for this book (%1). Use the Internet Archive link to read it in your browser.")
            .arg(errorMessage);
    setStatus(message);
    m_detailTextLoading = false;
    m_detailTextError = message;
    m_detailText.clear();
    m_detailSourceUrl.clear();
    emit detailTextChanged();
}

void LibraryBridge::retryReadableText()
{
    attachServices();
    if (!m_hasActiveItem || !activeIsText() || !computeOnlineEnabled() || !m_archiveService) {
        return;
    }
    m_pendingTextIdentifier = m_activeItem.idOrIdentifier;
    m_detailText.clear();
    m_detailTextError.clear();
    m_detailSourceUrl.clear();
    m_detailTextLoading = true;
    emit detailTextChanged();
    setStatus(trLib("Fetching text excerpt from archive.org…"));
    m_archiveService->fetchReadableText(m_activeItem.idOrIdentifier);
}

void LibraryBridge::toggleFavorite(const QString& identifier)
{
    attachServices();
    if (!m_contentRepo || identifier.isEmpty()) {
        return;
    }

    UnifiedContentItem item;
    bool found = false;
    if (auto inResults = findItemById(m_resultsModel, identifier)) {
        item = *inResults;
        found = true;
    } else if (auto inFavorites = findItemById(m_favoritesModel, identifier)) {
        item = *inFavorites;
        found = true;
    } else if (m_hasActiveItem && m_activeItem.idOrIdentifier == identifier) {
        item = m_activeItem;
        found = true;
    } else if (auto cached = m_contentRepo->findCached(identifier)) {
        item = cachedToUnified(*cached, false);
        found = true;
    }
    if (!found) {
        return;
    }

    const bool newFavorite = !m_contentRepo->isFavorite(identifier);
    if (!m_contentRepo->findCached(identifier).has_value()) {
        CachedContentItem cached;
        cached.identifier = identifier;
        cached.title = item.title;
        cached.description = item.summaryOrDescription;
        cached.mediaType = item.mediaType.isEmpty() ? QStringLiteral("audio") : item.mediaType;
        cached.category = item.category;
        cached.mediaUrl = item.resourceOrMediaUrl;
        cached.licenseUrl = item.licenseUrl;
        if (item.durationOrReadingSec > 0) {
            cached.runtimeSec = item.durationOrReadingSec;
        }
        cached.isFavorite = newFavorite;
        cached.cachedAt = currentUtcMs();
        m_contentRepo->upsertCachedContent(cached);
    } else {
        m_contentRepo->setFavorite(identifier, newFavorite);
    }

    m_resultsModel->updateFavoriteState(identifier, newFavorite);
    if (m_hasActiveItem && m_activeItem.idOrIdentifier == identifier) {
        m_activeItem.isFavorite = newFavorite;
        emit activeItemChanged();
    }
    publishResults();
    refreshFavoritesList();
}

void LibraryBridge::toggleFavoriteForActive()
{
    if (!m_hasActiveItem) {
        return;
    }
    toggleFavorite(m_activeItem.idOrIdentifier);
}

void LibraryBridge::closeDetail()
{
    if (!m_detailOpen) {
        return;
    }
    m_detailOpen = false;
    emit detailOpenChanged();
}

void LibraryBridge::openExternalUrl(const QString& urlString)
{
    const QUrl url(urlString);
    if (!url.isValid()) {
        return;
    }
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("https") && scheme != QLatin1String("http")) {
        return;
    }
    QDesktopServices::openUrl(url);
}

void LibraryBridge::clearForLock()
{
    if (m_player) {
        m_player->stopAndClear();
    }

    m_resultsModel->clearForLock();
    m_favoritesModel->clearForLock();
    m_thumbnailDataUrls.clear();
    m_requestingThumbnails = false;
    publishResults();
    publishFavorites();

    m_activeItem = UnifiedContentItem{};
    m_hasActiveItem = false;
    emit activeItemChanged();

    if (m_detailOpen) {
        m_detailOpen = false;
        emit detailOpenChanged();
    }
    resetDetailText();

    clearSuggestions();
    m_pendingSuggestReqId = 0;
    if (m_suggestBusy) {
        m_suggestBusy = false;
        emit suggestBusyChanged();
    }

    if (!m_searchQuery.isEmpty()) {
        m_searchQuery.clear();
        emit searchQueryChanged();
    }
    setStatus(QString());

    m_pendingPlayIdentifier.clear();
    m_pendingPlayTitle.clear();
    m_pendingTextIdentifier.clear();
    m_hasLoadedInitialSearch = false;
    m_onlinePage = 1;
    m_lastOnlineTerms.clear();
    m_lastOnlineCategory.clear();
    m_lastOnlineMediaFilter.clear();
    m_pageActive = false;
}

} // namespace moodboost::qml
