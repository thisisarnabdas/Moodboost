// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "ai/SafetyFilter.h"
#include "core/Types.h"

#include <QAbstractListModel>
#include <QHash>
#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class MoodRepository;
class SettingsRepository;
}

namespace moodboost::companion {
class AiCompanion;
}

namespace moodboost::qml {

class MainBridge;

/// In-memory chat transcript model for CompanionPage. Nothing in this model
/// is persisted; it is cleared on lock, quit, or starting a new chat.
class MOODBOOST_QML_API CompanionMessageModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        RoleNameRole = Qt::UserRole + 1,
        ContentRole,
        TimestampRole,
        TimeTextRole
    };

    explicit CompanionMessageModel(QObject* parent = nullptr);

    void setMessages(const QVector<AIMessage>& messages);
    void appendMessage(const AIMessage& msg);
    void updateLastAssistantContent(const QString& content);
    void appendToLastAssistantContent(const QString& chunk);
    void clear();

    const QVector<AIMessage>& messages() const { return m_messages; }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<AIMessage> m_messages;
};

/// QML bridge for the Chat Companion screen. The transcript and model context
/// are session-only in memory, mirroring Tor chat's privacy model.
class MOODBOOST_QML_API CompanionBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(bool modelReady READ modelReady NOTIFY stateChanged)
    Q_PROPERTY(bool aiEnabled READ aiEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool modelInstalled READ modelInstalled NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool crisisSupportVisible READ crisisSupportVisible NOTIFY crisisSupportVisibleChanged)
    Q_PROPERTY(QAbstractListModel* messagesModel READ messagesModel CONSTANT)

public:
    explicit CompanionBridge(MainBridge* app, QObject* parent = nullptr);

    bool modelReady() const;
    bool aiEnabled() const;
    bool modelInstalled() const;
    bool busy() const;
    bool crisisSupportVisible() const { return m_crisisSupportVisible; }
    QAbstractListModel* messagesModel() { return &m_messageModel; }

    Q_INVOKABLE void newConversation();
    Q_INVOKABLE void sendMessage(const QString& text);
    Q_INVOKABLE void stopGeneration();
    Q_INVOKABLE void clearForLock();

signals:
    void stateChanged();
    void busyChanged();
    void crisisSupportVisibleChanged();
    void messagesChanged();

private:
    void ensureConnected();
    void resetAiConversation();
    void setCrisisSupportVisible(bool visible);
    void onCompanionToken(const QString& chunk);
    void onCompanionResponseFinished();

    SettingsRepository* settings() const;
    companion::AiCompanion* aiCompanion() const;
    MoodRepository* moodRepository() const;

    MainBridge* m_app = nullptr;
    CompanionMessageModel m_messageModel;
    bool m_crisisSupportVisible = false;
    bool m_companionConnected = false;
    bool m_ignoringCompanionSignals = false;
    QString m_currentAssistantText;

    SettingsRepository* m_settingsRepo = nullptr;
    QMetaObject::Connection m_settingsConn;
    SafetyFilter m_safetyFilter;
};

} // namespace moodboost::qml
