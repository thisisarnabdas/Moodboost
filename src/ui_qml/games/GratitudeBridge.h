// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include <QElapsedTimer>
#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace moodboost::qml {

class MainBridge;

class MOODBOOST_QML_API GratitudeBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by GamesBridge")

    Q_PROPERTY(QString promptText READ promptText NOTIFY changed)
    Q_PROPERTY(int promptIndex READ promptIndex NOTIFY changed)
    Q_PROPERTY(int sessionSeconds READ sessionSeconds NOTIFY sessionChanged)
    Q_PROPERTY(QString draftText READ draftText WRITE setDraftText NOTIFY draftTextChanged)
    Q_PROPERTY(bool aiEnabled READ aiEnabled NOTIFY changed)
    Q_PROPERTY(bool reflecting READ reflecting NOTIFY changed)
    Q_PROPERTY(bool reflectionVisible READ reflectionVisible NOTIFY changed)
    Q_PROPERTY(QString reflectionText READ reflectionText NOTIFY changed)
    Q_PROPERTY(bool reflectionSaveVisible READ reflectionSaveVisible NOTIFY changed)
    Q_PROPERTY(bool reflectionSaveEnabled READ reflectionSaveEnabled NOTIFY changed)
    Q_PROPERTY(bool reflectionSaved READ reflectionSaved NOTIFY changed)
    Q_PROPERTY(bool crisisDetected READ crisisDetected NOTIFY changed)
    Q_PROPERTY(QVariantList history READ history NOTIFY changed)

public:
    explicit GratitudeBridge(MainBridge* app, QObject* parent = nullptr);

    QString promptText() const { return m_promptText; }
    int promptIndex() const { return m_promptIndex; }
    int sessionSeconds() const { return m_sessionSeconds; }
    QString draftText() const { return m_draftText; }
    void setDraftText(const QString& text);
    bool aiEnabled() const { return m_aiEnabled; }
    bool reflecting() const { return m_reflecting; }
    bool reflectionVisible() const { return m_reflectionVisible; }
    QString reflectionText() const { return m_reflectionText; }
    bool reflectionSaveVisible() const { return m_reflectionSaveVisible; }
    bool reflectionSaveEnabled() const { return m_reflectionSaveEnabled; }
    bool reflectionSaved() const { return m_reflectionSaved; }
    bool crisisDetected() const { return m_crisisDetected; }
    QVariantList history() const { return m_history; }

    /// Reconnects to currently available repositories/services, reloads history and restarts the session timer if stopped.
    void refresh();

    Q_INVOKABLE void reloadHistory();
    Q_INVOKABLE void nextPrompt();
    Q_INVOKABLE void saveEntry();
    Q_INVOKABLE void requestReflection();
    Q_INVOKABLE void saveReflection();
    Q_INVOKABLE void dismissReflection();
    Q_INVOKABLE void clearForLock();

signals:
    void changed();
    void sessionChanged();
    void draftTextChanged();
    void supportRequested();

private:
    void bindServices();
    void unbindServices();
    void onSettingChanged(const QString& key);
    void onReflectionFinished(quint64 requestId, const QString& reflectionText, bool crisisDetected);
    void onRequestFailed(quint64 requestId, const QString& errorMessage);
    void onTick();

    MainBridge* m_app = nullptr;

    QStringList m_prompts;
    int m_promptIndex = 0;
    QString m_promptText;
    QString m_draftText;

    qint64 m_lastSavedEntryId = 0;
    quint64 m_pendingAiReqId = 0;
    QString m_latestReflectionText;

    bool m_aiEnabled = false;
    bool m_reflecting = false;
    bool m_reflectionVisible = false;
    QString m_reflectionText;
    bool m_reflectionSaveVisible = false;
    bool m_reflectionSaveEnabled = false;
    bool m_reflectionSaved = false;
    bool m_crisisDetected = false;

    QVariantList m_history;
    QTimer m_tickTimer;
    QElapsedTimer m_sessionElapsed;
    bool m_sessionActive = false;
    int m_sessionSeconds = 0;

    QVector<QMetaObject::Connection> m_connections;
};

} // namespace moodboost::qml
