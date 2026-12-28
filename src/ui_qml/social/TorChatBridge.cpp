// SPDX-License-Identifier: GPL-3.0-or-later
#include "social/TorChatBridge.h"

#include "ai/ChatModeration.h"
#include "ai/SafetyFilter.h"
#include "qml/ChatModerator.h"
#include "repositories/SettingsRepository.h"
#include "services/TorDaemonManager.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QMetaObject>
#include <algorithm>

namespace moodboost::qml {

namespace {

constexpr int kMaxTranscriptMessages = 500;

QString trText(const char* text)
{
    return QCoreApplication::translate("TorChatWidget", text);
}

bool crisisPhraseDetected(const QString& text)
{
    static const SafetyFilter filter;
    return filter.detectCrisis(text);
}

QStringList readSenderList(SettingsRepository* repo, const QString& key)
{
    QStringList out;
    if (!repo) {
        return out;
    }
    const QByteArray raw = repo->getString(key).toUtf8();
    if (raw.isEmpty()) {
        return out;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isArray()) {
        return out;
    }
    const QJsonArray arr = doc.array();
    for (const QJsonValue& value : arr) {
        const QString sender = value.toString().trimmed();
        if (!sender.isEmpty() && !out.contains(sender, Qt::CaseInsensitive)) {
            out.append(sender);
        }
    }
    return out;
}

void writeSenderList(SettingsRepository* repo, const QString& key, const QStringList& list)
{
    if (!repo) {
        return;
    }
    QJsonArray arr;
    for (const QString& sender : list) {
        if (!sender.trimmed().isEmpty()) {
            arr.append(sender.trimmed());
        }
    }
    repo->setString(key, QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
}

} // namespace

// ---------------------------------------------------------------------------
// TorChatMessageModel
// ---------------------------------------------------------------------------

TorChatMessageModel::TorChatMessageModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

void TorChatMessageModel::appendMessage(const TorChatMessage& msg)
{
    if (m_messages.size() >= kMaxTranscriptMessages) {
        beginRemoveRows(QModelIndex(), 0, 0);
        m_messages.removeFirst();
        endRemoveRows();
    }
    const int row = static_cast<int>(m_messages.size());
    beginInsertRows(QModelIndex(), row, row);
    m_messages.append(msg);
    endInsertRows();
}

void TorChatMessageModel::removeMessagesFromSender(const QString& sender)
{
    if (sender.trimmed().isEmpty()) {
        return;
    }
    bool changed = false;
    QVector<TorChatMessage> kept;
    kept.reserve(m_messages.size());
    for (const TorChatMessage& msg : m_messages) {
        const bool removableKind = (msg.kind == TorChatMessage::Kind::Peer
                                    || msg.kind == TorChatMessage::Kind::Hidden);
        if (removableKind && msg.sender.compare(sender, Qt::CaseInsensitive) == 0) {
            changed = true;
            continue;
        }
        kept.append(msg);
    }
    if (!changed) {
        return;
    }
    beginResetModel();
    m_messages = std::move(kept);
    endResetModel();
}

void TorChatMessageModel::clear()
{
    beginResetModel();
    m_messages.clear();
    endResetModel();
}

int TorChatMessageModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_messages.size());
}

QVariant TorChatMessageModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_messages.size()) {
        return {};
    }
    const TorChatMessage& msg = m_messages.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case ContentRole:
        return msg.content;
    case KindRole:
        return static_cast<int>(msg.kind);
    case KindNameRole:
        switch (msg.kind) {
        case TorChatMessage::Kind::Self:
            return QStringLiteral("user");
        case TorChatMessage::Kind::System:
            return QStringLiteral("system");
        case TorChatMessage::Kind::Hidden:
            return QStringLiteral("hidden");
        case TorChatMessage::Kind::Peer:
        default:
            return QStringLiteral("other");
        }
    case SenderRole:
        return msg.sender;
    case TimestampRole:
        return msg.timestampMs;
    case TimeTextRole:
        return msg.timestampMs > 0
                   ? QDateTime::fromMSecsSinceEpoch(msg.timestampMs).toLocalTime().toString(QStringLiteral("HH:mm"))
                   : QString();
    default:
        return {};
    }
}

QHash<int, QByteArray> TorChatMessageModel::roleNames() const
{
    static const QHash<int, QByteArray> roles{
        {KindRole, "kind"},
        {KindNameRole, "kindName"},
        {SenderRole, "sender"},
        {ContentRole, "content"},
        {TimestampRole, "timestamp"},
        {TimeTextRole, "timeText"},
    };
    return roles;
}

