// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "core/PassphraseField.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

namespace moodboost::qml {

class MainBridge;

/// Backs the "Unlock Moodboost Vault" screen. Keeps the failed-attempt backoff
/// countdown in sync with VaultService::remainingBackoffSeconds().
class MOODBOOST_QML_API UnlockBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QString vaultPath READ vaultPath NOTIFY vaultPathChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(int backoffSeconds READ backoffSeconds NOTIFY backoffSecondsChanged)
    Q_PROPERTY(bool canUnlock READ canUnlock NOTIFY canUnlockChanged)

public:
    explicit UnlockBridge(MainBridge* app, QObject* parent = nullptr);

    QString vaultPath() const { return m_vaultPath; }
    QString statusText() const { return m_statusText; }
    QString error() const { return m_error; }
    bool busy() const { return m_busy; }
    int backoffSeconds() const { return m_backoffSeconds; }
    bool canUnlock() const { return m_canUnlock; }

    Q_INVOKABLE void prepareForShow();
    Q_INVOKABLE void submit(PassphraseField* field);

signals:
    void vaultPathChanged();
    void statusTextChanged();
    void errorChanged();
    void busyChanged();
    void backoffSecondsChanged();
    void canUnlockChanged();
    /// Emitted after prepareForShow() so QML can scrub and focus its passphrase field.
    void prepareRequested();

private:
    void refreshVaultPath();
    void updateBackoffCountdown();
    void setStatusText(const QString& text);
    void setError(const QString& error);
    void setBusy(bool busy);
    void setBackoffSeconds(int seconds);
    void updateCanUnlock();

    MainBridge* m_app = nullptr;
    QTimer m_backoffTimer;
    QString m_vaultPath;
    QString m_statusText;
    QString m_error;
    QString m_backoffMessage;
    bool m_busy = false;
    int m_backoffSeconds = 0;
    bool m_canUnlock = true;
};

} // namespace moodboost::qml
