// SPDX-License-Identifier: GPL-3.0-or-later
#include "social/ProfileBridge.h"

#include "ai/AIService.h"
#include "ai/ChatModeration.h"
#include "core/SecureBuffer.h"
#include "core/VaultService.h"
#include "repositories/SettingsRepository.h"
#include "services/IdleLockService.h"
#include "services/ReminderService.h"
#include "services/TorChatService.h"
#include "services/TorDaemonManager.h"
#include "core/MainBridge.h"
#include "core/PassphraseField.h"
#include "social/TorChatBridge.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMetaObject>
#include <QPair>
#include <QTime>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>

namespace moodboost::qml {

namespace {

QString trText(const char* text)
{
    return QCoreApplication::translate("ProfileWidget", text);
}

} // namespace

ProfileBridge::ProfileBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
    m_autoSaveTimer.setSingleShot(true);
    m_autoSaveTimer.setInterval(350);
    connect(&m_autoSaveTimer, &QTimer::timeout, this, [this]() {
        persistSettings(false);
    });

    m_torLockTimer.setSingleShot(true);
    connect(&m_torLockTimer, &QTimer::timeout, this, [this]() {
        if (m_locked) {
            return;
        }
        refreshModerationStatusUi();
        emit moderationStatusChanged();
    });

    loadHelplineCountries();
    m_torOnionHost = defaultOnionHost();
    m_torOnionPort = defaultOnionPort();
    m_torProbeStatusText = trText(
        "Ready to set up Tor for group chat.");
    m_oneClickTorButtonText = trText("Set up & start Tor");
    ensureConnected();
    refreshModerationStatusUi();
}

void ProfileBridge::scheduleAutoSave()
{
    if (m_locked) {
        return;
    }
    m_autoSaveTimer.start();
}

void ProfileBridge::setAutoSaveError(const QString& error)
{
    if (m_autoSaveError == error) {
        return;
    }
    m_autoSaveError = error;
    emit autoSaveErrorChanged();
}

QString ProfileBridge::moderationModelDownloadInfo() const
{
    return trText("Built in. No download needed.");
}

SettingsRepository* ProfileBridge::settings() const
{
    return m_app ? m_app->settingsRepository() : nullptr;
}

VaultService* ProfileBridge::vault() const
{
    return m_app ? m_app->vaultService() : nullptr;
}

TorDaemonManager* ProfileBridge::torDaemon() const
{
    return m_app ? m_app->torDaemonManager() : nullptr;
}

AIService* ProfileBridge::aiService() const
{
    return m_app ? m_app->aiService() : nullptr;
}

IdleLockService* ProfileBridge::idleLockService() const
{
    return m_app ? m_app->idleLockService() : nullptr;
}

ReminderService* ProfileBridge::reminderService() const
{
    return m_app ? m_app->reminderService() : nullptr;
}

QString ProfileBridge::defaultOnionHost() const
{
    return QStringLiteral(MOODBOOST_TOR_CHAT_HOST);
}

int ProfileBridge::defaultOnionPort() const
{
    return MOODBOOST_TOR_CHAT_PORT;
}

QString ProfileBridge::channel() const
{
    return TorChatService::fixedChannel();
}

int ProfileBridge::themeIndex() const
{
    if (m_themeMode == QLatin1String("light")) {
        return 1;
    }
    if (m_themeMode == QLatin1String("dark")) {
        return 2;
    }
    return 0;
}

int ProfileBridge::languageIndex() const
{
    if (m_languageCode == QLatin1String("es")) {
        return 1;
    }
    if (m_languageCode == QLatin1String("bn")) {
        return 2;
    }
    return 0;
}

int ProfileBridge::helplineCountryIndex() const
{
    return static_cast<int>(m_helplineCountryCodes.indexOf(m_helplineCountryCode));
}

void ProfileBridge::loadHelplineCountries()
{
    m_helplineCountryCodes.clear();
    m_helplineCountryLabels.clear();
    QFile f(QStringLiteral(":/content/helplines.json"));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        const QJsonArray arr = doc.object().value(QStringLiteral("countries")).toArray();
        for (const QJsonValue& v : arr) {
            const QJsonObject obj = v.toObject();
            const QString code = obj.value(QStringLiteral("code")).toString();
            const QString name = obj.value(QStringLiteral("name")).toString();
            m_helplineCountryCodes.append(code);
            m_helplineCountryLabels.append(QStringLiteral("%1 (%2)").arg(name, code));
        }
    }
    if (m_helplineCountryCodes.isEmpty()) {
        m_helplineCountryCodes.append(QStringLiteral("US"));
        m_helplineCountryLabels.append(QStringLiteral("United States (US)"));
    }
}

