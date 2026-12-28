// SPDX-License-Identifier: GPL-3.0-or-later
#include "auth/SplashBridge.h"

#include "core/MainBridge.h"

namespace moodboost::qml {

SplashBridge::SplashBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
{
    Q_UNUSED(app);
}

void SplashBridge::setStatus(const QString& message)
{
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    emit statusMessageChanged();
}

void SplashBridge::setError(const QString& error)
{
    if (m_errorMessage == error) {
        return;
    }
    m_errorMessage = error;
    emit errorMessageChanged();
}

} // namespace moodboost::qml