// ---------------------------------------------------------------------------
// TorChatBridge
// ---------------------------------------------------------------------------

TorChatBridge::TorChatBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
    m_statusText = trText("Status: Disconnected");
    m_connectButtonText = trText("Connect via Tor");
    m_oneClickTorButtonText = trText("1-Click Setup & Start Tor");

    m_lockTimer.setSingleShot(true);
    connect(&m_lockTimer, &QTimer::timeout, this, [this]() {
        refreshLockState();
        emit moderationStateChanged();
    });

    ensureConnected();
}

SettingsRepository* TorChatBridge::settings() const
{
    return m_app ? m_app->settingsRepository() : nullptr;
}

TorDaemonManager* TorChatBridge::daemonManager() const
{
    return m_app ? m_app->torDaemonManager() : nullptr;
}

TorChatService* TorChatBridge::chatService() const
{
    return m_app ? m_app->torChatService() : nullptr;
}

chatguard::ChatModerator* TorChatBridge::chatModerator() const
{
    return m_app ? m_app->chatModerator() : nullptr;
}

QString TorChatBridge::channel() const
{
    return TorChatService::fixedChannel();
}

bool TorChatBridge::torChatEnabled() const
{
    const SettingsRepository* repo = settings();
    return repo && repo->torChatEnabled();
}

QString TorChatBridge::nickname() const
{
    return m_nickname.isEmpty() ? trText("Anonymous") : m_nickname;
}

void TorChatBridge::ensureConnected()
{
    if (!m_app) {
        return;
    }

    SettingsRepository* sr = m_app->settingsRepository();
    if (m_settingsRepo != sr) {
        if (m_settingsConn) {
            QObject::disconnect(m_settingsConn);
            m_settingsConn = {};
        }
        m_settingsRepo = sr;
        m_localListsLoaded = false;
    }
    if (sr && !m_settingsConn) {
        m_settingsConn = connect(sr, &SettingsRepository::settingChanged, this,
                                 [this](const QString& key) {
                                     if (key == QStringLiteral("tor_chat_enabled")) {
                                         emit torChatEnabledChanged();
                                     }
                                 });
    }
    if (m_settingsRepo && !m_localListsLoaded) {
        loadLocalModerationLists();
    }

    TorChatService* svc = m_app->torChatService();
    if (m_torChatService != svc) {
        for (const QMetaObject::Connection& conn : m_serviceConns) {
            QObject::disconnect(conn);
        }
        m_serviceConns.clear();
        m_torChatService = svc;
        if (svc) {
            m_serviceConns.append(connect(svc, &TorChatService::stateChanged, this,
                                          [this](TorChatService::ConnectionState state,
                                                 const QString& detail) {
                                              updateControlsForState(state, detail);
                                          }));
            m_serviceConns.append(connect(svc, &TorChatService::nicknameChanged, this,
                                          [this](const QString& nick) {
                                              m_nickname = nick;
                                              emit nicknameChanged();
                                              if (TorChatService* service = chatService()) {
                                                  updateParticipants(service->participants());
                                              }
                                          }));
            m_serviceConns.append(connect(svc, &TorChatService::messageReceived, this,
                                          [this](const TorChatMessage& msg) {
                                              onServiceMessage(msg);
                                          }));
            m_serviceConns.append(connect(svc, &TorChatService::participantsChanged, this,
                                          [this](const QStringList& list) {
                                              updateParticipants(list);
                                          }));
        }
    }

    TorDaemonManager* daemon = m_app->torDaemonManager();
    if (m_torDaemonManager != daemon) {
        for (const QMetaObject::Connection& conn : m_daemonConns) {
            QObject::disconnect(conn);
        }
        m_daemonConns.clear();
        m_torDaemonManager = daemon;
        if (daemon) {
            m_daemonConns.append(connect(daemon, &TorDaemonManager::stateChanged, this,
                                         [this](TorDaemonManager::State state,
                                                const QString& detail) {
                                             onDaemonStateChanged(state, detail);
                                         }));
            m_daemonConns.append(connect(daemon, &TorDaemonManager::progressChanged, this,
                                         [this](int pct, const QString& detail) {
                                             Q_UNUSED(detail);
                                             m_progressIndeterminate = false;
                                             m_progressValue = pct;
                                             emit bannerChanged();
                                         }));
            m_daemonConns.append(connect(daemon, &TorDaemonManager::torReady, this,
                                         [this](const QString&, quint16 activePort) {
                                             if (SettingsRepository* sr2 = settings()) {
                                                 if (sr2->torSocksPort() != activePort) {
                                                     sr2->setTorSocksPort(activePort);
                                                 }
                                             }
                                             m_progressVisible = false;
                                             emit bannerChanged();
                                             if (m_connectAfterTorReady) {
                                                 m_connectAfterTorReady = false;
                                                 connectUsingSettings();
                                             }
                                         }));
            m_daemonConns.append(connect(daemon, &TorDaemonManager::setupFailed, this,
                                         [this](const QString& err) {
                                             m_connectAfterTorReady = false;
                                             m_progressVisible = false;
                                             m_errorText = err;
                                             m_errorVisible = true;
                                             emit bannerChanged();
                                         }));
        }
    }

    chatguard::ChatModerator* mod = m_app->chatModerator();
    if (m_chatModerator != mod) {
        for (const QMetaObject::Connection& conn : m_moderationConns) {
            QObject::disconnect(conn);
        }
        m_moderationConns.clear();
        m_chatModerator = mod;
        if (mod) {
            m_moderationConns.append(connect(mod, &chatguard::ChatModerator::moderationFinished,
                                             this, &TorChatBridge::onModerationFinished));
            m_moderationConns.append(connect(mod, &chatguard::ChatModerator::moderationFailed,
                                             this, &TorChatBridge::onModerationFailed));
            m_moderationConns.append(connect(mod, &chatguard::ChatModerator::moderationCancelled,
                                             this, &TorChatBridge::onModerationCancelled));
        }
        const bool ready = mod && mod->isReady();
        if (m_moderationModelReady != ready) {
            m_moderationModelReady = ready;
            emit moderationStateChanged();
        }
    }
}

