// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class AIService;
class IdleLockService;
class ReminderService;
class SettingsRepository;
class TorDaemonManager;
class VaultService;
} // namespace moodboost

namespace moodboost::qml {

class MainBridge;
class PassphraseField;

/// QML bridge for Profile & Settings (replaces ProfileWidget).
/// Holds editable form values separately from persisted settings so
/// "Save All Settings" writes everything together.
class MOODBOOST_QML_API ProfileBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    // Profile & Appearance
    Q_PROPERTY(QString displayName READ displayName WRITE setDisplayName NOTIFY formChanged)
    Q_PROPERTY(QString themeMode READ themeMode WRITE setThemeMode NOTIFY formChanged)
    Q_PROPERTY(int themeIndex READ themeIndex WRITE setThemeIndex NOTIFY formChanged)
    Q_PROPERTY(int textScale READ textScale WRITE setTextScale NOTIFY formChanged)
    Q_PROPERTY(QString languageCode READ languageCode WRITE setLanguageCode NOTIFY formChanged)
    Q_PROPERTY(int languageIndex READ languageIndex WRITE setLanguageIndex NOTIFY formChanged)
    Q_PROPERTY(QString helplineCountryCode READ helplineCountryCode WRITE setHelplineCountryCode NOTIFY formChanged)
    Q_PROPERTY(int helplineCountryIndex READ helplineCountryIndex WRITE setHelplineCountryIndex NOTIFY formChanged)
    Q_PROPERTY(QStringList helplineCountries READ helplineCountries CONSTANT)

