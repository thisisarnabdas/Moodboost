// SPDX-License-Identifier: GPL-3.0-or-later
#include "auth/UnlockBridge.h"

#include "core/SecureBuffer.h"
#include "core/VaultService.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QDir>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

namespace moodboost::qml {

UnlockBridge::UnlockBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
    m_backoffTimer.setInterval(1000);
    connect(&m_backoffTimer, &QTimer::timeout, this, &UnlockBridge::updateBackoffCountdown);
    refreshVaultPath();
}

void UnlockBridge::refreshVaultPath()
{
    QString path = QStringLiteral("moodboost.jwe");
    if (m_app) {
        if (const VaultService* vs = m_app->vaultService()) {
            path = QDir::toNativeSeparators(vs->vaultFilePath());
        }
    }
    if (m_vaultPath == path) {
        return;
    }
    m_vaultPath = path;
    emit vaultPathChanged();
}

void UnlockBridge::prepareForShow()
{
    refreshVaultPath();
    if (!m_busy) {
        setStatusText(QString());
        m_backoffMessage.clear();
        setError(QString());
    }
    updateBackoffCountdown();
    emit prepareRequested();
}

void UnlockBridge::submit(PassphraseField* field)
{
    if (m_busy || !field) {
        return;
    }

    VaultService* vs = m_app ? m_app->vaultService() : nullptr;
    if (!vs) {
        return;
    }

    if (vs->remainingBackoffSeconds() > 0) {
        updateBackoffCountdown();
        return;
    }

    if (!field->hasText()) {
        setError(QCoreApplication::translate("UnlockWidget", "Please enter your master password."));
        field->forceActiveFocus();
        return;
    }

    SecureByteBuffer pass = field->takePassphrase();

    setError(QString());
    setStatusText(QCoreApplication::translate("UnlockWidget", "Unlocking encrypted vault…"));
    setBusy(true);

    auto* watcher = new QFutureWatcher<VaultResult>(this);
    connect(watcher, &QFutureWatcher<VaultResult>::finished, this, [this, watcher]() {
        const VaultResult res = watcher->result();
        watcher->deleteLater();

        if (res.ok()) {
            m_backoffTimer.stop();
            m_backoffMessage.clear();
            setBackoffSeconds(0);
            setStatusText(QString());
            setError(QString());
            setBusy(false);
            if (m_app) {
                m_app->onVaultUnlocked();
            }
            return;
        }

        setStatusText(QString());
        VaultService* vsNow = m_app ? m_app->vaultService() : nullptr;
        if (res.status == VaultStatus::BackoffActive || (vsNow && vsNow->remainingBackoffSeconds() > 0)) {
            updateBackoffCountdown();
            setBusy(false);
        } else {
            setError(res.errorMessage.isEmpty()
                         ? QCoreApplication::translate("UnlockWidget", "Invalid credentials were provided, please try again.")
                         : res.errorMessage);
            setBusy(false);
        }
    });

    watcher->setFuture(QtConcurrent::run([vs, pass = std::move(pass)]() mutable {
        VaultResult result = vs->unlockVault(pass);
        scrubMemory(pass.data(), pass.size());
        pass.clear();
        return result;
    }));
}

void UnlockBridge::updateBackoffCountdown()
{
    const VaultService* vs = m_app ? m_app->vaultService() : nullptr;
    const int remaining = vs ? vs->remainingBackoffSeconds() : 0;
    setBackoffSeconds(remaining);

    if (remaining > 0) {
        m_backoffMessage = QCoreApplication::translate(
            "UnlockWidget", "Too many failed attempts. Please wait %1 second(s) before trying again.").arg(remaining);
        setError(m_backoffMessage);
        if (!m_backoffTimer.isActive()) {
            m_backoffTimer.start();
        }
    } else {
        m_backoffTimer.stop();
        if (!m_backoffMessage.isEmpty() && m_error == m_backoffMessage) {
            setError(QString());
        }
        m_backoffMessage.clear();
    }
    updateCanUnlock();
}

void UnlockBridge::setStatusText(const QString& text)
{
    if (m_statusText == text) {
        return;
    }
    m_statusText = text;
    emit statusTextChanged();
}

void UnlockBridge::setError(const QString& error)
{
    if (m_error == error) {
        return;
    }
    m_error = error;
    emit errorChanged();
}

void UnlockBridge::setBusy(bool busy)
{
    if (m_busy == busy) {
        return;
    }
    m_busy = busy;
    emit busyChanged();
    updateCanUnlock();
}

void UnlockBridge::setBackoffSeconds(int seconds)
{
    if (m_backoffSeconds == seconds) {
        return;
    }
    m_backoffSeconds = seconds;
    emit backoffSecondsChanged();
}

void UnlockBridge::updateCanUnlock()
{
    const bool canUnlockNow = !m_busy && m_backoffSeconds <= 0;
    if (m_canUnlock == canUnlockNow) {
        return;
    }
    m_canUnlock = canUnlockNow;
    emit canUnlockChanged();
}

} // namespace moodboost::qml
