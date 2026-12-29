// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/MainBridge.h"

#include "ai/AIService.h"
#include "ai/ChatModeration.h"
#include "ai/ModelManager.h"
#include "core/SecureBuffer.h"
#include "core/JweVault.h"
#include "repositories/AchievementRepository.h"
#include "repositories/ContentRepository.h"
#include "repositories/FeedbackRepository.h"
#include "repositories/GameStatsRepository.h"
#include "repositories/GratitudeRepository.h"
#include "repositories/MoodRepository.h"
#include "repositories/SettingsRepository.h"
#include "repositories/TaskRepository.h"
#include "services/AffirmationService.h"
#include "services/ArchiveService.h"
#include "services/IdleLockService.h"
#include "services/ReminderService.h"
#include "services/StreakService.h"
#include "services/TorChatService.h"
#include "services/TorDaemonManager.h"
#include "core/PassphraseField.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QtCore/qtenvironmentvariables.h>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QPixmapCache>
#include <QStandardPaths>
#include <QStyleHints>
#include <QSysInfo>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QWindow>
#ifdef Q_OS_WIN
#include <QLibrary>
#endif
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

namespace moodboost::qml {

namespace {

QString translateMain(const char* text)
{
    return QCoreApplication::translate("MainWindow", text);
}

QString normalizedTheme(const QString& mode)
{
    const QString lower = mode.trimmed().toLower();
    if (lower == QLatin1String("light") || lower == QLatin1String("dark")
        || lower == QLatin1String("system")) {
        return lower;
    }
    return QStringLiteral("system");
}

QString normalizedLanguage(const QString& code)
{
    const QString lower = code.trimmed().toLower();
    return lower.isEmpty() ? QStringLiteral("en") : lower;
}

QString nativeDisplayPath(const QString& path)
{
    return QDir::toNativeSeparators(path);
}

} // namespace

MainBridge::MainBridge(QObject* parent)
    : QObject(parent)
    , m_vaultService()
    , m_splashBridge(this)
    , m_welcomeBridge(this)
    , m_vaultSetupBridge(this)
    , m_unlockBridge(this)
    , m_homeBridge(this)
    , m_journalBridge(this)
    , m_analyticsBridge(this)
    , m_supportBridge(this)
    , m_libraryBridge(this)
    , m_tasksBridge(this)
    , m_gamesBridge(this)
    , m_companionBridge(this)
    , m_torChatBridge(this)
    , m_profileBridge(this)
    , m_feedbackBridge(this)
{
    const QString platformName = QGuiApplication::platformName().toLower();
    m_minimizeDetectionSupported = !platformName.contains(QStringLiteral("wayland"));

    m_windowTitle = translateMain("Moodboost");
    m_statusText = translateMain("Verifying vault encryption...");

    m_bannerTimer.setSingleShot(true);
    m_bannerTimer.setInterval(4500);
    connect(&m_bannerTimer, &QTimer::timeout, this, [this]() {
        if (m_bannerVisible) {
            m_bannerVisible = false;
            emit bannerChanged();
        }
    });

    if (QCoreApplication* app = QCoreApplication::instance()) {
        connect(app, &QCoreApplication::aboutToQuit, this, [this]() {
            shutdownSequence();
        });
    }
}

MainBridge::~MainBridge()
{
    shutdownSequence();
}

// ---------------------------------------------------------------------------
// Repository / service accessors
// ---------------------------------------------------------------------------

MoodRepository* MainBridge::moodRepository() { return m_moodRepo.get(); }
TaskRepository* MainBridge::taskRepository() { return m_taskRepo.get(); }
GratitudeRepository* MainBridge::gratitudeRepository() { return m_gratitudeRepo.get(); }
FeedbackRepository* MainBridge::feedbackRepository() { return m_feedbackRepo.get(); }
ContentRepository* MainBridge::contentRepository() { return m_contentRepo.get(); }
GameStatsRepository* MainBridge::gameStatsRepository() { return m_gameStatsRepo.get(); }
AchievementRepository* MainBridge::achievementRepository() { return m_achievementRepo.get(); }
SettingsRepository* MainBridge::settingsRepository() { return m_settingsRepo.get(); }

// Optional feature services are created on demand (unlock + user intent), so
// Tor, AI helper threads and moderation worker threads do not start needlessly.
AIService* MainBridge::aiService()
{
    if (!m_vaultService.isUnlocked() || !m_settingsRepo || !m_settingsRepo->aiEnabled()) {
        return m_aiService;
    }
    if (!m_aiService && m_modelManager) {
        m_aiService = new AIService(m_modelManager, this);
    }
    return m_aiService;
}

chatguard::ChatModerator* MainBridge::chatModerator()
{
    if (!m_vaultService.isUnlocked()) {
        return m_chatModerator;
    }
    if (!m_chatModerator) {
        m_chatModerator = new chatguard::ChatModerator(this);
        connect(m_chatModerator, &chatguard::ChatModerator::readyChanged, this, [this]() {
            m_torChatBridge.onModelStateChanged();
        });
        connect(m_chatModerator, &chatguard::ChatModerator::destroyed, this, [this]() {
            m_chatModerator = nullptr;
        });
    }
    return m_chatModerator;
}

TorDaemonManager* MainBridge::torDaemonManager()
{
    if (!m_vaultService.isUnlocked()) {
        return m_torDaemonManager;
    }
    if (!m_torDaemonManager) {
        m_torDaemonManager = new TorDaemonManager(m_vaultService.dataDirectory(), this);
    }
    return m_torDaemonManager;
}

TorChatService* MainBridge::torChatService()
{
    if (!m_vaultService.isUnlocked() || !m_settingsRepo || !m_settingsRepo->torChatEnabled()) {
        return m_torChatService;
    }
    if (!m_torChatService) {
        m_torChatService = new TorChatService(this);
    }
    return m_torChatService;
}

// ---------------------------------------------------------------------------
// Small state helpers
// ---------------------------------------------------------------------------

void MainBridge::setScreen(Screen screen)
{
    if (m_screen == screen) {
        return;
    }
    m_screen = screen;
    emit screenChanged();
}

void MainBridge::setTitle(const QString& title)
{
    if (m_windowTitle == title) {
        return;
    }
    m_windowTitle = title;
    emit windowTitleChanged();
}

void MainBridge::setStatus(const QString& text)
{
    if (m_statusText == text) {
        return;
    }
    m_statusText = text;
    emit statusTextChanged();
}

void MainBridge::setCurrentPage(int page)
{
    if (m_currentPage == page) {
        return;
    }
    m_currentPage = page;
    emit pageChanged();
}

void MainBridge::setBackupState(bool busy, const QString& status)
{
    m_backupBusy = busy;
    m_backupStatus = status;
    emit backupStateChanged();
}

// ---------------------------------------------------------------------------
// Startup, data layer, language and theme
// ---------------------------------------------------------------------------

void MainBridge::startup()
{
    if (m_startupStarted) {
        return;
    }
    m_startupStarted = true;

    const QString verifying = translateMain("Verifying vault encryption...");
    m_splashBridge.setStatus(verifying);
    setStatus(verifying);

    QString cryptoVersion;
    if (!JweVault::verifyBackend(&cryptoVersion)) {
        const QString error = translateMain(
            "Moodboost could not verify vault encryption on startup. "
            "Startup has been stopped to protect your privacy.");
        m_splashBridge.setError(error);
        setStatus(error);
        return;
    }

    applyUiPrefsFromVault(false);
    refreshDebugInfo();

    // Keep the splash visible briefly so startup verification is legible.
    QTimer::singleShot(280, this, [this]() {
        if (m_shutDown) {
            return;
        }
        if (m_vaultService.vaultExists()) {
            m_unlockBridge.prepareForShow();
            const QString vaultName = QFileInfo(m_vaultService.vaultFilePath()).fileName();
            setTitle(QStringLiteral("%1 [Locked] - %2").arg(vaultName, translateMain("Moodboost")));
            setStatus(translateMain("Vault locked"));
            setScreen(Unlock);
        } else {
            m_welcomeBridge.refreshRecentVaults();
            setTitle(translateMain("Moodboost"));
            setStatus(translateMain("No vault open"));
            setScreen(Welcome);
        }
    });
}

void MainBridge::createDataLayer()
{
    if (m_moodRepo || !m_vaultService.isUnlocked()) {
        return;
    }

    VaultStore& store = m_vaultService.store();
    m_moodRepo = std::make_unique<MoodRepository>(store);
    m_taskRepo = std::make_unique<TaskRepository>(store);
    m_gratitudeRepo = std::make_unique<GratitudeRepository>(store);
    m_feedbackRepo = std::make_unique<FeedbackRepository>(store);
    m_contentRepo = std::make_unique<ContentRepository>(store);
    m_gameStatsRepo = std::make_unique<GameStatsRepository>(store);
    m_achievementRepo = std::make_unique<AchievementRepository>(store);
    m_settingsRepo = std::make_unique<SettingsRepository>(store);

    m_archiveService = new ArchiveService(this);
    m_affirmationService = new AffirmationService(this);
    m_streakService = new StreakService(this);
    m_reminderService = new ReminderService(this);
    m_idleLockService = new IdleLockService(this);
    m_modelManager = new ModelManager(m_vaultService.dataDirectory(), this);

    connectDataLayer();
}

void MainBridge::connectDataLayer()
{
    if (!m_settingsRepo) {
        return;
    }

    if (!m_idleLockService->property("_mbConnected").toBool()) {
        connect(m_idleLockService, &IdleLockService::lockRequested, this, &MainBridge::lockVault);
        m_idleLockService->setProperty("_mbConnected", true);
    }

    if (m_reminderService && !m_reminderService->property("_mbConnected").toBool()) {
        connect(m_reminderService, &ReminderService::notificationRequested,
                this, [this](const QString& message) {
                    if (m_trayAvailable && m_settingsRepo
                        && m_settingsRepo->notificationsEnabled()) {
                        emit trayMessageRequested(
                            QCoreApplication::translate("ReminderService", "Moodboost"),
                            message);
                    } else {
                        showBanner(message);
                        const auto windows = QGuiApplication::topLevelWindows();
                        for (QWindow* w : windows) {
                            if (w) {
                                w->alert(4000);
                            }
                        }
                    }
                });
        m_reminderService->setProperty("_mbConnected", true);
    }

    if (!m_settingsRepo->property("_mbConnected").toBool()) {
        connect(m_settingsRepo.get(), &SettingsRepository::settingChanged,
                this, [this](const QString& key) {
                    if (key == QLatin1String("ai_enabled")
                        || key == QLatin1String("tor_chat_enabled")
                        || key == QLatin1String("reduce_motion")) {
                        syncRuntimeSettings();
                    }
                });
        m_settingsRepo->setProperty("_mbConnected", true);
    }

}

void MainBridge::applyLanguage(const QString& languageCode)
{
    QCoreApplication* coreApp = QCoreApplication::instance();
    if (!coreApp) {
        return;
    }
    if (m_translatorInstalled) {
        coreApp->removeTranslator(&m_translator);
        m_translatorInstalled = false;
    }
    const QString code = normalizedLanguage(languageCode);
    const QString qmName = QStringLiteral("moodboost_%1.qm").arg(code);
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        QStringLiteral(":/i18n/%1").arg(qmName),
        QDir(appDir).filePath(QStringLiteral("translations/%1").arg(qmName)),
        QDir(appDir).filePath(qmName)
    };
    for (const QString& path : candidates) {
        if (m_translator.load(path)) {
            coreApp->installTranslator(&m_translator);
            m_translatorInstalled = true;
            break;
        }
    }
}