    // Reminders & Auto-Lock
    Q_PROPERTY(bool dailyReminderEnabled READ dailyReminderEnabled WRITE setDailyReminderEnabled NOTIFY formChanged)
    Q_PROPERTY(QString reminderTime READ reminderTime WRITE setReminderTime NOTIFY formChanged)
    Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY formChanged)
    Q_PROPERTY(int autoLockMinutes READ autoLockMinutes WRITE setAutoLockMinutes NOTIFY formChanged)
    Q_PROPERTY(bool lockOnMinimize READ lockOnMinimize WRITE setLockOnMinimize NOTIFY formChanged)
    Q_PROPERTY(bool reduceMotion READ reduceMotion WRITE setReduceMotion NOTIFY formChanged)

    // Content & Activities
    Q_PROPERTY(bool onlineContentEnabled READ onlineContentEnabled WRITE setOnlineContentEnabled NOTIFY formChanged)
    Q_PROPERTY(bool gameMoodTuningEnabled READ gameMoodTuningEnabled WRITE setGameMoodTuningEnabled NOTIFY formChanged)

    // Local AI Companion
    Q_PROPERTY(bool aiEnabled READ aiEnabled WRITE setAiEnabled NOTIFY formChanged)

    // Anonymous Group Chat over Tor
    Q_PROPERTY(bool torChatEnabled READ torChatEnabled WRITE setTorChatEnabled NOTIFY formChanged)
    Q_PROPERTY(QString torSocksHost READ torSocksHost WRITE setTorSocksHost NOTIFY formChanged)
    Q_PROPERTY(int torSocksPort READ torSocksPort WRITE setTorSocksPort NOTIFY formChanged)
    Q_PROPERTY(QString torOnionHost READ torOnionHost WRITE setTorOnionHost NOTIFY formChanged)
    Q_PROPERTY(int torOnionPort READ torOnionPort WRITE setTorOnionPort NOTIFY formChanged)
    Q_PROPERTY(bool torOnionUseTls READ torOnionUseTls WRITE setTorOnionUseTls NOTIFY formChanged)
    Q_PROPERTY(QString defaultOnionHost READ defaultOnionHost CONSTANT)
    Q_PROPERTY(int defaultOnionPort READ defaultOnionPort CONSTANT)
    Q_PROPERTY(QString channel READ channel CONSTANT)
    Q_PROPERTY(bool torInstalled READ torInstalled NOTIFY torStatusChanged)
    Q_PROPERTY(QString torProbeStatusText READ torProbeStatusText NOTIFY torStatusChanged)
    Q_PROPERTY(bool torChatLocked READ torChatLocked NOTIFY moderationStatusChanged)
    Q_PROPERTY(qint64 torChatLockedUntilMs READ torChatLockedUntilMs NOTIFY moderationStatusChanged)
    Q_PROPERTY(QString torChatLockedCategory READ torChatLockedCategory NOTIFY moderationStatusChanged)
    Q_PROPERTY(QString torChatLockedUntilText READ torChatLockedUntilText NOTIFY moderationStatusChanged)
    Q_PROPERTY(bool moderationModelInstalled READ moderationModelInstalled NOTIFY moderationStatusChanged)
    Q_PROPERTY(bool moderationModelDownloading READ moderationModelDownloading NOTIFY moderationStatusChanged)
    Q_PROPERTY(QString moderationModelStatusText READ moderationModelStatusText NOTIFY moderationStatusChanged)
    Q_PROPERTY(QString moderationModelDownloadInfo READ moderationModelDownloadInfo NOTIFY moderationStatusChanged)
    Q_PROPERTY(bool moderationDownloadEnabled READ moderationDownloadEnabled NOTIFY moderationStatusChanged)
    Q_PROPERTY(bool moderationCancelVisible READ moderationCancelVisible NOTIFY moderationStatusChanged)
    Q_PROPERTY(bool moderationProgressVisible READ moderationProgressVisible NOTIFY moderationStatusChanged)
    Q_PROPERTY(bool moderationProgressIndeterminate READ moderationProgressIndeterminate NOTIFY moderationStatusChanged)
    Q_PROPERTY(int moderationProgressValue READ moderationProgressValue NOTIFY moderationStatusChanged)
    Q_PROPERTY(bool testTorProxyEnabled READ testTorProxyEnabled NOTIFY torStatusChanged)
    Q_PROPERTY(bool oneClickTorEnabled READ oneClickTorEnabled NOTIFY torStatusChanged)
    Q_PROPERTY(QString oneClickTorButtonText READ oneClickTorButtonText NOTIFY torStatusChanged)
    Q_PROPERTY(bool updateTorEnabled READ updateTorEnabled NOTIFY torStatusChanged)
    Q_PROPERTY(bool cancelTorVisible READ cancelTorVisible NOTIFY torStatusChanged)
    Q_PROPERTY(bool stopTorEnabled READ stopTorEnabled NOTIFY torStatusChanged)
    Q_PROPERTY(bool removeTorEnabled READ removeTorEnabled NOTIFY torStatusChanged)
    Q_PROPERTY(bool torSetupProgressVisible READ torSetupProgressVisible NOTIFY torProgressChanged)
    Q_PROPERTY(bool torSetupProgressIndeterminate READ torSetupProgressIndeterminate NOTIFY torProgressChanged)
    Q_PROPERTY(int torSetupProgressValue READ torSetupProgressValue NOTIFY torProgressChanged)

    // Change passphrase dialog state
    Q_PROPERTY(bool changePassphraseBusy READ changePassphraseBusy NOTIFY changePassphraseStateChanged)
    Q_PROPERTY(QString changePassphraseError READ changePassphraseError NOTIFY changePassphraseStateChanged)

    // Secure wipe dialog state
    Q_PROPERTY(bool wipeBusy READ wipeBusy NOTIFY wipeStateChanged)
    Q_PROPERTY(QString wipeError READ wipeError NOTIFY wipeStateChanged)

    // Auto-save / helper state
    Q_PROPERTY(QString autoSaveError READ autoSaveError NOTIFY autoSaveErrorChanged)
    Q_PROPERTY(bool helplineCountryPromptVisible READ helplineCountryPromptVisible NOTIFY formChanged)

