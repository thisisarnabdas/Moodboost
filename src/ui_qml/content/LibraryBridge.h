// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "core/Types.h"
#include "content/PlayerBridge.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class AIService;
class ArchiveService;
class ContentRepository;
class ContentResultsModel;
class MoodRepository;
class SettingsRepository;
struct ArchiveResolvedMedia;
struct ArchiveSearchPage;
}

namespace moodboost::qml {

class MainBridge;

/// Backs LibraryPage, LibraryItemDialog and PlayerView: Internet Archive search,
/// offline cached fallback, favorites, AI search suggestions, readable text fetching
/// and media stream resolution. All network state is cleared on vault lock.
class MOODBOOST_QML_API LibraryBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(moodboost::qml::PlayerBridge* player READ player CONSTANT)
    Q_PROPERTY(QStringList categoryFilters READ categoryFilters CONSTANT)
    Q_PROPERTY(QStringList formatFilters READ formatFilters CONSTANT)
    Q_PROPERTY(QString categoryFilter READ categoryFilter NOTIFY filtersChanged)
    Q_PROPERTY(QString formatFilter READ formatFilter NOTIFY filtersChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(bool onlineEnabled READ onlineEnabled NOTIFY flagsChanged)
    Q_PROPERTY(bool canSuggest READ canSuggest NOTIFY flagsChanged)
    Q_PROPERTY(bool suggestBusy READ suggestBusy NOTIFY suggestBusyChanged)
    Q_PROPERTY(QStringList suggestionQueries READ suggestionQueries NOTIFY suggestionQueriesChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(QVariantList favorites READ favorites NOTIFY favoritesChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(bool hasActiveItem READ hasActiveItem NOTIFY activeItemChanged)
    Q_PROPERTY(QVariantMap activeItem READ activeItem NOTIFY activeItemChanged)
    Q_PROPERTY(bool activeIsText READ activeIsText NOTIFY activeItemChanged)
    Q_PROPERTY(bool detailOpen READ detailOpen NOTIFY detailOpenChanged)
    Q_PROPERTY(QString detailText READ detailText NOTIFY detailTextChanged)
    Q_PROPERTY(QString detailTextError READ detailTextError NOTIFY detailTextChanged)
    Q_PROPERTY(bool detailTextLoading READ detailTextLoading NOTIFY detailTextChanged)
    Q_PROPERTY(QString detailSourceUrl READ detailSourceUrl NOTIFY detailTextChanged)

public:
    explicit LibraryBridge(MainBridge* app, QObject* parent = nullptr);
    ~LibraryBridge() override;

    PlayerBridge* player();
    QStringList categoryFilters() const;
    QStringList formatFilters() const;
    QString categoryFilter() const { return m_categoryFilter; }
    QString formatFilter() const { return m_formatFilter; }
    QString searchQuery() const { return m_searchQuery; }
    bool onlineEnabled() const;
    bool canSuggest() const;
    bool suggestBusy() const { return m_suggestBusy; }
    QStringList suggestionQueries() const { return m_suggestionQueries; }
    QVariantList results() const { return m_results; }
    QVariantList favorites() const { return m_favorites; }
    QString statusMessage() const { return m_statusMessage; }
    bool hasActiveItem() const { return m_hasActiveItem; }
    QVariantMap activeItem() const;
    bool activeIsText() const;
    bool detailOpen() const { return m_detailOpen; }
    QString detailText() const { return m_detailText; }
    QString detailTextError() const { return m_detailTextError; }
    bool detailTextLoading() const { return m_detailTextLoading; }
    QString detailSourceUrl() const { return m_detailSourceUrl; }

    // Contract methods (called by MainBridge and QML).
    Q_INVOKABLE void filterToAudio();
    Q_INVOKABLE void openArchiveSuggestion(const QString& identifier,
                                           const QString& title,
                                           const QString& description,
                                           const QString& mediaType,
                                           const QString& mediaUrl,
                                           const QString& category);
    Q_INVOKABLE void clearForLock();

    // Page API.
    Q_INVOKABLE void pageActivated();
    Q_INVOKABLE void pageDeactivated();
    Q_INVOKABLE void refreshLibrary();
    Q_INVOKABLE void setSearchQuery(const QString& query);
    Q_INVOKABLE void setCategoryFilter(const QString& category);
    Q_INVOKABLE void setFormatFilter(const QString& format);
    Q_INVOKABLE void submitSearch();
    Q_INVOKABLE void nextPage();
    Q_INVOKABLE void enableOnlineContent();
    Q_INVOKABLE void suggestSearches();
    Q_INVOKABLE void openResultItem(const QString& identifier);
    Q_INVOKABLE void openFavoriteItem(const QString& identifier);
    Q_INVOKABLE void toggleFavorite(const QString& identifier);
    Q_INVOKABLE void toggleFavoriteForActive();
    Q_INVOKABLE void closeDetail();
    Q_INVOKABLE void retryReadableText();
    Q_INVOKABLE void openExternalUrl(const QString& url);

signals:
    void filtersChanged();
    void searchQueryChanged();
    void flagsChanged();
    void suggestBusyChanged();
    void suggestionQueriesChanged();
    void resultsChanged();
    void favoritesChanged();
    void statusMessageChanged();
    void activeItemChanged();
    void detailOpenChanged();
    void detailTextChanged();

private:
    void attachServices();
    PlayerBridge* ensurePlayer();
    void refreshFlags();
    bool computeOnlineEnabled() const;
    bool computeCanSuggest() const;
    QString currentMediaTypeFilter() const;
    QString effectiveSearchTerms(const QString& userQuery,
                                 const QString& category,
                                 const QString& formatFilter) const;

    void onSettingChanged(const QString& key);
    void onSearchFinished(const moodboost::ArchiveSearchPage& page, const QString& categoryTag);
    void onSearchFailed(const QString& errorMessage);
    void onMediaResolved(const moodboost::ArchiveResolvedMedia& resolved);
    void onMediaResolveFailed(const QString& identifier, const QString& errorMessage);
    void onTextContentReady(const QString& identifier, const QString& excerptText, const QUrl& sourceUrl);
    void onTextContentFailed(const QString& identifier, const QString& errorMessage);
    void onSearchSuggestionsFinished(quint64 requestId, const QStringList& queries);
    void onAiRequestFailed(quint64 requestId, const QString& errorMessage);

    void onCategoryOrTypeChanged();
    void runOnlineSearch(int page);
    void loadOfflineCachedFallback(const QString& reasonBanner);
    void refreshFavoritesList();
    void openOnlineItem(const UnifiedContentItem& item);
    void clearSuggestions();
    void resetDetailText();
    void setStatus(const QString& message);
    void publishResults();
    void publishFavorites();
    void requestThumbnailsFor(const QVector<UnifiedContentItem>& items);
    void onThumbnailReady(const QString& identifier);
    QString thumbnailDataUrlFor(const QString& identifier);
    QVariantMap buildActiveItemMap() const;

    MainBridge* m_app = nullptr;
    PlayerBridge* m_player = nullptr;
    ContentResultsModel* m_resultsModel = nullptr;
    ContentResultsModel* m_favoritesModel = nullptr;
    QPointer<ContentRepository> m_contentRepo;
    QPointer<MoodRepository> m_moodRepo;
    QPointer<SettingsRepository> m_settingsRepo;
    QPointer<ArchiveService> m_archiveService;
    QPointer<AIService> m_aiService;

    QString m_categoryFilter;
    QString m_formatFilter;
    QString m_searchQuery;
    QString m_statusMessage;
    QVariantList m_results;
    QVariantList m_favorites;
    QStringList m_suggestionQueries;
    QHash<QString, QString> m_thumbnailDataUrls;
    bool m_requestingThumbnails = false;
    bool m_suggestBusy = false;
    bool m_pageActive = false;
    bool m_suppressSettingRefresh = false;

    quint64 m_pendingSuggestReqId = 0;
    int m_onlinePage = 1;
    bool m_hasLoadedInitialSearch = false;
    QString m_lastOnlineTerms;
    QString m_lastOnlineCategory;
    QString m_lastOnlineMediaFilter;
    QString m_pendingPlayIdentifier;
    QString m_pendingPlayTitle;
    QString m_pendingTextIdentifier;

    UnifiedContentItem m_activeItem;
    bool m_hasActiveItem = false;
    bool m_detailOpen = false;
    QString m_detailText;
    QString m_detailTextError;
    bool m_detailTextLoading = false;
    QString m_detailSourceUrl;
};

} // namespace moodboost::qml
