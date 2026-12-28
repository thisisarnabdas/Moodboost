// SPDX-License-Identifier: GPL-3.0-or-later
#include "social/CompanionBridge.h"

#include "AiCompanion.h"
#include "core/Types.h"
#include "repositories/MoodRepository.h"
#include "repositories/SettingsRepository.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QMetaObject>

namespace moodboost::qml {

namespace {

QString trText(const char* text)
{
    return QCoreApplication::translate("CompanionWidget", text);
}

} // namespace

CompanionMessageModel::CompanionMessageModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

void CompanionMessageModel::setMessages(const QVector<AIMessage>& messages)
{
    beginResetModel();
    m_messages = messages;
    endResetModel();
}

void CompanionMessageModel::appendMessage(const AIMessage& msg)
{
    const int row = m_messages.size();
    beginInsertRows(QModelIndex(), row, row);
    m_messages.append(msg);
    endInsertRows();
}

void CompanionMessageModel::updateLastAssistantContent(const QString& content)
{
    if (m_messages.isEmpty()) {
        return;
    }
    AIMessage& last = m_messages.last();
    if (last.role != QStringLiteral("assistant")) {
        return;
    }
    last.content = content;
    const QModelIndex idx = index(m_messages.size() - 1);
    emit dataChanged(idx, idx, {Qt::DisplayRole, ContentRole});
}

void CompanionMessageModel::appendToLastAssistantContent(const QString& chunk)
{
    if (m_messages.isEmpty()) {
        return;
    }
    AIMessage& last = m_messages.last();
    if (last.role != QStringLiteral("assistant")) {
        return;
    }
    last.content += chunk;
    const QModelIndex idx = index(m_messages.size() - 1);
    emit dataChanged(idx, idx, {Qt::DisplayRole, ContentRole});
}

void CompanionMessageModel::clear()
{
    beginResetModel();
    m_messages.clear();
    endResetModel();
}

int CompanionMessageModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_messages.size());
}

QVariant CompanionMessageModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_messages.size()) {
        return {};
    }
    const AIMessage& msg = m_messages.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case ContentRole:
        return msg.content;
    case RoleNameRole:
        return msg.role;
    case TimestampRole:
        return msg.createdAt;
    case TimeTextRole:
        return msg.createdAt > 0
                   ? QDateTime::fromMSecsSinceEpoch(msg.createdAt).toLocalTime().toString(QStringLiteral("HH:mm"))
                   : QString();
    default:
        return {};
    }
}

QHash<int, QByteArray> CompanionMessageModel::roleNames() const
{
    static const QHash<int, QByteArray> roles{
        {RoleNameRole, "role"},
        {ContentRole, "content"},
        {TimestampRole, "timestamp"},
        {TimeTextRole, "timeText"},
    };
    return roles;
}

CompanionBridge::CompanionBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
    ensureConnected();
}

SettingsRepository* CompanionBridge::settings() const
{
    return m_app ? m_app->settingsRepository() : nullptr;
}

companion::AiCompanion* CompanionBridge::aiCompanion() const
{
    return &companion::AiCompanion::instance();
}

MoodRepository* CompanionBridge::moodRepository() const
{
    return m_app ? m_app->moodRepository() : nullptr;
}

bool CompanionBridge::aiEnabled() const
{
    if (const SettingsRepository* repo = settings()) {
        return repo->aiEnabled();
    }
    return false;
}

bool CompanionBridge::modelInstalled() const
{
    return aiCompanion()->status() == companion::AiCompanion::Status::Ready;
}

bool CompanionBridge::modelReady() const
{
    return modelInstalled() && aiEnabled();
}

bool CompanionBridge::busy() const
{
    return aiCompanion()->isGenerating();
}

void CompanionBridge::ensureConnected()
{
    if (!m_app) {
        return;
    }

    SettingsRepository* sr = m_app->settingsRepository();
    if (sr) {
        if (m_settingsRepo != sr || !m_settingsConn) {
            if (m_settingsConn) {
                QObject::disconnect(m_settingsConn);
            }
            m_settingsRepo = sr;
            m_settingsConn = connect(sr, &SettingsRepository::settingChanged, this,
                                     [this](const QString& key) {
                                         if (key == QStringLiteral("ai_enabled")) {
                                             emit stateChanged();
                                         }
                                     });
        }
    } else {
        m_settingsRepo = nullptr;
    }

    if (!m_companionConnected) {
        companion::AiCompanion* ai = aiCompanion();
        connect(ai, &companion::AiCompanion::statusChanged, this, [this]() {
            emit stateChanged();
        });
        connect(ai, &companion::AiCompanion::generatingChanged, this, [this]() {
            emit busyChanged();
            emit stateChanged();
        });
        connect(ai, &companion::AiCompanion::tokenReceived, this,
                &CompanionBridge::onCompanionToken);
        connect(ai, &companion::AiCompanion::responseFinished, this,
                &CompanionBridge::onCompanionResponseFinished);
        m_companionConnected = true;
    }
}