void MainBridge::applyUiPrefsFromVault(bool emitSignal)
{
    const VaultUiPrefs prefs = m_vaultService.readUiPrefs();
    const QString nextMode = normalizedTheme(prefs.theme);
    const int nextScale = std::clamp(prefs.textScale, 85, 150);
    const QString nextLanguage = normalizedLanguage(prefs.language);
    const bool changed = (nextMode != m_themeMode) || (nextScale != m_textScale)
                         || (nextLanguage != m_languageCode);
    const bool languageChanged = (nextLanguage != m_languageCode);

    m_themeMode = nextMode;
    m_textScale = nextScale;
    m_languageCode = nextLanguage;

    if (languageChanged) {
        applyLanguage(m_languageCode);
    }
    if (emitSignal || changed) {
        emit uiPrefsChanged();
    }
    refreshDebugInfo();
}

void MainBridge::reloadUiPrefs()
{
    applyUiPrefsFromVault(true);
}

void MainBridge::selectThemeMode(const QString& mode)
{
    VaultUiPrefs prefs = m_vaultService.readUiPrefs();
    prefs.theme = normalizedTheme(mode);
    m_vaultService.updateUiPrefs(prefs);
    applyUiPrefsFromVault(true);
    if (unlocked()) {
        m_profileBridge.loadSettingsIntoUi();
    }
}