void ProfileBridge::setDisplayName(const QString& value)
{
    if (m_displayName == value) {
        return;
    }
    m_displayName = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setThemeMode(const QString& value)
{
    if (m_themeMode == value) {
        return;
    }
    m_themeMode = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setThemeIndex(int index)
{
    switch (index) {
    case 0:
        setThemeMode(QStringLiteral("system"));
        break;
    case 1:
        setThemeMode(QStringLiteral("light"));
        break;
    case 2:
        setThemeMode(QStringLiteral("dark"));
        break;
    default:
        break;
    }
}

void ProfileBridge::setTextScale(int value)
{
    const int clamped = std::clamp(value, 85, 150);
    if (m_textScale == clamped) {
        return;
    }
    m_textScale = clamped;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setLanguageCode(const QString& value)
{
    if (m_languageCode == value) {
        return;
    }
    m_languageCode = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setLanguageIndex(int index)
{
    switch (index) {
    case 0:
        setLanguageCode(QStringLiteral("en"));
        break;
    case 1:
        setLanguageCode(QStringLiteral("es"));
        break;
    case 2:
        setLanguageCode(QStringLiteral("bn"));
        break;
    default:
        break;
    }
}

void ProfileBridge::setHelplineCountryCode(const QString& value)
{
    if (m_helplineCountryCode == value) {
        return;
    }
    m_helplineCountryCode = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setHelplineCountryIndex(int index)
{
    if (index < 0 || index >= m_helplineCountryCodes.size()) {
        return;
    }
    setHelplineCountryCode(m_helplineCountryCodes.at(index));
    m_helplineCountryExplicit = true;
    m_helplineCountryAsked = true;
    m_helplineCountryPromptVisible = false;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::acceptHelplineCountryPrompt(int index)
{
    if (index < 0 || index >= m_helplineCountryCodes.size()) {
        return;
    }
    m_helplineCountryCode = m_helplineCountryCodes.at(index);
    m_helplineCountryExplicit = true;
    m_helplineCountryAsked = true;
    m_helplineCountryPromptVisible = false;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::dismissHelplineCountryPrompt()
{
    m_helplineCountryPromptVisible = false;
    m_helplineCountryExplicit = false;
    m_helplineCountryAsked = true;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setDailyReminderEnabled(bool value)
{
    if (m_dailyReminderEnabled == value) {
        return;
    }
    m_dailyReminderEnabled = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setReminderTime(const QString& value)
{
    if (m_reminderTime == value) {
        return;
    }
    m_reminderTime = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setCloseToTray(bool value)
{
    if (m_closeToTray == value) {
        return;
    }
    m_closeToTray = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setAutoLockMinutes(int value)
{
    const int clamped = std::clamp(value, 1, 60);
    if (m_autoLockMinutes == clamped) {
        return;
    }
    m_autoLockMinutes = clamped;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setLockOnMinimize(bool value)
{
    if (m_lockOnMinimize == value) {
        return;
    }
    m_lockOnMinimize = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setReduceMotion(bool value)
{
    if (m_reduceMotion == value) {
        return;
    }
    m_reduceMotion = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setOnlineContentEnabled(bool value)
{
    if (m_onlineContentEnabled == value) {
        return;
    }
    m_onlineContentEnabled = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setGameMoodTuningEnabled(bool value)
{
    if (m_gameMoodTuningEnabled == value) {
        return;
    }
    m_gameMoodTuningEnabled = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setAiEnabled(bool value)
{
    if (m_aiEnabled == value) {
        return;
    }
    m_aiEnabled = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setTorChatEnabled(bool value)
{
    if (value) {
        refreshModerationStatusUi();
        if (m_torChatLocked || !m_moderationModelInstalled) {
            emit formChanged();
            return;
        }
    }
    if (m_torChatEnabled == value) {
        return;
    }
    m_torChatEnabled = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setTorSocksHost(const QString& value)
{
    if (m_torSocksHost == value) {
        return;
    }
    m_torSocksHost = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setTorSocksPort(int value)
{
    const int clamped = std::clamp(value, 1, 65535);
    if (m_torSocksPort == clamped) {
        return;
    }
    m_torSocksPort = clamped;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setTorOnionHost(const QString& value)
{
    if (m_torOnionHost == value) {
        return;
    }
    m_torOnionHost = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setTorOnionPort(int value)
{
    const int clamped = std::clamp(value, 1, 65535);
    if (m_torOnionPort == clamped) {
        return;
    }
    m_torOnionPort = clamped;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::setTorOnionUseTls(bool value)
{
    if (m_torOnionUseTls == value) {
        return;
    }
    m_torOnionUseTls = value;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::ensureConnected()
{
    if (!m_app) {
        return;
    }

    TorDaemonManager* daemon = m_app->torDaemonManager();
    if (daemon) {
        if (m_connectedTorDaemon != daemon || m_torConns.isEmpty() || !m_torConns.first()) {
            for (const QMetaObject::Connection& conn : m_torConns) {
                QObject::disconnect(conn);
            }
            m_torConns.clear();
            m_connectedTorDaemon = daemon;

            m_torConns.append(connect(daemon, &TorDaemonManager::stateChanged, this,
                                      [this](TorDaemonManager::State, const QString&) {
                                          if (m_locked) {
                                              return;
                                          }
                                          refreshTorDaemonStatusUi();
                                      }));

            m_torConns.append(connect(daemon, &TorDaemonManager::progressChanged, this,
                                      [this](int pct, const QString& detail) {
                                          if (m_locked) {
                                              return;
                                          }
                                          m_torSetupProgressVisible = true;
                                          m_torSetupProgressIndeterminate = false;
                                          m_torSetupProgressValue = pct;
                                          m_torProbeStatusText = detail;
                                          emit torProgressChanged();
                                          emit torStatusChanged();
                                      }));

            m_torConns.append(connect(daemon, &TorDaemonManager::torReady, this,
                                      [this](const QString& host, quint16 activePort) {
                                          if (m_locked) {
                                              return;
                                          }
                                          m_torSocksHost = host;
                                          m_torSocksPort = activePort;
                                          if (!m_torChatLocked) {
                                              m_torChatEnabled = true;
                                              emit formChanged();
                                              if (SettingsRepository* sr = settings()) {
                                                  sr->setTorSocksHost(host);
                                                  sr->setTorSocksPort(activePort);
                                                  sr->setTorChatEnabled(true);
                                              }
                                              if (m_app) {
                                                  m_app->syncRuntimeSettings();
                                              }
                                          } else {
                                              m_torChatEnabled = false;
                                              emit formChanged();
                                          }
                                          refreshTorDaemonStatusUi();
                                      }));

            m_torConns.append(connect(daemon, &TorDaemonManager::setupFailed, this,
                                      [this](const QString& err) {
                                          if (m_locked) {
                                              return;
                                          }
                                          refreshTorDaemonStatusUi();
                                          m_torProbeStatusText = err;
                                          emit torStatusChanged();
                                      }));
        }
    } else {
        m_connectedTorDaemon = nullptr;
    }

    TorChatBridge* torBridge = m_app->torChatBridge();
    if (m_connectedTorChatBridge != torBridge || !m_torChatBridgeConn) {
        if (m_torChatBridgeConn) {
            QObject::disconnect(m_torChatBridgeConn);
        }
        m_connectedTorChatBridge = torBridge;
        if (torBridge) {
            m_torChatBridgeConn = connect(torBridge, &TorChatBridge::moderationStateChanged,
                                          this, [this]() {
                                              if (m_locked) {
                                                  return;
                                              }
                                              refreshModerationStatusUi();
                                              emit moderationStatusChanged();
                                          });
        }
    }
}

void ProfileBridge::refreshModerationStatusUi()
{
    // Moderation is built into the bundled lightweight classifier; there is no
    // downloadable moderation model to manage from Settings.
    m_moderationModelInstalled = true;
    m_moderationModelDownloading = false;
    m_moderationDownloadEnabled = false;
    m_moderationCancelVisible = false;
    m_moderationProgressVisible = false;
    m_moderationProgressIndeterminate = false;
    m_moderationProgressValue = 0;
    m_moderationModelStatusText = trText("Built-in local safety checks are active.");

    const ChatModerationLockInfo info = ChatModerationLockStore::read();
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool locked = (info.untilUtcMs > nowMs)
                        && ChatModerationPolicy::isValidLockCategoryKey(info.categoryKey);
    if (info.untilUtcMs > 0 && info.untilUtcMs <= nowMs) {
        ChatModerationLockStore::clear();
    }
    m_torChatLocked = locked;
    m_torChatLockedUntilMs = locked ? info.untilUtcMs : 0;
    m_torChatLockedCategory = locked ? info.categoryKey : QString();
    m_torChatLockedUntilText = locked
                                   ? QLocale().toString(QDateTime::fromMSecsSinceEpoch(info.untilUtcMs),
                                                        QLocale::ShortFormat)
                                   : QString();

    m_torLockTimer.stop();
    if (locked) {
        const qint64 remaining = info.untilUtcMs - nowMs;
        m_torLockTimer.start(static_cast<int>(std::clamp<qint64>(remaining, 250, 24 * 60 * 60 * 1000)));
    }
    emit moderationStatusChanged();
}

void ProfileBridge::refreshTorDaemonStatusUi()
{
    TorDaemonManager* daemon = torDaemon();
    if (!daemon) {
        m_torInstalled = false;
        m_oneClickTorEnabled = false;
        m_updateTorEnabled = false;
        m_cancelTorVisible = false;
        m_stopTorEnabled = false;
        m_removeTorEnabled = false;
        m_torSetupProgressVisible = false;
        emit torStatusChanged();
        emit torProgressChanged();
        return;
    }

    const auto st = daemon->state();
    const bool busy = daemon->isBusy();
    const bool running = (st == TorDaemonManager::State::Running);
    const bool installed = daemon->isTorInstalled();

    m_torInstalled = installed;
    m_oneClickTorEnabled = !busy && !running;
    m_oneClickTorButtonText = installed ? trText("Start Tor") : trText("Set up & start Tor");
    m_updateTorEnabled = installed && !busy;
    m_cancelTorVisible = busy;
    m_stopTorEnabled = running;
    m_removeTorEnabled = installed && !busy;

    if (busy) {
        m_torSetupProgressVisible = true;
        const bool indeterminate = (st == TorDaemonManager::State::ResolvingRelease
                                    || st == TorDaemonManager::State::Verifying
                                    || st == TorDaemonManager::State::Extracting);
        m_torSetupProgressIndeterminate = indeterminate;
        m_torSetupProgressValue = indeterminate ? 0 : daemon->progressPercent();
    } else {
        m_torSetupProgressVisible = false;
    }

    const QString daemonStatus = daemon->statusMessage();
    if (!daemonStatus.isEmpty()) {
        if (!installed && !busy && daemonStatus.startsWith(QStringLiteral("Tor not installed yet"))) {
            m_torProbeStatusText = trText("Tor isn't set up yet.");
        } else {
            m_torProbeStatusText = daemonStatus;
        }
    }
    emit torStatusChanged();
    emit torProgressChanged();
}

void ProfileBridge::loadSettingsIntoUi()
{
    ensureConnected();
    m_locked = false;
    m_autoSaveTimer.stop();
    m_autoSaveError.clear();
    emit autoSaveErrorChanged();
    refreshModerationStatusUi();

    if (SettingsRepository* sr = settings()) {
        m_displayName = sr->displayName();

        const QString savedCountry = sr->helplineCountry().trimmed().toUpper();
        const bool explicitFlagPresent =
            !sr->getString(QStringLiteral("helpline_country_explicit"), QString()).isEmpty();
        const bool askedFlagPresent =
            !sr->getString(QStringLiteral("helpline_country_choice_asked"), QString()).isEmpty();
        const bool explicitChoice = sr->helplineCountryExplicitlyChosen();
        const bool hasSavedCountry = sr->hasHelplineCountryValue();
        const bool legacyAmbiguous =
            hasSavedCountry && !explicitFlagPresent && !askedFlagPresent;

        QString systemCountry = SupportBridge::systemHelplineCountryCode();
        if (!m_helplineCountryCodes.contains(systemCountry)) {
            systemCountry = m_helplineCountryCodes.contains(QStringLiteral("INTL"))
                                ? QStringLiteral("INTL")
                                : (m_helplineCountryCodes.isEmpty()
                                       ? QStringLiteral("US")
                                       : m_helplineCountryCodes.first());
        }

        if (explicitChoice && m_helplineCountryCodes.contains(savedCountry)) {
            m_helplineCountryCode = savedCountry;
            m_helplineCountryExplicit = true;
            m_helplineCountryPromptVisible = false;
            m_helplineCountryAsked = true;
        } else if (legacyAmbiguous) {
            m_helplineCountryCode = systemCountry;
            m_helplineCountryExplicit = false;
            m_helplineCountryPromptVisible = true;
            m_helplineCountryAsked = false;
        } else {
            m_helplineCountryCode = systemCountry;
            m_helplineCountryExplicit = false;
            m_helplineCountryPromptVisible = false;
            m_helplineCountryAsked = true;
        }

        m_dailyReminderEnabled = sr->dailyReminderEnabled();
        const QTime rt = QTime::fromString(sr->reminderTime(), QStringLiteral("HH:mm"));
        m_reminderTime = (rt.isValid() ? rt : QTime(20, 0)).toString(QStringLiteral("HH:mm"));
        const bool trayAvailable = m_app && m_app->trayAvailable();
        const bool minimizeSupported = !m_app || m_app->minimizeDetectionSupported();
        m_closeToTray = trayAvailable && sr->closeToTray();
        m_autoLockMinutes = std::clamp(sr->autoLockMinutes(), 1, 60);
        m_lockOnMinimize = minimizeSupported && sr->lockOnMinimize();
        m_reduceMotion = sr->getBool(QStringLiteral("reduce_motion"), false);
        m_onlineContentEnabled = sr->onlineContentEnabled();
        m_gameMoodTuningEnabled = sr->gameMoodTuningEnabled();
        m_aiEnabled = sr->aiEnabled();

        m_torChatEnabled = sr->torChatEnabled();
        if (m_torChatEnabled && !m_moderationModelInstalled) {
            m_torChatEnabled = false;
            sr->setTorChatEnabled(false);
        }
        m_torSocksHost = sr->torSocksHost();
        m_torSocksPort = sr->torSocksPort();
        m_torOnionHost = sr->torOnionHost();
        m_torOnionPort = sr->torOnionPort();
        m_torOnionUseTls = sr->torOnionUseTls();
    }

    if (VaultService* vs = vault()) {
        const VaultUiPrefs prefs = vs->readUiPrefs();
        m_themeMode = (prefs.theme == QLatin1String("light") || prefs.theme == QLatin1String("dark")
                       || prefs.theme == QLatin1String("system"))
                          ? prefs.theme
                          : QStringLiteral("system");
        m_textScale = std::clamp(prefs.textScale, 85, 150);
        m_languageCode = (prefs.language == QLatin1String("es") || prefs.language == QLatin1String("bn")
                          || prefs.language == QLatin1String("en"))
                             ? prefs.language
                             : QStringLiteral("en");
    }

    emit formChanged();
    refreshModerationStatusUi();
    refreshTorDaemonStatusUi();
}

void ProfileBridge::clearForLock()
{
    ++m_generation;
    m_locked = true;
    m_autoSaveTimer.stop();
    m_autoSaveError.clear();

    m_displayName.clear();
    m_themeMode = QStringLiteral("system");
    m_textScale = 100;
    m_languageCode = QStringLiteral("en");
    m_helplineCountryCode = QStringLiteral("US");
    m_helplineCountryExplicit = false;
    m_helplineCountryAsked = false;
    m_helplineCountryPromptVisible = false;
    m_dailyReminderEnabled = false;
    m_reminderTime = QStringLiteral("20:00");
    m_closeToTray = false;
    m_autoLockMinutes = 5;
    m_lockOnMinimize = false;
    m_reduceMotion = false;
    m_onlineContentEnabled = true;
    m_gameMoodTuningEnabled = true;
    m_aiEnabled = false;
    m_torChatEnabled = false;
    m_torSocksHost = QStringLiteral("127.0.0.1");
    m_torSocksPort = 9050;
    m_torOnionHost = defaultOnionHost();
    m_torOnionPort = defaultOnionPort();
    m_torOnionUseTls = false;
    m_torChatLocked = false;
    m_torChatLockedUntilMs = 0;
    m_torChatLockedCategory.clear();
    m_torChatLockedUntilText.clear();
    m_moderationModelInstalled = false;
    m_moderationModelDownloading = false;
    m_moderationModelStatusText.clear();
    m_moderationDownloadEnabled = false;
    m_moderationCancelVisible = false;
    m_moderationProgressVisible = false;
    m_moderationProgressIndeterminate = false;
    m_moderationProgressValue = 0;
    m_torLockTimer.stop();

    m_torInstalled = false;
    m_torProbeStatusText = trText("Ready to set up Tor for group chat.");
    m_testTorProxyEnabled = true;
    m_oneClickTorEnabled = false;
    m_oneClickTorButtonText = trText("Set up & start Tor");
    m_updateTorEnabled = false;
    m_cancelTorVisible = false;
    m_stopTorEnabled = false;
    m_removeTorEnabled = false;
    m_torSetupProgressVisible = false;
    m_torSetupProgressIndeterminate = false;
    m_torSetupProgressValue = 0;

    m_changePassphraseBusy = false;
    m_changePassphraseError.clear();
    m_wipeBusy = false;
    m_wipeError.clear();

    emit formChanged();
    emit moderationStatusChanged();
    emit torStatusChanged();
    emit torProgressChanged();
    emit changePassphraseStateChanged();
    emit wipeStateChanged();
    emit autoSaveErrorChanged();
}

bool ProfileBridge::saveGeneralSettings()
{
    return persistSettings(true);
}

bool ProfileBridge::persistSettings(bool announceSuccess)
{
    ensureConnected();
    if (m_locked) {
        return false;
    }

    const QString onionHost = m_torOnionHost.trimmed().toLower();
    if (m_torChatEnabled && !TorChatService::isValidOnionHost(onionHost)) {
        setAutoSaveError(trText("Enter a valid .onion relay address in Advanced, or reset defaults."));
        return false;
    }

    const QTime rt = QTime::fromString(m_reminderTime.trimmed(), QStringLiteral("HH:mm"));
    if (!rt.isValid()) {
        setAutoSaveError(trText("Enter the reminder time as HH:MM."));
        return false;
    }
    setAutoSaveError(QString());

    const QString reminderHHmm = rt.toString(QStringLiteral("HH:mm"));
    const int autoLock = std::clamp(m_autoLockMinutes, 1, 60);
    const int scale = std::clamp(m_textScale, 85, 150);

    VaultStore* batchStore = m_app ? &m_app->vaultService()->store() : nullptr;
    if (batchStore) {
        batchStore->beginBatch();
    }
    if (SettingsRepository* sr = settings()) {
        sr->setDisplayName(m_displayName.trimmed());
        sr->setHelplineCountry(m_helplineCountryCode);
        sr->setHelplineCountryExplicitFlag(m_helplineCountryExplicit);
        sr->setHelplineCountryPromptAnswered(true);
        sr->setDailyReminderEnabled(m_dailyReminderEnabled);
        sr->setReminderTime(reminderHHmm);
        sr->setCloseToTray(m_app && m_app->trayAvailable() && m_closeToTray);
        sr->setAutoLockMinutes(autoLock);
        sr->setLockOnMinimize((!m_app || m_app->minimizeDetectionSupported()) && m_lockOnMinimize);
        sr->setBool(QStringLiteral("reduce_motion"), m_reduceMotion);
        sr->setOnlineContentEnabled(m_onlineContentEnabled);
        sr->setGameMoodTuningEnabled(m_gameMoodTuningEnabled);
        sr->setAiEnabled(m_aiEnabled);
        sr->setTorChatEnabled(m_torChatEnabled);
        sr->setTorSocksHost(m_torSocksHost);
        sr->setTorSocksPort(m_torSocksPort);
        if (TorChatService::isValidOnionHost(onionHost)) {
            sr->setTorOnionHost(onionHost);
        }
        sr->setTorOnionPort(m_torOnionPort);
        sr->setTorOnionUseTls(m_torOnionUseTls);
    }
    if (batchStore) {
        batchStore->endBatch();
    }

    VaultUiPrefs prefs;
    prefs.theme = m_themeMode;
    prefs.textScale = scale;
    prefs.language = m_languageCode;
    if (VaultService* vs = vault()) {
        vs->updateUiPrefs(prefs);
    }
    if (m_app) {
        m_app->reloadUiPrefs();
    }
    if (IdleLockService* idle = idleLockService()) {
        idle->setTimeoutMinutes(autoLock);
        idle->setLockOnMinimize(m_lockOnMinimize);
    }
    if (ReminderService* reminder = reminderService()) {
        reminder->checkNow();
    }
    if (AIService* ai = aiService()) {
        ai->setEnabled(m_aiEnabled);
    }
    if (m_app) {
        m_app->syncRuntimeSettings();
    }

    refreshModerationStatusUi();
    refreshTorDaemonStatusUi();
    if (announceSuccess && m_app) {
        m_app->showBanner(trText("Your settings have been saved."));
    }
    return true;
}

void ProfileBridge::resetTorDefaults()
{
    m_torSocksHost = QStringLiteral("127.0.0.1");
    m_torSocksPort = 9050;
    m_torOnionHost = defaultOnionHost();
    m_torOnionPort = defaultOnionPort();
    m_torOnionUseTls = false;
    emit formChanged();
    scheduleAutoSave();
}

void ProfileBridge::testTorProxy()
{
    ensureConnected();
    const QString host = m_torSocksHost.trimmed().isEmpty()
                             ? QStringLiteral("127.0.0.1")
                             : m_torSocksHost.trimmed();
    const quint16 port = static_cast<quint16>(std::clamp(m_torSocksPort, 1, 65535));

    m_testTorProxyEnabled = false;
    m_torProbeStatusText = trText("Testing Tor SOCKS5 proxy at %1:%2…").arg(host).arg(port);
    emit torStatusChanged();

    const int gen = m_generation;
    auto* watcher = new QFutureWatcher<QPair<bool, QString>>(this);
    connect(watcher, &QFutureWatcher<QPair<bool, QString>>::finished, this, [this, watcher, gen]() {
        const auto res = watcher->result();
        watcher->deleteLater();
        if (gen != m_generation || m_locked) {
            return;
        }
        m_testTorProxyEnabled = true;
        m_torProbeStatusText = res.second;
        emit torStatusChanged();
    });

    watcher->setFuture(QtConcurrent::run([host, port]() -> QPair<bool, QString> {
        QString detail;
        if (TorChatService::probeTorSocksProxy(host, port, 1800, &detail)) {
            return {true, detail};
        }
        if ((host == QLatin1String("127.0.0.1") || host == QLatin1String("localhost"))
            && (port == 9050 || port == 9150)) {
            const quint16 alt = (port == 9050) ? 9150 : 9050;
            QString altDetail;
            if (TorChatService::probeTorSocksProxy(host, alt, 1800, &altDetail)) {
                return {true,
                        QCoreApplication::translate("ProfileWidget", "%1 (detected automatically on alternate Tor port %2).")
                            .arg(altDetail)
                            .arg(alt)};
            }
        }
        return {false, detail};
    }));
}

QString ProfileBridge::oneClickTorSetupConfirmationText() const
{
    return trText("Download and start Tor for group chat (~23 MB from torproject.org)?\n\n"
                  "Moodboost verifies the download, keeps Tor on this computer, "
                  "and turns on group chat when Tor is ready.");
}

void ProfileBridge::oneClickTorSetup()
{
    ensureConnected();
    TorDaemonManager* daemon = torDaemon();
    if (!daemon) {
        return;
    }
    const QString host = m_torSocksHost.trimmed().isEmpty()
                             ? QStringLiteral("127.0.0.1")
                             : m_torSocksHost.trimmed();
    const quint16 port = static_cast<quint16>(std::clamp(m_torSocksPort, 1, 65535));
    daemon->setupAndStartOneClick(host, port);
    refreshTorDaemonStatusUi();
}

void ProfileBridge::updateTor()
{
    ensureConnected();
    TorDaemonManager* daemon = torDaemon();
    if (!daemon) {
        return;
    }
    const QString host = m_torSocksHost.trimmed().isEmpty()
                             ? QStringLiteral("127.0.0.1")
                             : m_torSocksHost.trimmed();
    const quint16 port = static_cast<quint16>(std::clamp(m_torSocksPort, 1, 65535));
    daemon->updateToLatestOneClick(host, port);
    refreshTorDaemonStatusUi();
}

void ProfileBridge::cancelTorSetup()
{
    if (TorDaemonManager* daemon = torDaemon()) {
        daemon->cancelSetup();
    }
}

void ProfileBridge::stopTor()
{
    ensureConnected();
    if (TorDaemonManager* daemon = torDaemon()) {
        daemon->stopDaemon();
        refreshTorDaemonStatusUi();
    }
}

void ProfileBridge::removeTor()
{
    ensureConnected();
    TorDaemonManager* daemon = torDaemon();
    if (!daemon) {
        return;
    }
    QString err;
    if (!daemon->removeInstalledTor(&err)) {
        if (m_app) {
            m_app->showMessage(trText("Remove Failed"), err);
        }
    }
    refreshTorDaemonStatusUi();
}

QString ProfileBridge::downloadModerationModelConfirmationText() const
{
    return {};
}

void ProfileBridge::downloadModerationModel()
{
    ensureConnected();
    refreshModerationStatusUi();
}

void ProfileBridge::cancelModerationDownload()
{
    refreshModerationStatusUi();
}

void ProfileBridge::resetChangePassphraseState()
{
    if (m_changePassphraseBusy) {
        return;
    }
    if (!m_changePassphraseError.isEmpty()) {
        m_changePassphraseError.clear();
        emit changePassphraseStateChanged();
    }
}

void ProfileBridge::resetWipeState()
{
    if (m_wipeBusy) {
        return;
    }
    if (!m_wipeError.isEmpty()) {
        m_wipeError.clear();
        emit wipeStateChanged();
    }
}

void ProfileBridge::changePassphrase(PassphraseField* currentField,
                                     PassphraseField* newField,
                                     PassphraseField* confirmField)
{
    VaultService* vs = vault();
    if (!vs || !currentField || !newField || !confirmField || m_changePassphraseBusy) {
        return;
    }

    QString validationError;
    if (!currentField->hasText()) {
        validationError = trText("Missing Passphrase") + QStringLiteral("\n") + trText("Enter your current passphrase.");
    } else if (newField->length() < 10) {
        validationError = trText("Weak Passphrase") + QStringLiteral("\n")
                          + trText("New passphrase must be at least 10 characters.");
    } else if (!newField->equalsPassphrase(*confirmField)) {
        validationError = trText("Mismatch") + QStringLiteral("\n") + trText("New passphrases do not match.");
    }
    if (!validationError.isEmpty()) {
        m_changePassphraseError = validationError;
        emit changePassphraseStateChanged();
        return;
    }

    SecureByteBuffer curPass = currentField->takePassphrase();
    SecureByteBuffer newPass = newField->takePassphrase();
    confirmField->clear();

    m_changePassphraseBusy = true;
    m_changePassphraseError.clear();
    emit changePassphraseStateChanged();

    const int gen = m_generation;
    auto* watcher = new QFutureWatcher<VaultResult>(this);
    connect(watcher, &QFutureWatcher<VaultResult>::finished, this, [this, watcher, gen]() {
        const VaultResult r = watcher->result();
        watcher->deleteLater();
        if (gen != m_generation) {
            return;
        }
        m_changePassphraseBusy = false;
        if (r.ok()) {
            m_changePassphraseError.clear();
            emit changePassphraseStateChanged();
            emit passphraseChangeSucceeded();
            if (m_app) {
                m_app->showMessage(trText("Password Updated"),
                                   trText("Your password was changed safely."));
            }
        } else {
            m_changePassphraseError = trText("Couldn't change password") + QStringLiteral("\n") + r.errorMessage;
            emit changePassphraseStateChanged();
        }
    });

    watcher->setFuture(QtConcurrent::run([vs, curPass = std::move(curPass), newPass = std::move(newPass)]() mutable {
        VaultResult r = vs->changePassphrase(curPass, newPass);
        scrubMemory(curPass.data(), curPass.size());
        scrubMemory(newPass.data(), newPass.size());
        return r;
    }));
}

void ProfileBridge::secureWipe(PassphraseField* field, const QString& confirmationWord)
{
    VaultService* vs = vault();
    if (!vs || !field || m_wipeBusy) {
        return;
    }

    SecureByteBuffer pass = field->takePassphrase();
    const QString word = confirmationWord.trimmed();

    m_wipeBusy = true;
    m_wipeError.clear();
    emit wipeStateChanged();

    const int gen = m_generation;
    auto* watcher = new QFutureWatcher<VaultResult>(this);
    connect(watcher, &QFutureWatcher<VaultResult>::finished, this, [this, watcher, gen]() {
        const VaultResult r = watcher->result();
        watcher->deleteLater();
        if (gen != m_generation) {
            return;
        }
        m_wipeBusy = false;
        if (r.ok()) {
            m_wipeError.clear();
            emit wipeStateChanged();
            emit wipeSucceeded();
            if (m_app) {
                // secureWipe() already locked the vault. Clear the UI and route to
                // another journal's unlock screen if one exists, or first launch.
                m_app->showAfterJournalDeletion();
            }
        } else {
            m_wipeError = trText("Couldn't delete journal") + QStringLiteral("\n") + r.errorMessage;
            emit wipeStateChanged();
        }
    });

    watcher->setFuture(QtConcurrent::run([vs, pass = std::move(pass), word]() mutable {
        VaultResult r = vs->secureWipe(pass, word);
        scrubMemory(pass.data(), pass.size());
        return r;
    }));
}

} // namespace moodboost::qml
