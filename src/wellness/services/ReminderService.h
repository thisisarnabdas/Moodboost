// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDate>
#include <QObject>
#include <QTime>
#include <QTimer>

namespace moodboost {

class SettingsRepository;

class ReminderService : public QObject {
    Q_OBJECT

public:
    explicit ReminderService(QObject* parent = nullptr);

    void setSettingsRepository(SettingsRepository* settingsRepo);

    void start();
    void stop();

    /// Exposed for testing / immediate check on unlock.
    void checkNow(const QDate& today = QDate::currentDate(), const QTime& now = QTime::currentTime());

signals:
    /// Emitted when the daily reminder fires for the shell notification sink. (§4.4).
    void notificationRequested(const QString& genericMessage);

private:
    SettingsRepository* m_settings = nullptr;
    QTimer m_timer;
    QDate m_lastFiredDate;
};

} // namespace moodboost
