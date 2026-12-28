// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "core/PassphraseField.h"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace moodboost::qml {

class MainBridge;

/// Backs the "Create Moodboost Vault" screen.
///
/// Passphrases are never stored as strings on the bridge. Validation reads only
/// non-secret metadata (length / strength / equality helper) from the fields,
/// and creation moves both fields' contents straight into SecureByteBuffers.
class MOODBOOST_QML_API VaultSetupBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QString vaultPath READ vaultPath NOTIFY vaultPathChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString strengthText READ strengthText NOTIFY strengthTextChanged)
    Q_PROPERTY(int strengthScore READ strengthScore NOTIFY strengthScoreChanged)
    Q_PROPERTY(bool canCreate READ canCreate NOTIFY canCreateChanged)

public:
    explicit VaultSetupBridge(MainBridge* app, QObject* parent = nullptr);

    QString vaultPath() const { return m_vaultPath; }
    QString error() const { return m_error; }
    bool busy() const { return m_busy; }
    QString strengthText() const { return m_strengthText; }
    int strengthScore() const { return m_strengthScore; }
    bool canCreate() const { return m_canCreate; }

    Q_INVOKABLE void resetForm();
    Q_INVOKABLE void validateFields(PassphraseField* first, PassphraseField* confirm);
    Q_INVOKABLE void createVault(PassphraseField* first, PassphraseField* confirm, const QString& displayName);

signals:
    void vaultPathChanged();
    void errorChanged();
    void busyChanged();
    void strengthTextChanged();
    void strengthScoreChanged();
    void canCreateChanged();
    /// Emitted after resetForm() so QML can scrub its fields and clear the display name.
    void formReset();

private:
    void refreshVaultPath();
    void setError(const QString& error);
    void setBusy(bool busy);
    void setCanCreate(bool canCreate);
    void setStrength(int score, const QString& text);

    MainBridge* m_app = nullptr;
    QString m_vaultPath;
    QString m_error;
    QString m_strengthText;
    int m_strengthScore = 0;
    bool m_busy = false;
    bool m_canCreate = true;
};

} // namespace moodboost::qml
