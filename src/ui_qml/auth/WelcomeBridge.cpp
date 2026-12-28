// SPDX-License-Identifier: GPL-3.0-or-later
#include "auth/WelcomeBridge.h"

#include "core/VaultService.h"
#include "core/MainBridge.h"

#include <QDir>
#include <QFileInfo>
#include <QVariantMap>

namespace moodboost::qml {

WelcomeBridge::WelcomeBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
}

void WelcomeBridge::refreshRecentVaults()
{
    QVariantList items;
    if (m_app) {
        if (const VaultService* vs = m_app->vaultService()) {
            const QStringList recents = vs->recentVaultPaths();
            items.reserve(recents.size());
            for (const QString& path : recents) {
                const QFileInfo info(path);
                QVariantMap entry;
                entry.insert(QStringLiteral("path"), path);
                entry.insert(QStringLiteral("name"), info.fileName());
                entry.insert(QStringLiteral("location"), QDir::toNativeSeparators(path));
                items.append(entry);
            }
        }
    }

    if (m_recentVaults == items) {
        return;
    }
    m_recentVaults = items;
    emit recentVaultsChanged();
}

} // namespace moodboost::qml
