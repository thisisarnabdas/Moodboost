// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace moodboost::qml {

class MainBridge;

/// Backs the Welcome screen's recent-vaults list.
class WelcomeBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QVariantList recentVaults READ recentVaults NOTIFY recentVaultsChanged)

public:
    explicit WelcomeBridge(MainBridge* app, QObject* parent = nullptr);

    QVariantList recentVaults() const { return m_recentVaults; }

    Q_INVOKABLE void refreshRecentVaults();

signals:
    void recentVaultsChanged();

private:
    MainBridge* m_app = nullptr;
    QVariantList m_recentVaults;
};

} // namespace moodboost::qml
