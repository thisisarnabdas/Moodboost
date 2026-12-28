// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "services/TorChatService.h"
#include "services/TorDaemonManager.h"

#include <QAbstractListModel>
#include <QHash>
#include <QMetaObject>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class SettingsRepository;
class TorDaemonManager;
}

namespace moodboost::chatguard {
class ChatModerator;
}

namespace moodboost::qml {

class MainBridge;

/// In-memory transcript model for TorChatPage (max 500 messages, zero disk).
/// Exposes roles: kind (int), kindName ("user" | "other" | "system" | "hidden"),
/// sender, content, timestamp and timeText ("HH:mm").
class TorChatMessageModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        KindRole = Qt::UserRole + 1,
        KindNameRole,
        SenderRole,
        ContentRole,
        TimestampRole,
        TimeTextRole
    };

    explicit TorChatMessageModel(QObject* parent = nullptr);

    void appendMessage(const TorChatMessage& msg);
    void removeMessagesFromSender(const QString& sender);
    void clear();

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<TorChatMessage> m_messages;
};

/// QML bridge for the Anonymous Group Chat (Tor) screen.
/// All message text passes the local built-in classifier before it is sent or
/// displayed; no message contents are stored on disk.
class MOODBOOST_QML_API TorChatBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QString channel READ channel CONSTANT)
    Q_PROPERTY(bool torChatEnabled READ torChatEnabled NOTIFY torChatEnabledChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QString nickname READ nickname NOTIFY nicknameChanged)
    Q_PROPERTY(QString connectButtonText READ connectButtonText NOTIFY stateChanged)
    Q_PROPERTY(bool joined READ joined NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(QStringList participants READ participants NOTIFY participantsChanged)
    Q_PROPERTY(bool crisisSupportVisible READ crisisSupportVisible NOTIFY crisisSupportVisibleChanged)
    Q_PROPERTY(bool errorVisible READ errorVisible NOTIFY bannerChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY bannerChanged)
    Q_PROPERTY(bool progressVisible READ progressVisible NOTIFY bannerChanged)
    Q_PROPERTY(bool progressIndeterminate READ progressIndeterminate NOTIFY bannerChanged)
    Q_PROPERTY(int progressValue READ progressValue NOTIFY bannerChanged)
    Q_PROPERTY(QString oneClickTorButtonText READ oneClickTorButtonText NOTIFY bannerChanged)
    Q_PROPERTY(QAbstractListModel* messagesModel READ messagesModel CONSTANT)

    // Local moderation / built-in check readiness / persistent 7-day lock state.
    Q_PROPERTY(bool moderationModelReady READ moderationModelReady NOTIFY moderationStateChanged)
    Q_PROPERTY(bool moderationBusy READ moderationBusy NOTIFY moderationStateChanged)
    Q_PROPERTY(bool chatLocked READ chatLocked NOTIFY moderationStateChanged)
    Q_PROPERTY(qint64 chatLockedUntilMs READ chatLockedUntilMs NOTIFY moderationStateChanged)
    Q_PROPERTY(QString chatLockedCategory READ chatLockedCategory NOTIFY moderationStateChanged)
    Q_PROPERTY(QString chatLockedUntilText READ chatLockedUntilText NOTIFY moderationStateChanged)
    Q_PROPERTY(QString moderationNoticeText READ moderationNoticeText NOTIFY moderationStateChanged)
    Q_PROPERTY(QStringList mutedSenders READ mutedSenders NOTIFY localBlockStateChanged)
    Q_PROPERTY(QStringList blockedSenders READ blockedSenders NOTIFY localBlockStateChanged)

public:
    explicit TorChatBridge(MainBridge* app, QObject* parent = nullptr);

    QString channel() const;
    bool torChatEnabled() const;
    QString statusText() const { return m_statusText; }
    QString nickname() const;
    QString connectButtonText() const { return m_connectButtonText; }
    bool joined() const { return m_joined; }
    bool busy() const { return m_busy; }
    QStringList participants() const { return m_participants; }
    bool crisisSupportVisible() const { return m_crisisSupportVisible; }
    bool errorVisible() const { return m_errorVisible; }
    QString errorText() const { return m_errorText; }
    bool progressVisible() const { return m_progressVisible; }
    bool progressIndeterminate() const { return m_progressIndeterminate; }
    int progressValue() const { return m_progressValue; }
    QString oneClickTorButtonText() const { return m_oneClickTorButtonText; }
    QAbstractListModel* messagesModel() { return &m_messageModel; }

    bool moderationModelReady() const { return m_moderationModelReady; }
    bool moderationBusy() const { return m_moderationBusy; }
    bool chatLocked() const { return m_chatLocked; }
    qint64 chatLockedUntilMs() const { return m_chatLockedUntilMs; }
    QString chatLockedCategory() const { return m_chatLockedCategory; }
    QString chatLockedUntilText() const { return m_chatLockedUntilText; }
    QString moderationNoticeText() const { return m_moderationNoticeText; }
    QStringList mutedSenders() const { return m_mutedSenders; }
    QStringList blockedSenders() const { return m_blockedSenders; }

    Q_INVOKABLE void onViewActivated();
    Q_INVOKABLE void toggleConnection();
    Q_INVOKABLE void oneClickTorSetup();
    Q_INVOKABLE void cancelTorSetup();
    Q_INVOKABLE void rotateAlias();
    Q_INVOKABLE void clearMessages();
    Q_INVOKABLE bool sendMessage(const QString& text);
    Q_INVOKABLE void clearForLock();

    Q_INVOKABLE void dismissModerationNotice();
    Q_INVOKABLE bool isSenderMuted(const QString& sender) const;
    Q_INVOKABLE bool isSenderBlocked(const QString& sender) const;
    Q_INVOKABLE void muteSender(const QString& sender);
    Q_INVOKABLE void unmuteSender(const QString& sender);
    Q_INVOKABLE void blockSender(const QString& sender);
    Q_INVOKABLE void unblockSender(const QString& sender);
    Q_INVOKABLE void onModelStateChanged();

signals:
    void torChatEnabledChanged();
    void stateChanged();
    void nicknameChanged();
    void participantsChanged();
    void crisisSupportVisibleChanged();
    void bannerChanged();
    void messagesChanged();
    void moderationStateChanged();
    void localBlockStateChanged();

private:
    struct PendingIncoming {
        TorChatMessage message;
    };

    SettingsRepository* settings() const;
    TorDaemonManager* daemonManager() const;
    TorChatService* chatService() const;
    chatguard::ChatModerator* chatModerator() const;

    void ensureConnected();
    void connectUsingSettings();
    void updateControlsForState(TorChatService::ConnectionState state, const QString& detail);
    void updateParticipants(const QStringList& list);
    void applyParticipantFilter();
    void updateDaemonUiFromState();
    void onDaemonStateChanged(TorDaemonManager::State state, const QString& detail);
    void onServiceMessage(const TorChatMessage& message);
    void onIncomingPeerMessage(const TorChatMessage& message);
    void onModerationFinished(quint64 requestId,
                              int action,
                              float score,
                              int stageUsed,
                              const QString& reason,
                              qint64 elapsedMicros);
    void onModerationFailed(quint64 requestId, const QString& errorCode);
    void onModerationCancelled(quint64 requestId);
    void handleOutgoingResult(int action, const QString& reason);
    void handleIncomingResult(const TorChatMessage& message, int action, const QString& reason);
    void handleModerationFailure(const QString& errorCode);
    void imposeChatLock(const QString& categoryKey);
    void refreshLockState();
    void cancelPendingChecks();
    void loadLocalModerationLists();
    void saveLocalModerationLists();
    void setModerationNotice(const QString& text);
    void hideIncomingMessage(const TorChatMessage& message, const QString& hiddenText);
    bool crisisPhraseDetected(const QString& text) const;
    static QString errorTextForCode(const QString& errorCode);
    static bool containsSender(const QStringList& list, const QString& sender);
    static bool removeSender(QStringList& list, const QString& sender);
    static bool addSender(QStringList& list, const QString& sender);

    MainBridge* m_app = nullptr;
    TorChatMessageModel m_messageModel;
    QStringList m_participants;
    QStringList m_allParticipants;
    QString m_nickname;
    QString m_statusText;
    QString m_connectButtonText;
    QString m_errorText;
    QString m_oneClickTorButtonText;
    bool m_joined = false;
    bool m_busy = false;
    bool m_crisisSupportVisible = false;
    bool m_errorVisible = false;
    bool m_progressVisible = false;
    bool m_progressIndeterminate = false;
    int m_progressValue = 0;
    bool m_connectAfterTorReady = false;

    // Moderation runtime / lock state.
    bool m_moderationModelReady = false;
    bool m_moderationBusy = false;
    bool m_chatLocked = false;
    qint64 m_chatLockedUntilMs = 0;
    QString m_chatLockedCategory;
    QString m_chatLockedUntilText;
    QString m_moderationNoticeText;
    QTimer m_lockTimer;
    QStringList m_mutedSenders;
    QStringList m_blockedSenders;
    bool m_localListsLoaded = false;
    quint64 m_moderationEpoch = 1;
    quint64 m_pendingOutgoingRequest = 0;
    QString m_pendingOutgoingText;
    QHash<quint64, PendingIncoming> m_pendingIncoming;

    SettingsRepository* m_settingsRepo = nullptr;
    TorChatService* m_torChatService = nullptr;
    TorDaemonManager* m_torDaemonManager = nullptr;
    chatguard::ChatModerator* m_chatModerator = nullptr;
    QMetaObject::Connection m_settingsConn;
    QVector<QMetaObject::Connection> m_serviceConns;
    QVector<QMetaObject::Connection> m_daemonConns;
    QVector<QMetaObject::Connection> m_moderationConns;
};

} // namespace moodboost::qml