void CompanionBridge::setCrisisSupportVisible(bool visible)
{
    if (m_crisisSupportVisible == visible) {
        return;
    }
    m_crisisSupportVisible = visible;
    emit crisisSupportVisibleChanged();
}

void CompanionBridge::resetAiConversation()
{
    companion::AiCompanion* ai = aiCompanion();
    m_ignoringCompanionSignals = true;
    ai->resetConversation();
    m_ignoringCompanionSignals = false;
    m_currentAssistantText.clear();
    emit busyChanged();
}

void CompanionBridge::onCompanionToken(const QString& chunk)
{
    if (m_ignoringCompanionSignals) {
        return;
    }
    m_currentAssistantText += chunk;
    m_messageModel.updateLastAssistantContent(m_currentAssistantText);
    emit messagesChanged();
}

void CompanionBridge::onCompanionResponseFinished()
{
    if (m_ignoringCompanionSignals) {
        return;
    }
    companion::AiCompanion* ai = aiCompanion();
    QString finalReply = ai->lastResponseText();
    if (finalReply.trimmed().isEmpty()) {
        finalReply = m_currentAssistantText.trimmed().isEmpty()
                         ? trText("Response stopped.")
                         : m_currentAssistantText.trimmed();
    }
    m_messageModel.updateLastAssistantContent(finalReply);

    if (ai->lastResponseCrisis()) {
        setCrisisSupportVisible(true);
    }
    m_currentAssistantText.clear();
    emit busyChanged();
    emit messagesChanged();
}

void CompanionBridge::newConversation()
{
    ensureConnected();
    resetAiConversation();
    setCrisisSupportVisible(false);
    m_messageModel.clear();
    emit messagesChanged();
}

void CompanionBridge::sendMessage(const QString& text)
{
    ensureConnected();
    companion::AiCompanion* ai = aiCompanion();
    if (!ai || ai->status() != companion::AiCompanion::Status::Ready || ai->isGenerating()) {
        emit stateChanged();
        emit busyChanged();
        return;
    }
    SettingsRepository* sr = settings();
    if (sr && !sr->aiEnabled()) {
        emit stateChanged();
        emit busyChanged();
        return;
    }

    const QString userText = text.trimmed();
    if (userText.isEmpty()) {
        return;
    }

    // Snapshot prior in-memory history before appending the new turn.
    const QVector<AIMessage> priorHistory = m_messageModel.messages();

    AIMessage userMsg;
    userMsg.role = QStringLiteral("user");
    userMsg.content = userText;
    userMsg.createdAt = QDateTime::currentMSecsSinceEpoch();
    m_messageModel.appendMessage(userMsg);

    AIMessage assistantPlaceholder;
    assistantPlaceholder.role = QStringLiteral("assistant");
    // Empty content tells the view to show the animated typing indicator
    // until the first streamed token arrives.
    assistantPlaceholder.content = QString();
    assistantPlaceholder.createdAt = QDateTime::currentMSecsSinceEpoch();
    m_messageModel.appendMessage(assistantPlaceholder);
    emit messagesChanged();

    // Privacy: share only the latest mood label, never journal notes.
    QString latestMoodLabel;
    if (MoodRepository* moods = moodRepository()) {
        if (auto latest = moods->latest()) {
            if (auto def = findMoodDefinition(latest->moodKey)) {
                latestMoodLabel = def->label;
            }
        }
    }

    if (m_safetyFilter.detectCrisis(userText)) {
        setCrisisSupportVisible(true);
    }

    m_currentAssistantText.clear();
    ai->setLatestMoodLabel(latestMoodLabel);
    ai->loadHistory(std::vector<AIMessage>(priorHistory.cbegin(), priorHistory.cend()));
    ai->sendMessage(userText);
    emit busyChanged();
    emit stateChanged();
}

void CompanionBridge::stopGeneration()
{
    companion::AiCompanion* ai = aiCompanion();
    if (ai->isGenerating()) {
        ai->stopGeneration();
    }
}

void CompanionBridge::clearForLock()
{
    m_ignoringCompanionSignals = true;
    aiCompanion()->unloadForLock();
    m_ignoringCompanionSignals = false;
    m_currentAssistantText.clear();
    m_messageModel.clear();
    const bool hadCrisis = m_crisisSupportVisible;
    m_crisisSupportVisible = false;
    emit busyChanged();
    emit messagesChanged();
    emit stateChanged();
    if (hadCrisis) {
        emit crisisSupportVisibleChanged();
    }
}

} // namespace moodboost::qml
