// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QVector>

namespace moodboost {

class BreathingLogic {
public:
    enum class Pattern {
        Box_4_4_4_4, // Inhale 4s, Hold 4s, Exhale 4s, Hold 4s
        Calm_4_7_8   // Inhale 4s, Hold 7s, Exhale 8s
    };

    enum class PhaseKind {
        Inhale,
        Hold,
        Exhale
    };

    struct PhaseSpec {
        PhaseKind kind = PhaseKind::Inhale;
        int seconds = 4;
        double startRadiusRatio = 0.35;
        double endRadiusRatio = 0.88;

        /// Translated with the BreathingExerciseWidget context.
        QString label() const;
    };

    struct TickResult {
        bool phaseChanged = false;
        bool cycleCompleted = false;
    };

    static QVector<PhaseSpec> phasesFor(Pattern pattern);
    static QString labelFor(PhaseKind kind);

    BreathingLogic();

    void setPattern(Pattern pattern);
    Pattern pattern() const { return m_pattern; }
    const QVector<PhaseSpec>& phases() const { return m_phases; }

    /// Starts a session: running = true, completedCycles = 0, enters phase 0.
    void start();

    /// Ends the session: running = false, phase index 0, seconds remaining 0.
    void stop();

    /// Full reset: stopped and completed cycles cleared (used when locking).
    void reset();

    /// Advances one second. Enters the next phase (and wraps cycles) when the countdown hits 0.
    TickResult tick();

    void enterPhase(int phaseIdx);

    bool running() const { return m_running; }
    int phaseIndex() const { return m_phaseIndex; }
    int secondsRemaining() const { return m_secondsRemaining; }
    int completedCycles() const { return m_completedCycles; }
    PhaseSpec currentPhase() const;

private:
    Pattern m_pattern = Pattern::Box_4_4_4_4;
    QVector<PhaseSpec> m_phases;
    int m_phaseIndex = 0;
    int m_secondsRemaining = 0;
    int m_completedCycles = 0;
    bool m_running = false;
};

} // namespace moodboost