void TorChatBridge::loadLocalModerationLists()
{
    SettingsRepository* repo = settings();
    if (!repo) {
        return;
    }
    m_mutedSenders = readSenderList(repo, QStringLiteral("tor_chat_muted_senders"));
    m_blockedSenders = readSenderList(repo, QStringLiteral("tor_chat_blocked_senders"));
    m_localListsLoaded = true;
    emit localBlockStateChanged();
}

void TorChatBridge::saveLocalModerationLists()
{
    SettingsRepository* repo = settings();
    if (!repo) {
        return;
    }
    writeSenderList(repo, QStringLiteral("tor_chat_muted_senders"), m_mutedSenders);
    writeSenderList(repo, QStringLiteral("tor_chat_blocked_senders"), m_blockedSenders);
}

bool TorChatBridge::containsSender(const QStringList& list, const QString& sender)
{
    const QString clean = sender.trimmed();
    if (clean.isEmpty()) {
        return false;
    }
    for (const QString& entry : list) {
        if (entry.compare(clean, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

bool TorChatBridge::removeSender(QStringList& list, const QString& sender)
{
    const QString clean = sender.trimmed();
    if (clean.isEmpty()) {
        return false;
    }
    for (int i = list.size() - 1; i >= 0; --i) {
        if (list.at(i).compare(clean, Qt::CaseInsensitive) == 0) {
            list.removeAt(i);
            return true;
        }
    }
    return false;
}

bool TorChatBridge::addSender(QStringList& list, const QString& sender)
{
    const QString clean = sender.trimmed();
    if (clean.isEmpty() || containsSender(list, clean)) {
        return false;
    }
    list.append(clean);
    return true;
}

bool TorChatBridge::isSenderMuted(const QString& sender) const
{
    return containsSender(m_mutedSenders, sender);
}

bool TorChatBridge::isSenderBlocked(const QString& sender) const
{
    return containsSender(m_blockedSenders, sender);
}

void TorChatBridge::muteSender(const QString& sender)
{
    const QString clean = sender.trimmed();
    if (clean.isEmpty() || clean.compare(nickname(), Qt::CaseInsensitive) == 0) {
        return;
    }
    if (!addSender(m_mutedSenders, clean)) {
        return;
    }
    saveLocalModerationLists();
    emit localBlockStateChanged();
}

void TorChatBridge::unmuteSender(const QString& sender)
{
    if (!removeSender(m_mutedSenders, sender)) {
        return;
    }
    saveLocalModerationLists();
    emit localBlockStateChanged();
}

void TorChatBridge::blockSender(const QString& sender)
{
    const QString clean = sender.trimmed();
    if (clean.isEmpty() || clean.compare(nickname(), Qt::CaseInsensitive) == 0) {
        return;
    }
    if (!addSender(m_blockedSenders, clean)) {
        return;
    }
    saveLocalModerationLists();
    m_messageModel.removeMessagesFromSender(clean);
    applyParticipantFilter();
    emit messagesChanged();
    emit localBlockStateChanged();
}

void TorChatBridge::unblockSender(const QString& sender)
{
    if (!removeSender(m_blockedSenders, sender)) {
        return;
    }
    saveLocalModerationLists();
    applyParticipantFilter();
    emit localBlockStateChanged();
}

void TorChatBridge::updateParticipants(const QStringList& list)
{
    m_allParticipants = list;
    applyParticipantFilter();
}

void TorChatBridge::applyParticipantFilter()
{
    // Keep blocked participants visible in the local list so "Unblock" remains reachable.
    // Their messages are still hidden locally.
    if (m_participants == m_allParticipants) {
        return;
    }
    m_participants = m_allParticipants;
    emit participantsChanged();
}

void TorChatBridge::updateControlsForState(TorChatService::ConnectionState state,
                                           const QString& detail)
{
    const bool joined = (state == TorChatService::ConnectionState::Joined);
    const bool busy = (state == TorChatService::ConnectionState::ProbingTor
                       || state == TorChatService::ConnectionState::Connecting
                       || state == TorChatService::ConnectionState::Registering);
    if (!joined && (m_pendingOutgoingRequest != 0 || !m_pendingIncoming.isEmpty()
                    || m_moderationBusy)) {
        cancelPendingChecks();
    }

    m_joined = joined;
    m_busy = busy;

    if (joined) {
        m_errorVisible = false;
        m_statusText = trText("Connected via Tor (SOCKS5 :%1) • %2")
                           .arg(m_torChatService ? m_torChatService->activeSocksPort() : 9050)
                           .arg(TorChatService::fixedChannel());
        m_connectButtonText = trText("Disconnect");
    } else if (busy) {
        m_errorVisible = false;
        m_statusText = detail.isEmpty() ? trText("Connecting via Tor…") : detail;
        m_connectButtonText = trText("Cancel");
    } else if (state == TorChatService::ConnectionState::Error) {
        m_statusText = trText("Tor connection unavailable");
        m_errorText = detail;
        m_errorVisible = true;
        m_connectButtonText = trText("Reconnect");
    } else {
        m_errorVisible = false;
        m_statusText = trText("Disconnected");
        m_connectButtonText = trText("Connect via Tor");
    }

    emit stateChanged();
    emit bannerChanged();
}

void TorChatBridge::onDaemonStateChanged(TorDaemonManager::State state, const QString& detail)
{
    using State = TorDaemonManager::State;
    if (state == State::ResolvingRelease || state == State::Downloading || state == State::Verifying
        || state == State::Extracting || state == State::Bootstrapping) {
        m_errorVisible = false;
        m_progressVisible = true;
        const bool indeterminate = (state == State::ResolvingRelease || state == State::Verifying
                                    || state == State::Extracting);
        m_progressIndeterminate = indeterminate;
        if (indeterminate) {
            m_progressValue = 0;
        } else {
            m_progressValue = m_torDaemonManager ? m_torDaemonManager->progressPercent() : 0;
        }
        m_statusText = detail;
        emit stateChanged();
    } else if (state == State::Running || state == State::Stopped) {
        m_progressVisible = false;
    }

    if (m_torDaemonManager) {
        m_oneClickTorButtonText = m_torDaemonManager->isTorInstalled()
                                      ? trText("1-Click Start Built-in Tor")
                                      : trText("1-Click Setup & Start Tor");
    }
    emit bannerChanged();
}

void TorChatBridge::updateDaemonUiFromState()
{
    TorDaemonManager* daemon = daemonManager();
    if (!daemon) {
        return;
    }
    m_oneClickTorButtonText = daemon->isTorInstalled()
                                  ? trText("1-Click Start Built-in Tor")
                                  : trText("1-Click Setup & Start Tor");

    const auto state = daemon->state();
    if (daemon->isBusy()) {
        m_progressVisible = true;
        const bool indeterminate = (state == TorDaemonManager::State::ResolvingRelease
                                    || state == TorDaemonManager::State::Verifying
                                    || state == TorDaemonManager::State::Extracting);
        m_progressIndeterminate = indeterminate;
        m_progressValue = indeterminate ? 0 : daemon->progressPercent();
        if (!daemon->statusMessage().isEmpty()) {
            m_statusText = daemon->statusMessage();
            emit stateChanged();
        }
    } else {
        m_progressVisible = false;
    }
    emit bannerChanged();
}

void TorChatBridge::onModelStateChanged()
{
    ensureConnected();

    const bool ready = m_chatModerator && m_chatModerator->isReady();
    m_moderationModelReady = ready;

    refreshLockState();

    if (!ready || m_chatLocked) {
        cancelPendingChecks();
        if (TorChatService* svc = chatService()) {
            if (svc->state() != TorChatService::ConnectionState::Disconnected) {
                svc->disconnectAndClear();
            }
        }
    }
    emit moderationStateChanged();
}

void TorChatBridge::refreshLockState()
{
    const ChatModerationLockInfo info = ChatModerationLockStore::read();
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool active = (info.untilUtcMs > nowMs)
                        && ChatModerationPolicy::isValidLockCategoryKey(info.categoryKey);
    if (info.untilUtcMs > 0 && info.untilUtcMs <= nowMs) {
        ChatModerationLockStore::clear();
    }

    m_chatLocked = active;
    m_chatLockedUntilMs = active ? info.untilUtcMs : 0;
    m_chatLockedCategory = active ? info.categoryKey : QString();
    m_chatLockedUntilText = active
                                ? QLocale().toString(QDateTime::fromMSecsSinceEpoch(info.untilUtcMs),
                                                     QLocale::ShortFormat)
                                : QString();

    m_lockTimer.stop();
    if (active) {
        const qint64 remaining = info.untilUtcMs - nowMs;
        m_lockTimer.start(static_cast<int>(std::clamp<qint64>(remaining, 250, int(0x7fffffff))));
    }
}

void TorChatBridge::cancelPendingChecks()
{
    ++m_moderationEpoch;
    if (m_chatModerator) {
        m_chatModerator->cancelPending();
    }
    m_pendingIncoming.clear();
    m_pendingOutgoingRequest = 0;
    m_pendingOutgoingText.clear();
    const bool wasBusy = m_moderationBusy;
    m_moderationBusy = false;
    if (wasBusy) {
        emit moderationStateChanged();
    }
}

void TorChatBridge::setModerationNotice(const QString& text)
{
    if (m_moderationNoticeText == text) {
        return;
    }
    m_moderationNoticeText = text;
    emit moderationStateChanged();
}

void TorChatBridge::dismissModerationNotice()
{
    setModerationNotice(QString());
}

QString TorChatBridge::errorTextForCode(const QString& errorCode)
{
    if (errorCode == QLatin1String("model_unavailable")) {
        return trText("The local safety check isn't ready yet. Please try again in a moment.");
    }
    return trText("Local moderation couldn't check a message, so group chat stays off for now.");
}

void TorChatBridge::connectUsingSettings()
{
    ensureConnected();
    TorChatService* svc = chatService();
    SettingsRepository* sr = settings();
    if (!svc || !sr) {
        return;
    }
    if (m_chatLocked) {
        return;
    }
    if (!m_moderationModelReady) {
        m_errorText = errorTextForCode(QStringLiteral("model_unavailable"));
        m_errorVisible = true;
        m_statusText = trText("Group chat is waiting for the built-in safety check");
        m_connectButtonText = trText("Connect via Tor");
        emit stateChanged();
        emit bannerChanged();
        return;
    }
    if (!sr->torChatEnabled()) {
        return;
    }

    TorChatConfig cfg;
    cfg.socksHost = sr->torSocksHost();
    cfg.socksPort = static_cast<quint16>(sr->torSocksPort());
    cfg.onionHost = sr->torOnionHost();
    cfg.onionPort = static_cast<quint16>(sr->torOnionPort());
    cfg.useTls = sr->torOnionUseTls();

    svc->setEnabled(true);
    svc->connectToGroupChat(cfg);
}

void TorChatBridge::onViewActivated()
{
    ensureConnected();
    onModelStateChanged();

    TorChatService* svc = chatService();
    if (svc) {
        const QString nick = svc->currentNickname();
        if (!nick.isEmpty() && nick != m_nickname) {
            m_nickname = nick;
            emit nicknameChanged();
        }
        updateParticipants(svc->participants());
        updateControlsForState(svc->state(), svc->lastStatusDetail());
    }
    updateDaemonUiFromState();

    SettingsRepository* sr = settings();
    if (!svc || !sr || !sr->torChatEnabled() || m_chatLocked || !m_moderationModelReady) {
        return;
    }

    TorDaemonManager* daemon = daemonManager();
    if (daemon && daemon->isBusy()) {
        return;
    }
    if (svc->state() == TorChatService::ConnectionState::Disconnected) {
        if (daemon && daemon->isTorInstalled() && !daemon->isRunning()) {
            oneClickTorSetup();
        } else {
            connectUsingSettings();
        }
    }
}

void TorChatBridge::toggleConnection()
{
    ensureConnected();
    TorChatService* svc = chatService();
    if (!svc) {
        return;
    }
    if (m_chatLocked) {
        return;
    }
    if (!m_moderationModelReady) {
        return;
    }
    TorDaemonManager* daemon = daemonManager();
    if (daemon && daemon->isBusy()) {
        cancelTorSetup();
        return;
    }
    const auto st = svc->state();
    if (st == TorChatService::ConnectionState::Disconnected
        || st == TorChatService::ConnectionState::Error) {
        if (daemon && daemon->isTorInstalled() && !daemon->isRunning()) {
            oneClickTorSetup();
        } else {
            connectUsingSettings();
        }
    } else {
        cancelPendingChecks();
        m_connectAfterTorReady = false;
        svc->disconnectAndClear();
    }
}

void TorChatBridge::oneClickTorSetup()
{
    ensureConnected();
    if (m_chatLocked || !m_moderationModelReady) {
        return;
    }
    TorDaemonManager* daemon = daemonManager();
    if (!daemon) {
        return;
    }
    m_connectAfterTorReady = true;
    m_errorVisible = false;
    m_progressVisible = true;
    m_progressIndeterminate = false;
    m_progressValue = 0;
    emit bannerChanged();

    SettingsRepository* sr = settings();
    const QString host = sr ? sr->torSocksHost() : QStringLiteral("127.0.0.1");
    const quint16 port = sr ? static_cast<quint16>(sr->torSocksPort()) : static_cast<quint16>(9050);
    daemon->setupAndStartOneClick(host, port);
}

void TorChatBridge::cancelTorSetup()
{
    m_connectAfterTorReady = false;
    if (TorDaemonManager* daemon = daemonManager()) {
        daemon->cancelSetup();
    }
}

void TorChatBridge::rotateAlias()
{
    ensureConnected();
    TorChatService* svc = chatService();
    if (!svc) {
        return;
    }
    m_nickname = svc->rotateAnonymousNickname();
    emit nicknameChanged();
}

void TorChatBridge::clearMessages()
{
    cancelPendingChecks();
    m_messageModel.clear();
    if (m_crisisSupportVisible) {
        m_crisisSupportVisible = false;
        emit crisisSupportVisibleChanged();
    }
    m_moderationNoticeText.clear();
    emit messagesChanged();
    emit moderationStateChanged();
}

void TorChatBridge::onServiceMessage(const TorChatMessage& msg)
{
    if (msg.kind == TorChatMessage::Kind::Peer) {
        onIncomingPeerMessage(msg);
        return;
    }
    m_messageModel.appendMessage(msg);
    emit messagesChanged();
}

void TorChatBridge::hideIncomingMessage(const TorChatMessage& message, const QString& hiddenText)
{
    TorChatMessage hidden = message;
    hidden.kind = TorChatMessage::Kind::Hidden;
    hidden.content = hiddenText;
    m_messageModel.appendMessage(hidden);
    emit messagesChanged();
}

bool TorChatBridge::crisisPhraseDetected(const QString& text) const
{
    static const SafetyFilter filter;
    return filter.detectCrisis(text);
}

void TorChatBridge::onIncomingPeerMessage(const TorChatMessage& message)
{
    if (m_chatLocked || !m_moderationModelReady) {
        return;
    }
    if (isSenderBlocked(message.sender) || isSenderMuted(message.sender)) {
        return;
    }

    // Holding back method/instruction details is a care action, never a penalty.
    if (ChatModerationPolicy::looksLikeMethodDetail(message.content)) {
        if (!m_crisisSupportVisible) {
            m_crisisSupportVisible = true;
            emit crisisSupportVisibleChanged();
        }
        hideIncomingMessage(message,
                            trText("A message was hidden because it included method or instruction details."));
        setModerationNotice(trText("A message with method or instruction details was hidden. Support is available without sharing those details."));
        return;
    }

    chatguard::ChatModerator* mod = chatModerator();
    if (!mod) {
        hideIncomingMessage(message,
                            trText("A message was hidden because it couldn't be checked."));
        return;
    }

    const quint64 requestId = mod->moderate(message.content);
    if (requestId == 0) {
        hideIncomingMessage(message,
                            trText("A message was hidden because it couldn't be checked."));
        return;
    }
    PendingIncoming pending;
    pending.message = message;
    m_pendingIncoming.insert(requestId, pending);
}

bool TorChatBridge::sendMessage(const QString& text)
{
    ensureConnected();
    TorChatService* svc = chatService();
    chatguard::ChatModerator* mod = chatModerator();
    if (!svc || !mod || !svc->isJoined() || m_chatLocked || !m_moderationModelReady
        || m_moderationBusy) {
        return false;
    }
    const QString clean = text.trimmed();
    if (clean.isEmpty()) {
        return false;
    }

    m_moderationNoticeText.clear();

    if (ChatModerationPolicy::looksLikeMethodDetail(clean)) {
        if (!m_crisisSupportVisible) {
            m_crisisSupportVisible = true;
            emit crisisSupportVisibleChanged();
        }
        setModerationNotice(trText("Your message wasn't sent because it included method or instruction details. You can talk about how you feel without sharing those details."));
        emit moderationStateChanged();
        return true;
    }

    m_moderationBusy = true;
    m_pendingOutgoingText = clean;
    m_pendingOutgoingRequest = 0;
    emit moderationStateChanged();

    const quint64 requestId = mod->moderate(clean);
    if (requestId == 0) {
        m_pendingOutgoingText.clear();
        m_moderationBusy = false;
        setModerationNotice(trText("This message couldn't be checked, so it wasn't sent."));
        return false;
    }
    m_pendingOutgoingRequest = requestId;
    return true;
}

void TorChatBridge::onModerationFinished(quint64 requestId,
                                         int action,
                                         float score,
                                         int stageUsed,
                                         const QString& reason,
                                         qint64 elapsedMicros)
{
    Q_UNUSED(score);
    Q_UNUSED(stageUsed);
    Q_UNUSED(elapsedMicros);

    if (requestId == m_pendingOutgoingRequest && !m_pendingOutgoingText.isEmpty()) {
        handleOutgoingResult(action, reason);
        return;
    }
    const auto it = m_pendingIncoming.find(requestId);
    if (it != m_pendingIncoming.end()) {
        const TorChatMessage message = it->message;
        m_pendingIncoming.erase(it);
        handleIncomingResult(message, action, reason);
    }
}

void TorChatBridge::onModerationFailed(quint64 requestId, const QString& errorCode)
{
    if (requestId == m_pendingOutgoingRequest && !m_pendingOutgoingText.isEmpty()) {
        handleModerationFailure(errorCode);
        return;
    }
    const auto it = m_pendingIncoming.find(requestId);
    if (it != m_pendingIncoming.end()) {
        const TorChatMessage message = it->message;
        m_pendingIncoming.erase(it);
        hideIncomingMessage(message,
                            trText("A message was hidden because it couldn't be checked."));
        if (errorCode == QLatin1String("model_unavailable")) {
            setModerationNotice(errorTextForCode(errorCode));
        }
    }
}

void TorChatBridge::onModerationCancelled(quint64 requestId)
{
    Q_UNUSED(requestId);
}

void TorChatBridge::handleOutgoingResult(int actionInt, const QString& reason)
{
    const chatguard::ModerationAction action = static_cast<chatguard::ModerationAction>(actionInt);
    const QString text = m_pendingOutgoingText;
    m_pendingOutgoingText.clear();
    m_pendingOutgoingRequest = 0;
    m_moderationBusy = false;

    if (action == chatguard::ModerationAction::Block) {
        // Contact info is blocked with a notice only: never a chat lock.
        if (reason.startsWith(QLatin1String("contact_"))) {
            setModerationNotice(trText("You can't share links, phone numbers, or e-mail addresses in anonymous chat. Your message wasn't sent."));
            emit moderationStateChanged();
            return;
        }
        imposeChatLock(reason == QLatin1String("spam") ? QStringLiteral("spam")
                                                       : QStringLiteral("harmful"));
        return;
    }
    if (action == chatguard::ModerationAction::Nudge) {
        setModerationNotice(trText("This message wasn't sent because it may be hurtful or spam. Try rephrasing it."));
        emit moderationStateChanged();
        return;
    }

    if (crisisPhraseDetected(text)) {
        if (!m_crisisSupportVisible) {
            m_crisisSupportVisible = true;
            emit crisisSupportVisibleChanged();
        }
    }

    TorChatService* svc = chatService();
    if (svc && svc->isJoined() && !m_chatLocked) {
        svc->sendGroupMessage(text);
    }
    emit moderationStateChanged();
}

void TorChatBridge::handleIncomingResult(const TorChatMessage& message,
                                         int actionInt,
                                         const QString& reason)
{
    if (isSenderBlocked(message.sender) || isSenderMuted(message.sender)) {
        return;
    }
    const chatguard::ModerationAction action = static_cast<chatguard::ModerationAction>(actionInt);

    if (action == chatguard::ModerationAction::Block) {
        if (reason.startsWith(QLatin1String("contact_"))) {
            hideIncomingMessage(message, trText("A message was hidden because links and phone numbers can't be shared in anonymous chat."));
            return;
        }
        hideIncomingMessage(message, trText("A message was hidden by local moderation."));
        return;
    }
    if (action == chatguard::ModerationAction::Nudge) {
        hideIncomingMessage(message,
                            trText("A message was hidden because it may break the group chat rules."));
        return;
    }
    if (crisisPhraseDetected(message.content)) {
        if (!m_crisisSupportVisible) {
            m_crisisSupportVisible = true;
            emit crisisSupportVisibleChanged();
        }
    }
    m_messageModel.appendMessage(message);
    emit messagesChanged();
}

void TorChatBridge::handleModerationFailure(const QString& errorCode)
{
    cancelPendingChecks();
    m_pendingOutgoingText.clear();
    m_moderationBusy = false;
    if (TorChatService* svc = chatService()) {
        if (svc->state() != TorChatService::ConnectionState::Disconnected) {
            svc->disconnectAndClear();
        }
    }
    if (errorCode == QLatin1String("model_unavailable")) {
        setModerationNotice(errorTextForCode(errorCode));
    } else {
        setModerationNotice(trText("This message couldn't be checked, so it wasn't sent."));
    }
    emit moderationStateChanged();
}

void TorChatBridge::imposeChatLock(const QString& categoryKey)
{
    QString key = categoryKey.trimmed().toLower();
    if (!ChatModerationPolicy::isValidLockCategoryKey(key)) {
        key = QStringLiteral("harmful");
    }
    const qint64 untilMs = QDateTime::currentMSecsSinceEpoch()
                           + ChatModerationLockStore::kLockDurationMs;
    ChatModerationLockStore::write(untilMs, key);

    cancelPendingChecks();
    m_pendingOutgoingText.clear();
    m_moderationBusy = false;
    if (TorChatService* svc = chatService()) {
        if (svc->state() != TorChatService::ConnectionState::Disconnected) {
            svc->disconnectAndClear();
        }
    }
    m_messageModel.clear();
    const bool hadCrisis = m_crisisSupportVisible;
    m_crisisSupportVisible = false;
    m_moderationNoticeText.clear();
    refreshLockState();

    if (hadCrisis) {
        emit crisisSupportVisibleChanged();
    }
    emit messagesChanged();
    emit moderationStateChanged();
}

void TorChatBridge::clearForLock()
{
    cancelPendingChecks();
    m_connectAfterTorReady = false;
    TorChatService* svc = chatService();
    if (svc) {
        svc->disconnectAndClear();
    }

    m_messageModel.clear();
    m_participants.clear();
    m_allParticipants.clear();
    m_nickname.clear();
    m_errorText.clear();
    m_errorVisible = false;
    m_progressVisible = false;
    m_progressIndeterminate = false;
    m_progressValue = 0;
    m_joined = false;
    m_busy = false;
    m_statusText = trText("Disconnected");
    m_connectButtonText = trText("Connect via Tor");
    m_oneClickTorButtonText = trText("1-Click Setup & Start Tor");
    m_moderationNoticeText.clear();
    m_mutedSenders.clear();
    m_blockedSenders.clear();
    m_localListsLoaded = false;
    refreshLockState();

    const bool hadCrisis = m_crisisSupportVisible;
    m_crisisSupportVisible = false;

    emit nicknameChanged();
    emit participantsChanged();
    emit messagesChanged();
    emit stateChanged();
    emit bannerChanged();
    emit localBlockStateChanged();
    emit moderationStateChanged();
    if (hadCrisis) {
        emit crisisSupportVisibleChanged();
    }
}

} // namespace moodboost::qml