void MainBridge::cycleTheme()
{
    if (m_themeMode == QLatin1String("system")) {
        selectThemeMode(QStringLiteral("light"));
    } else if (m_themeMode == QLatin1String("light")) {
        selectThemeMode(QStringLiteral("dark"));
    } else {
        selectThemeMode(QStringLiteral("system"));
    }
}

QString MainBridge::appVersion() const
{
    return QStringLiteral(MOODBOOST_VERSION);
}

void MainBridge::refreshDebugInfo()
{
    QString cryptoVersion;
    JweVault::verifyBackend(&cryptoVersion);
    const bool effectiveDark = m_themeMode == QLatin1String("dark")
                               || (m_themeMode == QLatin1String("system")
                                   && QGuiApplication::styleHints()
                                   && QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
    const QString info = QStringLiteral(
        "Moodboost %1\n"
        "Qt: %2 (Platform: %3)\n"
        "OS: %4 (%5)\n"
        "Vault: %6\n"
        "Theme: %7 (Effective: %8)\n"
        "Text Scale: %9%\n"
        "Language: %10\n")
        .arg(QStringLiteral(MOODBOOST_VERSION),
             QString::fromLatin1(qVersion()),
             QGuiApplication::platformName(),
             QSysInfo::prettyProductName(),
             QSysInfo::currentCpuArchitecture(),
             cryptoVersion.isEmpty() ? QStringLiteral("Unavailable") : cryptoVersion,
             m_themeMode,
             effectiveDark ? QStringLiteral("dark") : QStringLiteral("light"),
             QString::number(m_textScale),
             m_languageCode);
    if (m_debugInfo != info) {
        m_debugInfo = info;
        emit debugInfoChanged();
    }
}

void MainBridge::updateNavAvailability()
{
    const bool showCompanion = m_settingsRepo && m_settingsRepo->aiEnabled();
    const bool showTor = m_settingsRepo && m_settingsRepo->torChatEnabled();
    const bool changed = (showCompanion != m_companionAvailable) || (showTor != m_torChatAvailable);
    m_companionAvailable = showCompanion;
    m_torChatAvailable = showTor;

    if (unlocked()) {
        if ((m_currentPage == Companion && !showCompanion) || (m_currentPage == TorChat && !showTor)) {
            setCurrentPage(Home);
        }
    } else if (m_currentPage != Home) {
        setCurrentPage(Home);
    }

    if (changed || true) {
        emit navVisibilityChanged();
    }
}

// ---------------------------------------------------------------------------
// Tray, banners, messages
// ---------------------------------------------------------------------------

void MainBridge::showMessage(const QString& title, const QString& text)
{
    m_messageTitle = title;
    m_messageText = text;
    emit messageChanged();
    emit messageRequested();
}

void MainBridge::showBanner(const QString& text)
{
    if (text.trimmed().isEmpty()) {
        return;
    }
    m_bannerMessage = text;
    m_bannerVisible = true;
    m_bannerTimer.start();
    emit bannerChanged();
}

void MainBridge::dismissBanner()
{
    m_bannerTimer.stop();
    if (!m_bannerVisible) {
        return;
    }
    m_bannerVisible = false;
    emit bannerChanged();
}

void MainBridge::showTrayMessage(const QString& title, const QString& text)
{
    if (!m_trayAvailable || !m_settingsRepo || !m_settingsRepo->notificationsEnabled()) {
        return;
    }
    emit trayMessageRequested(title, text);
}

void MainBridge::setTrayAvailable(bool available)
{
    if (m_trayAvailable == available) {
        return;
    }
    m_trayAvailable = available;
    emit trayAvailabilityChanged();
}

void MainBridge::openUrl(const QString& url)
{
    const QUrl target(url);
    if (target.isValid()) {
        QDesktopServices::openUrl(target);
    }
}

void MainBridge::copyToClipboard(const QString& text)
{
    if (QClipboard* clipboard = QGuiApplication::clipboard()) {
        clipboard->setText(text);
    }
}

// ---------------------------------------------------------------------------
// Unlock / lock lifecycle
// ---------------------------------------------------------------------------

void MainBridge::onVaultUnlocked()
{
    if (!m_vaultService.isUnlocked()) {
        return;
    }

    createDataLayer();

    if (m_reminderService) {
        m_reminderService->setSettingsRepository(m_settingsRepo.get());
        m_reminderService->start();
        m_reminderService->checkNow();
    }

    if (m_idleLockService) {
        m_idleLockService->setTimeoutMinutes(m_settingsRepo->autoLockMinutes());
        m_idleLockService->setLockOnMinimize(minimizeDetectionSupported()
                                             && m_settingsRepo->lockOnMinimize());
        m_idleLockService->setArmed(true);
    }

    // Optional AI helpers start only when the user has enabled AI.
    if (m_settingsRepo->aiEnabled()) {
        if (AIService* ai = aiService()) {
            ai->setEnabled(true);
        }
    }
    const bool torEnabled = m_settingsRepo->torChatEnabled();
    if (torEnabled) {
        if (TorChatService* tor = torChatService()) {
            tor->setEnabled(true);
        }
        m_torChatBridge.onModelStateChanged();
    }
    if (m_contentRepo) {
        m_contentRepo->purgeExpired();
    }

    m_reduceMotion = m_settingsRepo->getBool(QStringLiteral("reduce_motion"), false);
    applyUiPrefsFromVault(false);
    updateNavAvailability();

    m_vaultService.recordRecentVault(m_vaultService.vaultFilePath());

    const QString vaultName = QFileInfo(m_vaultService.vaultFilePath()).fileName();
    setCurrentPage(Home);
    setTitle(QStringLiteral("%1 - %2").arg(vaultName, translateMain("Moodboost")));
    setStatus(translateMain("Vault unlocked (Encrypted)"));
    setScreen(Unlocked);
    emit uiPrefsChanged();
    emit navVisibilityChanged();

    // Refresh every bridge from the unlocked/restored store. This matters when
    // a backup was imported over an already-open vault: repositories keep the
    // same in-memory store object, and a JSON restore swaps the whole document
    // without emitting per-repository change signals.
    m_homeBridge.refreshDashboard();
    m_journalBridge.refreshView();
    m_analyticsBridge.refreshAnalytics();
    m_tasksBridge.refreshTasks();
    m_gamesBridge.refresh();
    m_profileBridge.loadSettingsIntoUi();
    m_welcomeBridge.refreshRecentVaults();
    refreshDebugInfo();
}

void MainBridge::performLockSequence()
{
    if (m_locking) {
        return;
    }
    m_locking = true;
    persistDrafts();
    // Notify QML immediately so the current page and all of its bound data are destroyed.
    emit screenChanged();

    // Clear the active page first so media and all rendered bridge data are released.
    m_libraryBridge.clearForLock();
    if (m_aiService) {
        m_aiService->cancelAndClearMemory();
    }
    if (m_chatModerator) {
        m_chatModerator->releaseForLock();
    }
    if (m_archiveService) {
        m_archiveService->abortAll();
    }
    if (m_torChatService) {
        m_torChatService->disconnectAndClear();
    }
    if (m_torDaemonManager) {
        m_torDaemonManager->cancelSetup();
        m_torDaemonManager->stopDaemon();
    }
    QPixmapCache::clear();

    m_homeBridge.clearForLock();
    m_journalBridge.clearForLock();
    m_analyticsBridge.clearForLock();
    m_tasksBridge.clearForLock();
    m_gamesBridge.clearForLock();
    m_companionBridge.clearForLock();
    m_torChatBridge.clearForLock();
    m_profileBridge.clearForLock();
    m_feedbackBridge.reset();
    m_feedbackBridge.clearForLock();

    if (m_reminderService) {
        m_reminderService->stop();
    }
    if (m_idleLockService) {
        m_idleLockService->setArmed(false);
    }
    m_vaultService.lockVault();

    m_locking = false;
    m_companionAvailable = false;
    m_torChatAvailable = false;
    setCurrentPage(Home);
    emit navVisibilityChanged();
}

void MainBridge::lockVault()
{
    // VaultService::secureWipe() locks the vault internally before returning, so the
    // UI must still run the full cleanup sequence when the unlocked screen is active.
    if (!m_vaultService.isUnlocked() && m_screen != Unlocked) {
        return;
    }
    performLockSequence();
    if (m_vaultService.vaultExists()) {
        m_unlockBridge.prepareForShow();
        const QString vaultName = QFileInfo(m_vaultService.vaultFilePath()).fileName();
        setTitle(QStringLiteral("%1 [Locked] - %2").arg(vaultName, translateMain("Moodboost")));
        setStatus(translateMain("Vault locked"));
        setScreen(Unlock);
    } else {
        m_vaultSetupBridge.resetForm();
        setTitle(translateMain("New Vault - Moodboost"));
        setStatus(translateMain("Creating new encrypted vault"));
        setScreen(Setup);
    }
}

void MainBridge::shutdownSequence()
{
    if (m_shutDown) {
        return;
    }
    persistDrafts();
    m_shutDown = true;
    m_forceQuit = true;

    m_libraryBridge.clearForLock();
    if (m_aiService) {
        m_aiService->cancelAndClearMemory();
    }
    if (m_chatModerator) {
        m_chatModerator->releaseForLock();
    }
    if (m_archiveService) {
        m_archiveService->abortAll();
    }
    if (m_torChatService) {
        m_torChatService->disconnectAndClear();
    }
    if (m_torDaemonManager) {
        m_torDaemonManager->cancelSetup();
        m_torDaemonManager->stopDaemon();
    }
    if (m_reminderService) {
        m_reminderService->stop();
    }
    if (m_idleLockService) {
        m_idleLockService->setArmed(false);
    }
    m_companionBridge.clearForLock();
    m_torChatBridge.clearForLock();
    m_profileBridge.clearForLock();
    m_vaultService.lockVault();
}

void MainBridge::showWelcomeScreen()
{
    if (m_vaultService.isUnlocked()) {
        performLockSequence();
    }
    m_welcomeBridge.refreshRecentVaults();
    setTitle(translateMain("Moodboost"));
    setStatus(translateMain("No vault open"));
    setScreen(Welcome);
}

void MainBridge::createNewVaultAt(const QString& path)
{
    const QString trimmed = path.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    if (m_vaultService.isUnlocked()) {
        performLockSequence();
    }
    m_vaultService.setVaultFilePath(trimmed);
    applyUiPrefsFromVault(false);
    m_vaultSetupBridge.resetForm();
    const QString dbName = QFileInfo(trimmed).fileName();
    setTitle(QStringLiteral("%1 [New] - %2").arg(dbName, translateMain("Moodboost")));
    setStatus(translateMain("Creating new encrypted vault"));
    setScreen(Setup);
}

void MainBridge::openVaultFile(const QString& path)
{
    const QString trimmed = path.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    if (m_vaultService.isUnlocked()) {
        performLockSequence();
    }
    m_vaultService.setVaultFilePath(trimmed);
    if (!m_vaultService.vaultExists()) {
        showMessage(translateMain("Vault File Missing"),
                    translateMain("Could not find the encrypted vault file:\n%1\n\n"
                                  "Choose a Moodboost .jwe vault file, or use 'Import backup' to restore a single-file .jwe backup.")
                        .arg(nativeDisplayPath(trimmed)));
        m_welcomeBridge.refreshRecentVaults();
        setTitle(translateMain("Moodboost"));
        setStatus(translateMain("No vault open"));
        setScreen(Welcome);
        return;
    }

    m_vaultService.recordRecentVault(trimmed);
    applyUiPrefsFromVault(false);
    m_unlockBridge.prepareForShow();
    const QString vaultName = QFileInfo(trimmed).fileName();
    setTitle(QStringLiteral("%1 [Locked] - %2").arg(vaultName, translateMain("Moodboost")));
    setStatus(translateMain("Vault locked"));
    setScreen(Unlock);
}

void MainBridge::navigateTo(int page)
{
    if (!unlocked() || page < Home || page > Profile) {
        return;
    }
    if (page == Companion && !m_companionAvailable) {
        return;
    }
    if (page == TorChat && !m_torChatAvailable) {
        return;
    }
    setCurrentPage(page);
}

void MainBridge::requestQuickCheckIn()
{
    navigateTo(Journal);
}

void MainBridge::requestCalmingAudio()
{
    if (!unlocked()) {
        return;
    }
    navigateTo(Library);
    m_libraryBridge.filterToAudio();
}

void MainBridge::requestBreathingTool()
{
    if (!unlocked()) {
        return;
    }
    navigateTo(Games);
    m_gamesBridge.openBreathingTool();
}

void MainBridge::requestGratitudeTool()
{
    if (!unlocked()) {
        return;
    }
    navigateTo(Games);
    m_gamesBridge.openGratitudeTool();
}

void MainBridge::openSupportDialog()
{
    emit supportDialogRequested();
}

void MainBridge::openArchiveSuggestion(const QString& identifier,
                                       const QString& title,
                                       const QString& description,
                                       const QString& mediaType,
                                       const QString& mediaUrl,
                                       const QString& category)
{
    if (!unlocked()) {
        return;
    }
    m_libraryBridge.openArchiveSuggestion(identifier, title, description, mediaType, mediaUrl, category);
    navigateTo(Library);
}

void MainBridge::requestBackupExport()
{
    emit backupExportRequested();
}

void MainBridge::requestBackupImport()
{
    emit backupImportRequested();
}

void MainBridge::requestFeedbackDialog()
{
    if (!unlocked()) {
        showMessage(translateMain("Unlock Required"),
                    translateMain("Please unlock your journal to send feedback."));
        return;
    }
    m_feedbackBridge.reset();
    emit feedbackDialogRequested();
}

void MainBridge::requestAboutDialog()
{
    refreshDebugInfo();
    emit aboutDialogRequested();
}

void MainBridge::showAfterJournalDeletion()
{
    if (m_locking) {
        return;
    }
    clearPendingDrafts();
    // secureWipe() already locked the database; clear all UI/bridge state first.
    performLockSequence();

    QString nextPath;
    const QStringList candidates = m_vaultService.recentVaultPaths();
    for (const QString& candidate : candidates) {
        m_vaultService.setVaultFilePath(candidate);
        if (m_vaultService.vaultExists()) {
            nextPath = candidate;
            break;
        }
    }

    if (!nextPath.isEmpty()) {
        m_unlockBridge.prepareForShow();
        const QString vaultName = QFileInfo(m_vaultService.vaultFilePath()).fileName();
        setTitle(QStringLiteral("%1 [Locked] - %2").arg(vaultName, translateMain("Moodboost")));
        setStatus(translateMain("Vault locked"));
        setScreen(Unlock);
    } else {
        m_vaultService.resetToDefaultVault();
        m_welcomeBridge.refreshRecentVaults();
        setTitle(translateMain("Moodboost"));
        setStatus(translateMain("No vault open"));
        setScreen(Welcome);
    }
}

// ---------------------------------------------------------------------------
// Backup export / import
// ---------------------------------------------------------------------------

void MainBridge::exportBackup(const QString& destPath)
{
    if (!unlocked() || m_backupBusy) {
        return;
    }
    const QString path = destPath.trimmed();
    if (path.isEmpty()) {
        emit exportFinished(false, translateMain("Choose a destination file for the backup."));
        return;
    }

    setBackupState(true, translateMain("Exporting encrypted vault backup..."));

    auto* watcher = new QFutureWatcher<VaultResult>(this);
    connect(watcher, &QFutureWatcher<VaultResult>::finished, this, [this, watcher]() {
        const VaultResult result = watcher->result();
        watcher->deleteLater();
        setBackupState(false, QString());
        finishExport(result.ok(),
                     result.ok() ? translateMain("Encrypted vault backup saved successfully.")
                                 : (result.errorMessage.isEmpty() ? translateMain("Export failed.") : result.errorMessage));
    });
    watcher->setFuture(QtConcurrent::run([vs = &m_vaultService, path]() {
        return vs->exportBackup(path);
    }));
}

void MainBridge::finishExport(bool ok, const QString& message)
{
    emit exportFinished(ok, message);
}

void MainBridge::importBackup(const QString& srcPath,
                              const QString& destDbPath,
                              PassphraseField* passField,
                              bool replaceCurrentVault)
{
    if (m_backupBusy) {
        return;
    }
    const QString source = srcPath.trimmed();
    const QString destination = destDbPath.trimmed();
    if (source.isEmpty() || !passField || !passField->hasText()
        || (!replaceCurrentVault && destination.isEmpty())) {
        emit importFinished(false, translateMain("Choose a backup file and enter its backup passphrase."));
        return;
    }

    SecureByteBuffer backupPass = passField->takePassphrase();
    // VaultService validates the backup JWE and payload before replacing any file.
    setBackupState(true, translateMain("Verifying and importing encrypted vault backup..."));

    auto* watcher = new QFutureWatcher<VaultResult>(this);
    connect(watcher, &QFutureWatcher<VaultResult>::finished, this,
            [this, watcher, replaceCurrentVault]() {
                const VaultResult result = watcher->result();
                watcher->deleteLater();
                setBackupState(false, QString());
                if (result.ok()) {
                    onVaultUnlocked();
                    finishImport(true, replaceCurrentVault
                                          ? translateMain("Encrypted backup verified and imported.")
                                          : translateMain("Encrypted backup verified, restored, and unlocked."));
                } else {
                    finishImport(false, result.errorMessage.isEmpty()
                                            ? translateMain("Import failed.")
                                            : result.errorMessage);
                }
            });
    watcher->setFuture(QtConcurrent::run(
        [vs = &m_vaultService, source, destination, replaceCurrentVault,
         backupPass = std::move(backupPass)]() mutable {
            VaultResult result = replaceCurrentVault
                                     ? vs->importBackup(source, backupPass)
                                     : vs->importBackupToVaultFile(source, backupPass, destination);
            scrubMemory(backupPass.data(), backupPass.size());
            return result;
        }));
}

void MainBridge::finishImport(bool ok, const QString& message)
{
    emit importFinished(ok, message);
}

// ---------------------------------------------------------------------------
// Runtime settings sync
// ---------------------------------------------------------------------------

void MainBridge::syncRuntimeSettings()
{
    if (!m_settingsRepo || !m_vaultService.isUnlocked()) {
        return;
    }

    const bool aiEnabled = m_settingsRepo->aiEnabled();
    if (aiEnabled) {
        if (AIService* ai = aiService()) {
            ai->setEnabled(true);
        }
    } else if (m_aiService) {
        m_aiService->setEnabled(false);
    }

    const bool torEnabled = m_settingsRepo->torChatEnabled();
    if (torEnabled) {
        if (TorChatService* tor = torChatService()) {
            tor->setEnabled(true);
        }
        m_torChatBridge.onModelStateChanged();
    } else {
        if (m_torChatService) {
            m_torChatService->setEnabled(false);
            m_torChatService->disconnectAndClear();
        }
        if (m_torDaemonManager) {
            m_torDaemonManager->cancelSetup();
            m_torDaemonManager->stopDaemon();
        }
        if (m_chatModerator) {
            m_torChatBridge.onModelStateChanged();
        }
    }

    if (m_idleLockService) {
        m_idleLockService->setTimeoutMinutes(m_settingsRepo->autoLockMinutes());
        m_idleLockService->setLockOnMinimize(minimizeDetectionSupported()
                                             && m_settingsRepo->lockOnMinimize());
    }
    if (m_reminderService) {
        m_reminderService->setSettingsRepository(m_settingsRepo.get());
        m_reminderService->checkNow();
    }

    m_reduceMotion = m_settingsRepo->getBool(QStringLiteral("reduce_motion"), false);
    updateNavAvailability();
    emit uiPrefsChanged();
    refreshDebugInfo();
}

// ---------------------------------------------------------------------------
// Window management
// ---------------------------------------------------------------------------

bool MainBridge::handleWindowClose()
{
    if (m_forceQuit) {
        shutdownSequence();
        return true;
    }
    if (unlocked() && m_settingsRepo && m_settingsRepo->closeToTray()
        && m_trayAvailable) {
        emit hideToTrayRequested();
        return false;
    }
    shutdownSequence();
    return true;
}

void MainBridge::handleWindowMinimized()
{
    if (minimizeDetectionSupported() && unlocked() && m_idleLockService
        && m_idleLockService->lockOnMinimize()) {
        lockVault();
    }
}

void MainBridge::setDraft(const QString& key, const QString& text)
{
    if (!unlocked() || key.isEmpty()) {
        return;
    }
    m_draftUpdates.insert(key, text);
}

QString MainBridge::draft(const QString& key) const
{
    if (key.isEmpty()) {
        return {};
    }
    if (m_draftUpdates.contains(key)) {
        return m_draftUpdates.value(key);
    }
    if (m_settingsRepo && m_vaultService.isUnlocked()) {
        return m_settingsRepo->getString(QStringLiteral("draft_") + key, QString());
    }
    return {};
}

void MainBridge::clearDraft(const QString& key)
{
    if (key.isEmpty()) {
        return;
    }
    m_draftUpdates.remove(key);
    if (m_settingsRepo && m_vaultService.isUnlocked()) {
        m_settingsRepo->setString(QStringLiteral("draft_") + key, QString());
    }
}

void MainBridge::persistDrafts()
{
    if (m_settingsRepo && m_vaultService.isUnlocked()) {
        for (auto it = m_draftUpdates.cbegin(); it != m_draftUpdates.cend(); ++it) {
            m_settingsRepo->setString(QStringLiteral("draft_") + it.key(), it.value());
        }
    }
    m_draftUpdates.clear();
}

void MainBridge::clearPendingDrafts()
{
    m_draftUpdates.clear();
}

void MainBridge::applyWindowTheme()
{
#ifdef Q_OS_WIN
    static QLibrary dwmApi(QStringLiteral("dwmapi"));
    if (!dwmApi.load()) {
        return;
    }
    using DwmSetWindowAttributeFn = long (__stdcall *)(void*, unsigned long, const void*, unsigned long);
    auto setAttribute = reinterpret_cast<DwmSetWindowAttributeFn>(
        dwmApi.resolve("DwmSetWindowAttribute"));
    if (!setAttribute) {
        return;
    }
    const bool effectiveDark = m_themeMode == QLatin1String("dark")
                               || (m_themeMode == QLatin1String("system")
                                   && QGuiApplication::styleHints()
                                   && QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
    const int dark = effectiveDark ? 1 : 0;
    constexpr unsigned long kUseImmersiveDarkMode = 20;
    const auto windows = QGuiApplication::topLevelWindows();
    for (QWindow* window : windows) {
        if (!window) {
            continue;
        }
        void* hwnd = reinterpret_cast<void*>(window->winId());
        if (hwnd) {
            setAttribute(hwnd, kUseImmersiveDarkMode, &dark, sizeof(dark));
        }
    }
#endif
}

void MainBridge::requestQuit()
{
    m_forceQuit = true;
    emit closeWindowRequested();
}

void MainBridge::trayQuit()
{
    m_forceQuit = true;
    shutdownSequence();
    emit closeWindowRequested();
    QTimer::singleShot(0, QCoreApplication::instance(), []() {
        QCoreApplication::quit();
    });
}

// ---------------------------------------------------------------------------
// Path helpers
// ---------------------------------------------------------------------------

QString MainBridge::localPath(const QUrl& url) const
{
    if (url.isLocalFile()) {
        return QDir::fromNativeSeparators(url.toLocalFile());
    }
    if (url.scheme().isEmpty()) {
        return url.toString();
    }
    return url.toString();
}

QUrl MainBridge::urlForPath(const QString& path) const
{
    return QUrl::fromLocalFile(path);
}

QString MainBridge::dataDirectory() const
{
    return m_vaultService.dataDirectory();
}

QString MainBridge::defaultVaultPath() const
{
    return QDir(m_vaultService.dataDirectory()).filePath(QStringLiteral("moodboost.jwe"));
}

QString MainBridge::defaultBackupPath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (dir.isEmpty()) {
        dir = QDir::homePath();
    }
    return QDir(dir).filePath(QStringLiteral("moodboost-backup.jwe"));
}

} // namespace moodboost::qml
