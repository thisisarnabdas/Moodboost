// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

class QEvent;

namespace moodboost {

class IdleLockService : public QObject {
    Q_OBJECT

public:
    explicit IdleLockService(QObject* parent = nullptr);

    void setTimeoutMinutes(int minutes); // clamped 1..60, default 5 (§2.6)
    int timeoutMinutes() const noexcept { return m_timeoutMinutes; }

    void setLockOnMinimize(bool enabled) noexcept { m_lockOnMinimize = enabled; }
    bool lockOnMinimize() const noexcept { return m_lockOnMinimize; }

    void setArmed(bool armed);
    bool isArmed() const noexcept { return m_armed; }

    void resetIdleTimer();

signals:
    void lockRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void onTimerFired();

    QTimer m_timer;
    // Last user-activity timestamp. The event filter runs app-wide and
    // MouseMove/Touch events arrive at display rate; recording a timestamp
    // is far cheaper than restarting the QTimer (re-registering with the
    // event loop) for every event. The timer re-arms for the remainder
    // when it fires early relative to the last activity, so lock still
    // happens a full timeout after the last activity.
    QElapsedTimer m_lastActivity;
    int m_timeoutMinutes = 5;
    bool m_lockOnMinimize = false;
    bool m_armed = false;
};

} // namespace moodboost
