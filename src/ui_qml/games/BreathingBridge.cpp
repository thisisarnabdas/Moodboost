// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/BreathingBridge.h"
#include <QEasingCurve>

#include "games/GameAudio.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <algorithm>

namespace moodboost::qml {

BreathingBridge::BreathingBridge(MainBridge* app, GameAudio* audio, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_audio(audio) {
    m_phaseLabel = QCoreApplication::translate("BreathingExerciseWidget", "Ready to breathe");
    m_secondTimer.setInterval(1000);
    m_radiusAnim.setEasingCurve(QEasingCurve::InOutSine);

    connect(&m_secondTimer, &QTimer::timeout, this, &BreathingBridge::onSecondTick);
    connect(&m_radiusAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& val) {
        m_radiusRatio = std::clamp(val.toDouble(), 0.2, 1.0);
        emit radiusChanged();
    });
}

qreal BreathingBridge::phaseStartRatio() const {
    return m_logic.currentPhase().startRadiusRatio;
}

qreal BreathingBridge::phaseEndRatio() const {
    return m_logic.currentPhase().endRadiusRatio;
}

int BreathingBridge::phaseDurationMs() const {
    return m_logic.currentPhase().seconds * 1000;
}

void BreathingBridge::startSession() {
    m_logic.start();
    beginCurrentPhase();
    m_secondTimer.start();
    emit changed();
}

void BreathingBridge::endSession() {
    m_logic.stop();
    m_secondTimer.stop();
    m_radiusAnim.stop();
    m_phaseLabel = QCoreApplication::translate("BreathingExerciseWidget", "Ready to breathe");
    m_radiusRatio = 0.35;
    emit radiusChanged();
    emit changed();
}

void BreathingBridge::toggleSession() {
    if (m_logic.running()) {
        endSession();
    } else {
        startSession();
    }
}

void BreathingBridge::setPattern(int pattern) {
    if (pattern < 0 || pattern > 1) {
        return;
    }
    const auto next = static_cast<BreathingLogic::Pattern>(pattern);
    if (next == m_logic.pattern()) {
        if (m_logic.running()) {
            endSession();
        }
        return;
    }
    if (m_logic.running()) {
        endSession();
    }
    m_logic.setPattern(next);
    emit changed();
}

void BreathingBridge::onSecondTick() {
    if (!m_logic.running()) {
        return;
    }

    const BreathingLogic::TickResult result = m_logic.tick();
    if (result.phaseChanged) {
        beginCurrentPhase();
    }
    emit changed();
}

void BreathingBridge::beginCurrentPhase() {
    const BreathingLogic::PhaseSpec spec = m_logic.currentPhase();
    m_phaseLabel = spec.label();

    m_radiusAnim.stop();
    m_radiusAnim.setDuration(spec.seconds * 1000);
    m_radiusAnim.setStartValue(spec.startRadiusRatio);
    m_radiusAnim.setEndValue(spec.endRadiusRatio);
    m_radiusAnim.start();

    if (m_audio) {
        m_audio->play(QStringLiteral("chime"));
    }
}

void BreathingBridge::clearForLock() {
    m_secondTimer.stop();
    m_radiusAnim.stop();
    m_logic.reset();
    m_logic.setPattern(BreathingLogic::Pattern::Box_4_4_4_4);
    m_phaseLabel = QCoreApplication::translate("BreathingExerciseWidget", "Ready to breathe");
    m_radiusRatio = 0.35;
    emit radiusChanged();
    emit changed();
}

} // namespace moodboost::qml
