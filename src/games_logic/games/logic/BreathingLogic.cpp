// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/logic/BreathingLogic.h"

#include <QCoreApplication>

namespace moodboost {

QString BreathingLogic::PhaseSpec::label() const {
    return BreathingLogic::labelFor(kind);
}

QString BreathingLogic::labelFor(PhaseKind kind) {
    switch (kind) {
    case PhaseKind::Inhale:
        return QCoreApplication::translate("BreathingExerciseWidget", "Inhale");
    case PhaseKind::Hold:
        return QCoreApplication::translate("BreathingExerciseWidget", "Hold");
    case PhaseKind::Exhale:
        return QCoreApplication::translate("BreathingExerciseWidget", "Exhale");
    }
    return QCoreApplication::translate("BreathingExerciseWidget", "Inhale");
}

QVector<BreathingLogic::PhaseSpec> BreathingLogic::phasesFor(Pattern pattern) {
    if (pattern == Pattern::Calm_4_7_8) {
        return {
            {PhaseKind::Inhale, 4, 0.35, 0.88},
            {PhaseKind::Hold,   7, 0.88, 0.88},
            {PhaseKind::Exhale, 8, 0.88, 0.35}
        };
    }
    return {
        {PhaseKind::Inhale, 4, 0.35, 0.88},
        {PhaseKind::Hold,   4, 0.88, 0.88},
        {PhaseKind::Exhale, 4, 0.88, 0.35},
        {PhaseKind::Hold,   4, 0.35, 0.35}
    };
}

BreathingLogic::BreathingLogic() {
    m_phases = phasesFor(m_pattern);
}

void BreathingLogic::setPattern(Pattern pattern) {
    m_pattern = pattern;
    m_phases = phasesFor(m_pattern);
}

void BreathingLogic::start() {
    m_running = true;
    m_completedCycles = 0;
    enterPhase(0);
}

void BreathingLogic::stop() {
    m_running = false;
    m_phaseIndex = 0;
    m_secondsRemaining = 0;
}

void BreathingLogic::reset() {
    stop();
    m_completedCycles = 0;
}

BreathingLogic::TickResult BreathingLogic::tick() {
    TickResult result;
    if (!m_running) {
        return result;
    }

    --m_secondsRemaining;
    if (m_secondsRemaining <= 0) {
        int nextIdx = m_phaseIndex + 1;
        if (nextIdx >= m_phases.size()) {
            nextIdx = 0;
            ++m_completedCycles;
            result.cycleCompleted = true;
        }
        enterPhase(nextIdx);
        result.phaseChanged = true;
    }
    return result;
}

void BreathingLogic::enterPhase(int phaseIdx) {
    if (m_phases.isEmpty()) {
        return;
    }
    m_phaseIndex = phaseIdx % m_phases.size();
    m_secondsRemaining = m_phases.at(m_phaseIndex).seconds;
}

BreathingLogic::PhaseSpec BreathingLogic::currentPhase() const {
    if (m_phases.isEmpty()) {
        return PhaseSpec{};
    }
    return m_phases.at(m_phaseIndex);
}

} // namespace moodboost
