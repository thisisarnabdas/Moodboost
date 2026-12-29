// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "core/Types.h"
#include "core/VaultService.h"
#include "qml/ChatModerator.h"
#include "core/PassphraseField.h"
#include "auth/SplashBridge.h"
#include "auth/UnlockBridge.h"
#include "auth/VaultSetupBridge.h"
#include "auth/WelcomeBridge.h"
#include "content/LibraryBridge.h"
#include "content/TasksBridge.h"
#include "games/GamesBridge.h"
#include "social/CompanionBridge.h"
#include "social/FeedbackBridge.h"
#include "social/ProfileBridge.h"
#include "social/TorChatBridge.h"
#include "wellness/AnalyticsBridge.h"
#include "wellness/HomeBridge.h"
#include "wellness/MoodJournalBridge.h"
#include "wellness/SupportBridge.h"

#include <QObject>
#include <QHash>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QTranslator>
#include <QUrl>
#include <QtQml/qqmlregistration.h>
#include <memory>

namespace moodboost {
class AIService;
class ArchiveService;
class AffirmationService;
class IdleLockService;
class ModelManager;
class ReminderService;
class StreakService;
class TorChatService;
class TorDaemonManager;
class AchievementRepository;
class ContentRepository;
class FeedbackRepository;
class GameStatsRepository;
class GratitudeRepository;
class MoodRepository;
class SettingsRepository;
class TaskRepository;
}

namespace moodboost::qml {

class MOODBOOST_QML_API MainBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    enum Screen {
        Splash = 0,
        Welcome = 1,
        Setup = 2,
        Unlock = 3,
        Unlocked = 4
    };
    Q_ENUM(Screen)

    enum Page {
        Home = 0,
        Journal = 1,
        Analytics = 2,
        Library = 3,
        Tasks = 4,
        Games = 5,
        Companion = 6,
        TorChat = 7,
        Profile = 8
    };
    Q_ENUM(Page)

private:
    Q_PROPERTY(Screen screen READ screen NOTIFY screenChanged)
    Q_PROPERTY(bool unlocked READ unlocked NOTIFY screenChanged)
    Q_PROPERTY(int currentPage READ currentPage NOTIFY pageChanged)
    Q_PROPERTY(QString windowTitle READ windowTitle NOTIFY windowTitleChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString bannerMessage READ bannerMessage NOTIFY bannerChanged)
    Q_PROPERTY(bool bannerVisible READ bannerVisible NOTIFY bannerChanged)
    Q_PROPERTY(bool companionAvailable READ companionAvailable NOTIFY navVisibilityChanged)
    Q_PROPERTY(bool torChatAvailable READ torChatAvailable NOTIFY navVisibilityChanged)
    Q_PROPERTY(QString themeMode READ themeMode NOTIFY uiPrefsChanged)
    Q_PROPERTY(int textScale READ textScale NOTIFY uiPrefsChanged)
    Q_PROPERTY(QString languageCode READ languageCode NOTIFY uiPrefsChanged)
    Q_PROPERTY(bool reduceMotion READ reduceMotion NOTIFY uiPrefsChanged)
    Q_PROPERTY(QString messageTitle READ messageTitle NOTIFY messageChanged)
    Q_PROPERTY(QString messageText READ messageText NOTIFY messageChanged)
    Q_PROPERTY(bool backupBusy READ backupBusy NOTIFY backupStateChanged)
    Q_PROPERTY(QString backupStatus READ backupStatus NOTIFY backupStateChanged)
    Q_PROPERTY(bool trayAvailable READ trayAvailable NOTIFY trayAvailabilityChanged)
    Q_PROPERTY(bool minimizeDetectionSupported READ minimizeDetectionSupported CONSTANT)

