// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace moodboost::qml {

class MainBridge;

/// QML bridge for the Feedback dialog (replaces FeedbackDialog). Stores only
/// UI status; the draft message never outlives the QML call that submits it.
class MOODBOOST_QML_API FeedbackBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(bool statusIsError READ statusIsError NOTIFY statusChanged)

public:
    explicit FeedbackBridge(MainBridge* app, QObject* parent = nullptr);

    QString statusMessage() const { return m_statusMessage; }
    bool statusIsError() const { return m_statusIsError; }

    Q_INVOKABLE void reset();
    Q_INVOKABLE bool saveFeedback(const QString& category, int rating, const QString& message);
    Q_INVOKABLE void exportPlaintext(const QString& filePath,
                                     const QString& category,
                                     int rating,
                                     const QString& draft);
    Q_INVOKABLE void sendByEmail(const QString& category, int rating, const QString& draft);
    Q_INVOKABLE void clearForLock();

signals:
    void statusChanged();

private:
    void setStatus(const QString& message, bool isError);

    MainBridge* m_app = nullptr;
    QString m_statusMessage;
    bool m_statusIsError = false;
};

} // namespace moodboost::qml