public:
    explicit ProfileBridge(MainBridge* app, QObject* parent = nullptr);

    // Form getters
    QString displayName() const { return m_displayName; }
    QString themeMode() const { return m_themeMode; }
    int themeIndex() const;
    int textScale() const { return m_textScale; }
    QString languageCode() const { return m_languageCode; }
    int languageIndex() const;
    QString helplineCountryCode() const { return m_helplineCountryCode; }
    int helplineCountryIndex() const;
    QStringList helplineCountries() const { return m_helplineCountryLabels; }
    bool dailyReminderEnabled() const { return m_dailyReminderEnabled; }
    QString reminderTime() const { return m_reminderTime; }
    bool closeToTray() const { return m_closeToTray; }
    int autoLockMinutes() const { return m_autoLockMinutes; }
    bool lockOnMinimize() const { return m_lockOnMinimize; }
    bool reduceMotion() const { return m_reduceMotion; }
    bool onlineContentEnabled() const { return m_onlineContentEnabled; }
    bool gameMoodTuningEnabled() const { return m_gameMoodTuningEnabled; }
    bool aiEnabled() const { return m_aiEnabled; }
    bool torChatEnabled() const { return m_torChatEnabled; }
    QString torSocksHost() const { return m_torSocksHost; }
    int torSocksPort() const { return m_torSocksPort; }
    QString torOnionHost() const { return m_torOnionHost; }
    int torOnionPort() const { return m_torOnionPort; }
    bool torOnionUseTls() const { return m_torOnionUseTls; }
    QString defaultOnionHost() const;
    int defaultOnionPort() const;
    QString channel() const;


    // Tor daemon status getters
    bool torInstalled() const { return m_torInstalled; }
    QString torProbeStatusText() const { return m_torProbeStatusText; }
    bool torChatLocked() const { return m_torChatLocked; }
    qint64 torChatLockedUntilMs() const { return m_torChatLockedUntilMs; }
    QString torChatLockedCategory() const { return m_torChatLockedCategory; }
    QString torChatLockedUntilText() const { return m_torChatLockedUntilText; }
    bool moderationModelInstalled() const { return m_moderationModelInstalled; }
    bool moderationModelDownloading() const { return m_moderationModelDownloading; }
    QString moderationModelStatusText() const { return m_moderationModelStatusText; }
    QString moderationModelDownloadInfo() const;
    bool moderationDownloadEnabled() const { return m_moderationDownloadEnabled; }
    bool moderationCancelVisible() const { return m_moderationCancelVisible; }
    bool moderationProgressVisible() const { return m_moderationProgressVisible; }
    bool moderationProgressIndeterminate() const { return m_moderationProgressIndeterminate; }
    int moderationProgressValue() const { return m_moderationProgressValue; }
    bool testTorProxyEnabled() const { return m_testTorProxyEnabled; }
    bool oneClickTorEnabled() const { return m_oneClickTorEnabled; }
    QString oneClickTorButtonText() const { return m_oneClickTorButtonText; }
    bool updateTorEnabled() const { return m_updateTorEnabled; }
    bool cancelTorVisible() const { return m_cancelTorVisible; }
    bool stopTorEnabled() const { return m_stopTorEnabled; }
    bool removeTorEnabled() const { return m_removeTorEnabled; }
    bool torSetupProgressVisible() const { return m_torSetupProgressVisible; }
    bool torSetupProgressIndeterminate() const { return m_torSetupProgressIndeterminate; }
    int torSetupProgressValue() const { return m_torSetupProgressValue; }

    // Dialog state getters
    bool changePassphraseBusy() const { return m_changePassphraseBusy; }
    QString changePassphraseError() const { return m_changePassphraseError; }
    bool wipeBusy() const { return m_wipeBusy; }
    QString wipeError() const { return m_wipeError; }
    QString autoSaveError() const { return m_autoSaveError; }
    bool helplineCountryPromptVisible() const { return m_helplineCountryPromptVisible; }

    // Form setters (called by QML bindings)
    void setDisplayName(const QString& value);
    void setThemeMode(const QString& value);
    void setThemeIndex(int index);
    void setTextScale(int value);
    void setLanguageCode(const QString& value);
    void setLanguageIndex(int index);
    void setHelplineCountryCode(const QString& value);
    void setHelplineCountryIndex(int index);
    void setDailyReminderEnabled(bool value);
    void setReminderTime(const QString& value);
    void setCloseToTray(bool value);
    void setAutoLockMinutes(int value);
    void setLockOnMinimize(bool value);
    void setReduceMotion(bool value);
    void setOnlineContentEnabled(bool value);
    void setGameMoodTuningEnabled(bool value);
    void setAiEnabled(bool value);
    void setTorChatEnabled(bool value);
    void setTorSocksHost(const QString& value);
    void setTorSocksPort(int value);
    void setTorOnionHost(const QString& value);
    void setTorOnionPort(int value);
    void setTorOnionUseTls(bool value);

    // Lifecycle
    Q_INVOKABLE void loadSettingsIntoUi();
    Q_INVOKABLE void clearForLock();

    // General settings
    Q_INVOKABLE bool saveGeneralSettings();
    Q_INVOKABLE void resetTorDefaults();
    Q_INVOKABLE void acceptHelplineCountryPrompt(int index);
    Q_INVOKABLE void dismissHelplineCountryPrompt();

    // Tor daemon controls
    Q_INVOKABLE void testTorProxy();
    Q_INVOKABLE QString oneClickTorSetupConfirmationText() const;
    Q_INVOKABLE void oneClickTorSetup();
    Q_INVOKABLE void updateTor();
    Q_INVOKABLE void cancelTorSetup();
    Q_INVOKABLE void stopTor();
    Q_INVOKABLE void removeTor();

    // Local safety model controls for group chat
    Q_INVOKABLE QString downloadModerationModelConfirmationText() const;
    Q_INVOKABLE void downloadModerationModel();
    Q_INVOKABLE void cancelModerationDownload();

    // Security dialogs
    Q_INVOKABLE void resetChangePassphraseState();
    Q_INVOKABLE void resetWipeState();
    Q_INVOKABLE void changePassphrase(PassphraseField* currentField,
                                      PassphraseField* newField,
                                      PassphraseField* confirmField);
    Q_INVOKABLE void secureWipe(PassphraseField* field, const QString& confirmationWord);