    Q_PROPERTY(moodboost::qml::SplashBridge* splashBridge READ splashBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::WelcomeBridge* welcomeBridge READ welcomeBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::VaultSetupBridge* vaultSetupBridge READ vaultSetupBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::UnlockBridge* unlockBridge READ unlockBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::HomeBridge* homeBridge READ homeBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::MoodJournalBridge* journalBridge READ journalBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::AnalyticsBridge* analyticsBridge READ analyticsBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::SupportBridge* supportBridge READ supportBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::LibraryBridge* libraryBridge READ libraryBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::TasksBridge* tasksBridge READ tasksBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::GamesBridge* gamesBridge READ gamesBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::CompanionBridge* companionBridge READ companionBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::TorChatBridge* torChatBridge READ torChatBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::ProfileBridge* profileBridge READ profileBridge CONSTANT)
    Q_PROPERTY(moodboost::qml::FeedbackBridge* feedbackBridge READ feedbackBridge CONSTANT)
    Q_PROPERTY(moodboost::chatguard::ChatModerator* chatModerator READ chatModerator CONSTANT)
    Q_PROPERTY(QString debugInfo READ debugInfo NOTIFY debugInfoChanged)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)

public:
    explicit MainBridge(QObject* parent = nullptr);
    ~MainBridge() override;

    Screen screen() const { return m_screen; }
    bool unlocked() const { return m_screen == Unlocked && !m_locking && m_vaultService.isUnlocked(); }
    int currentPage() const { return m_currentPage; }
    QString windowTitle() const { return m_windowTitle; }
    QString statusText() const { return m_statusText; }
    QString bannerMessage() const { return m_bannerMessage; }
    bool bannerVisible() const { return m_bannerVisible; }
    bool companionAvailable() const { return m_companionAvailable; }
    bool torChatAvailable() const { return m_torChatAvailable; }
    QString themeMode() const { return m_themeMode; }
    int textScale() const { return m_textScale; }
    QString languageCode() const { return m_languageCode; }
    bool reduceMotion() const { return m_reduceMotion; }
    QString messageTitle() const { return m_messageTitle; }
    QString messageText() const { return m_messageText; }
    bool backupBusy() const { return m_backupBusy; }
    QString backupStatus() const { return m_backupStatus; }
    QString debugInfo() const { return m_debugInfo; }
    QString appVersion() const;
    bool trayAvailable() const { return m_trayAvailable; }
    bool minimizeDetectionSupported() const { return m_minimizeDetectionSupported; }

    SplashBridge* splashBridge() { return &m_splashBridge; }
    WelcomeBridge* welcomeBridge() { return &m_welcomeBridge; }
    VaultSetupBridge* vaultSetupBridge() { return &m_vaultSetupBridge; }
    UnlockBridge* unlockBridge() { return &m_unlockBridge; }
    HomeBridge* homeBridge() { return &m_homeBridge; }
    MoodJournalBridge* journalBridge() { return &m_journalBridge; }
    AnalyticsBridge* analyticsBridge() { return &m_analyticsBridge; }
    SupportBridge* supportBridge() { return &m_supportBridge; }
    LibraryBridge* libraryBridge() { return &m_libraryBridge; }
    TasksBridge* tasksBridge() { return &m_tasksBridge; }
    GamesBridge* gamesBridge() { return &m_gamesBridge; }
    CompanionBridge* companionBridge() { return &m_companionBridge; }
    TorChatBridge* torChatBridge() { return &m_torChatBridge; }
    ProfileBridge* profileBridge() { return &m_profileBridge; }
    FeedbackBridge* feedbackBridge() { return &m_feedbackBridge; }

    VaultService* vaultService() { return &m_vaultService; }
    MoodRepository* moodRepository();
    TaskRepository* taskRepository();
    GratitudeRepository* gratitudeRepository();
    FeedbackRepository* feedbackRepository();
    ContentRepository* contentRepository();
    GameStatsRepository* gameStatsRepository();
    AchievementRepository* achievementRepository();
    SettingsRepository* settingsRepository();
    ArchiveService* archiveService() { return m_archiveService; }
    AffirmationService* affirmationService() { return m_affirmationService; }
    StreakService* streakService() { return m_streakService; }
    ReminderService* reminderService() { return m_reminderService; }
    IdleLockService* idleLockService() { return m_idleLockService; }
    ModelManager* modelManager() { return m_modelManager; }
    AIService* aiService();
    moodboost::chatguard::ChatModerator* chatModerator();
    TorDaemonManager* torDaemonManager();
    TorChatService* torChatService();

    // Startup / navigation / lifecycle.
    Q_INVOKABLE void startup();
    Q_INVOKABLE void navigateTo(int page);
    Q_INVOKABLE void createNewVaultAt(const QString& path);
    Q_INVOKABLE void openVaultFile(const QString& path);
    Q_INVOKABLE void showWelcomeScreen();
    Q_INVOKABLE void lockVault();
    Q_INVOKABLE void onVaultUnlocked();
    Q_INVOKABLE void requestQuickCheckIn();
    Q_INVOKABLE void requestCalmingAudio();
    Q_INVOKABLE void requestBreathingTool();
    Q_INVOKABLE void requestGratitudeTool();
    Q_INVOKABLE void openSupportDialog();
    Q_INVOKABLE void openArchiveSuggestion(const QString& identifier,
                                           const QString& title,
                                           const QString& description,
                                           const QString& mediaType,
                                           const QString& mediaUrl,
                                           const QString& category);
    Q_INVOKABLE void requestBackupExport();
    Q_INVOKABLE void requestBackupImport();
    Q_INVOKABLE void requestFeedbackDialog();
    Q_INVOKABLE void requestAboutDialog();
    Q_INVOKABLE void showAfterJournalDeletion();
    Q_INVOKABLE void setDraft(const QString& key, const QString& text);
    Q_INVOKABLE QString draft(const QString& key) const;
    Q_INVOKABLE void clearDraft(const QString& key);
    Q_INVOKABLE void applyWindowTheme();
    Q_INVOKABLE void exportBackup(const QString& destPath);
    Q_INVOKABLE void importBackup(const QString& srcPath,
                                  const QString& destDbPath,
                                  PassphraseField* passField,
                                  bool replaceCurrentVault);
    Q_INVOKABLE void syncRuntimeSettings();
    Q_INVOKABLE void reloadUiPrefs();
    Q_INVOKABLE void selectThemeMode(const QString& mode);
    Q_INVOKABLE void cycleTheme();
    Q_INVOKABLE void refreshDebugInfo();
    Q_INVOKABLE void showMessage(const QString& title, const QString& text);
    Q_INVOKABLE void showBanner(const QString& text);
    Q_INVOKABLE void dismissBanner();
    Q_INVOKABLE void showTrayMessage(const QString& title, const QString& text);
    Q_INVOKABLE void setTrayAvailable(bool available);
    Q_INVOKABLE void openUrl(const QString& url);
    Q_INVOKABLE void copyToClipboard(const QString& text);
    Q_INVOKABLE bool handleWindowClose();
    Q_INVOKABLE void handleWindowMinimized();
    Q_INVOKABLE void requestQuit();
    Q_INVOKABLE void trayQuit();
    Q_INVOKABLE QString localPath(const QUrl& url) const;
    Q_INVOKABLE QUrl urlForPath(const QString& path) const;
    Q_INVOKABLE QString defaultVaultPath() const;
    Q_INVOKABLE QString defaultBackupPath() const;
    Q_INVOKABLE QString dataDirectory() const;

