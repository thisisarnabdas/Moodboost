// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace moodboost::qml {

class MainBridge;

/// Startup splash state. MainBridge updates the status/error text while it
/// verifies the JWE crypto backend and decides whether to show Welcome or Unlock.
class SplashBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    explicit SplashBridge(MainBridge* app, QObject* parent = nullptr);

    QString statusMessage() const { return m_statusMessage; }
    QString errorMessage() const { return m_errorMessage; }

    Q_INVOKABLE void setStatus(const QString& message);
    Q_INVOKABLE void setError(const QString& error);

signals:
    void statusMessageChanged();
    void errorMessageChanged();

private:
    QString m_statusMessage;
    QString m_errorMessage;
};

} // namespace moodboost::qml
