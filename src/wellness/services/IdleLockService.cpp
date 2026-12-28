// SPDX-License-Identifier: GPL-3.0-or-later
#include "services/IdleLockService.h"
#include <QEvent>

#include <QCoreApplication>
#include <QWindow>
#include <algorithm>

namespace moodboost {

IdleLockService::IdleLockService(QObject* parent)
    : QObject(parent) {
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &IdleLockService::onTimerFired);
}

void IdleLockService::setTimeoutMinutes(int minutes) {
    m_timeoutMinutes = std::clamp(minutes, 1, 60);
    if (m_armed) {
        resetIdleTimer();
    }
}

void IdleLockService::setArmed(bool armed) {
    if (m_armed == armed) {
        if (m_armed) {
            resetIdleTimer();
        }
        return;
    }

    m_armed = armed;
    if (m_armed) {
        if (QCoreApplication* app = QCoreApplication::instance()) {
            app->installEventFilter(this);
        }
        resetIdleTimer();
    } else {
        m_timer.stop();
        if (QCoreApplication* app = QCoreApplication::instance()) {
            app->removeEventFilter(this);
        }
    }
}

void IdleLockService::resetIdleTimer() {
    if (!m_armed) {
        return;
    }
    m_lastActivity.restart();
    m_timer.start(m_timeoutMinutes * 60 * 1000);
}

void IdleLockService::onTimerFired() {
    if (!m_armed) {
        return;
    }
    const qint64 timeoutMs = static_cast<qint64>(m_timeoutMinutes) * 60 * 1000;
    const qint64 idleMs = m_lastActivity.isValid() ? m_lastActivity.elapsed() : timeoutMs;
    if (idleMs < timeoutMs) {
        // Activity arrived after this timer was armed; wait out the rest
        // of the idle window instead of locking early.
        m_timer.start(static_cast<int>(timeoutMs - idleMs));
        return;
    }
    emit lockRequested();
}

bool IdleLockService::eventFilter(QObject* watched, QEvent* event) {
    if (!m_armed || !event) {
        return QObject::eventFilter(watched, event);
    }

    switch (event->type()) {
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::Wheel:
    case QEvent::KeyPress:
    case QEvent::KeyRelease:
    case QEvent::TouchBegin:
        m_lastActivity.restart();
        break;
    case QEvent::WindowStateChange:
        if (m_lockOnMinimize) {
            if (auto* w = qobject_cast<QWindow*>(watched)) {
                if (w->visibility() == QWindow::Minimized
                    || w->windowStates().testFlag(Qt::WindowMinimized)) {
                    emit lockRequested();
                }
            }
        }
        break;
    default:
        break;
    }

    return QObject::eventFilter(watched, event);
}

} // namespace moodboost
