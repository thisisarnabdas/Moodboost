// SPDX-License-Identifier: GPL-3.0-or-later
#include "auth/VaultSetupBridge.h"

#include "core/SecureBuffer.h"
#include "core/VaultService.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QDir>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

namespace moodboost::qml {

VaultSetupBridge::VaultSetupBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_strengthText(QCoreApplication::translate("VaultSetupWidget", "Enter at least 10 characters."))
{
    refreshVaultPath();
}

void VaultSetupBridge::refreshVaultPath()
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

void VaultSetupBridge::resetForm()
{
    setError(QString());
    setStrength(0, QCoreApplication::translate("VaultSetupWidget", "Enter at least 10 characters."));
    setBusy(false);
    refreshVaultPath();
    emit formReset();
}

void VaultSetupBridge::validateFields(PassphraseField* first, PassphraseField* confirm)
{
    if (m_busy) {
        return;
    }

    const int score = first ? first->strengthScore() : 0;
    QString feedback = first ? first->strengthFeedback() : QString();
    if (feedback.isEmpty()) {
        feedback = QCoreApplication::translate("VaultSetupWidget", "Enter at least 10 characters.");
    }

    if (first && confirm && confirm->hasText() && !first->equalsPassphrase(*confirm)) {
        setStrength(score, QCoreApplication::translate("VaultSetupWidget", "%1 Passwords do not match yet.").arg(feedback));
    } else {
        setStrength(score, feedback);
    }

    if (!m_error.isEmpty()) {
        setError(QString());
    }
}

void VaultSetupBridge::createVault(PassphraseField* first, PassphraseField* confirm, const QString& displayName)
{
    if (m_busy || !first || !confirm) {
        return;
    }

    if (first->length() < 10) {
        setError(QCoreApplication::translate("VaultSetupWidget", "Master password must be at least 10 characters long."));
        first->forceActiveFocus();
        return;
    }
    if (!first->equalsPassphrase(*confirm)) {
        setError(QCoreApplication::translate("VaultSetupWidget", "Passwords do not match. Please re-enter them carefully."));
        confirm->forceActiveFocus();
        return;
    }

    VaultService* vs = m_app ? m_app->vaultService() : nullptr;
    if (!vs) {
        setError(QCoreApplication::translate("VaultSetupWidget", "Failed to create vault."));
        return;
    }

    setError(QString());
    setBusy(true);

    // Move both passphrases into locked memory and leave the fields empty.
    SecureByteBuffer pass = first->takePassphrase();
    SecureByteBuffer confirmPass = confirm->takePassphrase();
    scrubMemory(confirmPass.data(), confirmPass.size());
    confirmPass.clear();

    const QString trimmedDisplayName = displayName.trimmed();

    auto* watcher = new QFutureWatcher<VaultResult>(this);
    connect(watcher, &QFutureWatcher<VaultResult>::finished, this, [this, watcher]() {
        const VaultResult res = watcher->result();
        watcher->deleteLater();

        if (res.ok()) {
            resetForm();
            if (m_app) {
                m_app->onVaultUnlocked();
            }
            return;
        }

        setError(res.errorMessage.isEmpty()
                     ? QCoreApplication::translate("VaultSetupWidget", "Failed to create vault.")
                     : res.errorMessage);
        setBusy(false);
    });

    watcher->setFuture(QtConcurrent::run([vs, pass = std::move(pass), trimmedDisplayName]() mutable {
        VaultResult result = vs->createVault(pass, trimmedDisplayName);
        scrubMemory(pass.data(), pass.size());
        pass.clear();
        return result;
    }));
}

void VaultSetupBridge::setError(const QString& error)
{
    if (m_error == error) {
        return;
    }
    m_error = error;
    emit errorChanged();
}

void VaultSetupBridge::setBusy(bool busy)
{
    if (m_busy == busy) {
        return;
    }
    m_busy = busy;
    emit busyChanged();
    setCanCreate(!busy);
}

void VaultSetupBridge::setCanCreate(bool canCreate)
{
    if (m_canCreate == canCreate) {
        return;
    }
    m_canCreate = canCreate;
    emit canCreateChanged();
}

void VaultSetupBridge::setStrength(int score, const QString& text)
{
    if (m_strengthScore != score) {
        m_strengthScore = score;
        emit strengthScoreChanged();
    }
    if (m_strengthText != text) {
        m_strengthText = text;
        emit strengthTextChanged();
    }
}

} // namespace moodboost::qml