signals:
    void formChanged();
    void torStatusChanged();
    void torProgressChanged();
    void moderationStatusChanged();
    void changePassphraseStateChanged();
    void passphraseChangeSucceeded();
    void wipeStateChanged();
    void wipeSucceeded();
    void autoSaveErrorChanged();

private:
    SettingsRepository* settings() const;
    VaultService* vault() const;
    TorDaemonManager* torDaemon() const;
    AIService* aiService() const;
    IdleLockService* idleLockService() const;
    ReminderService* reminderService() const;

    void ensureConnected();
    void loadHelplineCountries();
    void refreshModerationStatusUi();
    void refreshTorDaemonStatusUi();
    void scheduleAutoSave();
    bool persistSettings(bool announceSuccess);
    void setAutoSaveError(const QString& error);

    MainBridge* m_app = nullptr;

    // Form state
    QString m_displayName;
    QString m_themeMode = QStringLiteral("system");
    int m_textScale = 100;
    QString m_languageCode = QStringLiteral("en");
    QString m_helplineCountryCode = QStringLiteral("US");
    QStringList m_helplineCountryCodes;
    QStringList m_helplineCountryLabels;
    bool m_dailyReminderEnabled = false;
    QString m_reminderTime = QStringLiteral("20:00");
    bool m_closeToTray = false;
    int m_autoLockMinutes = 5;
    bool m_lockOnMinimize = false;
    bool m_reduceMotion = false;
    bool m_onlineContentEnabled = true;
    bool m_gameMoodTuningEnabled = true;
    bool m_aiEnabled = false;
    bool m_torChatEnabled = false;
    QString m_torSocksHost = QStringLiteral("127.0.0.1");
    int m_torSocksPort = 9050;
    QString m_torOnionHost;
    int m_torOnionPort = 6667;
    bool m_torOnionUseTls = false;
    bool m_torChatLocked = false;
    qint64 m_torChatLockedUntilMs = 0;
    QString m_torChatLockedCategory;
    QString m_torChatLockedUntilText;
    bool m_moderationModelInstalled = false;
    bool m_moderationModelDownloading = false;
    QString m_moderationModelStatusText;
    bool m_moderationDownloadEnabled = false;
    bool m_moderationCancelVisible = false;
    bool m_moderationProgressVisible = false;
    bool m_moderationProgressIndeterminate = false;
    int m_moderationProgressValue = 0;
    QTimer m_torLockTimer;

    // Tor daemon status
    bool m_torInstalled = false;
    QString m_torProbeStatusText;
    bool m_testTorProxyEnabled = true;
    bool m_oneClickTorEnabled = false;
    QString m_oneClickTorButtonText;
    bool m_updateTorEnabled = false;
    bool m_cancelTorVisible = false;
    bool m_stopTorEnabled = false;
    bool m_removeTorEnabled = false;
    bool m_torSetupProgressVisible = false;
    bool m_torSetupProgressIndeterminate = false;
    int m_torSetupProgressValue = 0;

    // Dialog state
    bool m_changePassphraseBusy = false;
    QString m_changePassphraseError;
    bool m_wipeBusy = false;
    QString m_wipeError;

    // Auto-save and one-time helpline prompt state
    QTimer m_autoSaveTimer;
    QString m_autoSaveError;
    bool m_helplineCountryExplicit = false;
    bool m_helplineCountryAsked = false;
    bool m_helplineCountryPromptVisible = false;

    bool m_locked = true;
    int m_generation = 0;

    TorDaemonManager* m_connectedTorDaemon = nullptr;
    QObject* m_connectedTorChatBridge = nullptr;
    QVector<QMetaObject::Connection> m_torConns;
    QMetaObject::Connection m_torChatBridgeConn;
};

} // namespace moodboost::qml
