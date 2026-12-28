// SPDX-License-Identifier: GPL-3.0-or-later
#include "services/ReminderService.h"

#include "repositories/SettingsRepository.h"

namespace moodboost {

namespace {

constexpr int kReminderPollIntervalMs = 60 * 1000;
constexpr int kLateFireGraceSeconds = 3600;

} // namespace

ReminderService::ReminderService(QObject* parent)
    : QObject(parent) {
    // Minute-scale poll with a 1h grace window: let the OS coalesce wakeups.
    m_timer.setTimerType(Qt::VeryCoarseTimer);
    m_timer.setInterval(kReminderPollIntervalMs);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        checkNow();
    });
}

void ReminderService::setSettingsRepository(SettingsRepository* settingsRepo) {
    m_settings = settingsRepo;
}

void ReminderService::start() {
    m_timer.start();
}

void ReminderService::stop() {
    m_timer.stop();
}

void ReminderService::checkNow(const QDate& today, const QTime& now) {
    if (!m_settings || !m_settings->dailyReminderEnabled()) {
        return;
    }
    if (!today.isValid() || !now.isValid() || m_lastFiredDate == today) {
        return;
    }

    const QString timeStr = m_settings->reminderTime().trimmed();
    QTime targetTime = QTime::fromString(timeStr, QStringLiteral("HH:mm"));
    if (!targetTime.isValid()) {
        targetTime = QTime::fromString(timeStr, QStringLiteral("H:mm"));
    }
    if (!targetTime.isValid()) {
        return;
    }

    const bool exactMinuteMatch = (now.hour() == targetTime.hour() && now.minute() == targetTime.minute());
    const bool withinGraceWindow = (now >= targetTime && targetTime.secsTo(now) <= kLateFireGraceSeconds);
    if (!exactMinuteMatch && !withinGraceWindow) {
        return;
    }

    m_lastFiredDate = today;

    // Privacy rule: reminder notifications must use generic text with zero mood or journal details.
    const QString genericMessage = tr("Time for your daily check-in.");

    emit notificationRequested(genericMessage);
}

} // namespace moodboost