signals:
    void screenChanged();
    void pageChanged();
    void windowTitleChanged();
    void statusTextChanged();
    void bannerChanged();
    void navVisibilityChanged();
    void uiPrefsChanged();
    void messageChanged();
    void messageRequested();
    void supportDialogRequested();
    void backupExportRequested();
    void backupImportRequested();
    void feedbackDialogRequested();
    void aboutDialogRequested();
    void bringToFrontRequested();
    void hideToTrayRequested();
    void closeWindowRequested();
    void trayAvailabilityChanged();
    void trayMessageRequested(const QString& title, const QString& text);
    void exportFinished(bool ok, const QString& message);
    void importFinished(bool ok, const QString& message);
    void backupStateChanged();
    void debugInfoChanged();

private:
    void setScreen(Screen screen);
    void setTitle(const QString& title);
    void setStatus(const QString& text);
    void setCurrentPage(int page);
    void createDataLayer();
    void connectDataLayer();
    void connectBridgeNotifications();
    void applyUiPrefsFromVault(bool emitSignal);
    void applyLanguage(const QString& languageCode);
    void updateNavAvailability();
    void performLockSequence();
    void shutdownSequence();
    void persistDrafts();
    void clearPendingDrafts();
    void setBackupState(bool busy, const QString& status);
    void finishExport(bool ok, const QString& message);
    void finishImport(bool ok, const QString& message);

    VaultService m_vaultService;
    QTranslator m_translator;
    bool m_translatorInstalled = false;
    Screen m_screen = Splash;
    bool m_locking = false;
    bool m_shutDown = false;
    bool m_forceQuit = false;
    bool m_startupStarted = false;
    int m_currentPage = 0;
    QString m_windowTitle;
    QString m_statusText;
    QString m_bannerMessage;
    bool m_bannerVisible = false;
    QTimer m_bannerTimer;
    QString m_messageTitle;
    QString m_messageText;
    QString m_themeMode = QStringLiteral("system");
    int m_textScale = 100;
    QString m_languageCode = QStringLiteral("en");
    bool m_reduceMotion = false;
    bool m_companionAvailable = false;
    bool m_torChatAvailable = false;
    bool m_backupBusy = false;
    QString m_backupStatus;
    QString m_debugInfo;
    bool m_trayAvailable = false;
    bool m_minimizeDetectionSupported = true;
    QHash<QString, QString> m_draftUpdates;

    std::unique_ptr<SettingsRepository> m_settingsRepo;
    std::unique_ptr<MoodRepository> m_moodRepo;
    std::unique_ptr<TaskRepository> m_taskRepo;
    std::unique_ptr<GratitudeRepository> m_gratitudeRepo;
    std::unique_ptr<FeedbackRepository> m_feedbackRepo;
    std::unique_ptr<ContentRepository> m_contentRepo;
    std::unique_ptr<GameStatsRepository> m_gameStatsRepo;
    std::unique_ptr<AchievementRepository> m_achievementRepo;

    ArchiveService* m_archiveService = nullptr;
    AffirmationService* m_affirmationService = nullptr;
    StreakService* m_streakService = nullptr;
    ReminderService* m_reminderService = nullptr;
    IdleLockService* m_idleLockService = nullptr;
    ModelManager* m_modelManager = nullptr;
    AIService* m_aiService = nullptr;
    moodboost::chatguard::ChatModerator* m_chatModerator = nullptr;
    TorDaemonManager* m_torDaemonManager = nullptr;
    TorChatService* m_torChatService = nullptr;

    SplashBridge m_splashBridge;
    WelcomeBridge m_welcomeBridge;
    VaultSetupBridge m_vaultSetupBridge;
    UnlockBridge m_unlockBridge;
    HomeBridge m_homeBridge;
    MoodJournalBridge m_journalBridge;
    AnalyticsBridge m_analyticsBridge;
    SupportBridge m_supportBridge;
    LibraryBridge m_libraryBridge;
    TasksBridge m_tasksBridge;
    GamesBridge m_gamesBridge;
    CompanionBridge m_companionBridge;
    TorChatBridge m_torChatBridge;
    ProfileBridge m_profileBridge;
    FeedbackBridge m_feedbackBridge;
};

} // namespace moodboost::qml
