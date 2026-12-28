// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "games/logic/BreathingLogic.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantAnimation>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class GameAudio;
}

namespace moodboost::qml {

class MainBridge;

class MOODBOOST_QML_API BreathingBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by GamesBridge")

    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(int pattern READ pattern NOTIFY changed)
    Q_PROPERTY(QString phaseLabel READ phaseLabel NOTIFY changed)
    Q_PROPERTY(int secondsRemaining READ secondsRemaining NOTIFY changed)
    Q_PROPERTY(int completedCycles READ completedCycles NOTIFY changed)
    Q_PROPERTY(int phaseIndex READ phaseIndex NOTIFY changed)
    Q_PROPERTY(qreal radiusRatio READ radiusRatio NOTIFY radiusChanged)
    Q_PROPERTY(qreal phaseStartRatio READ phaseStartRatio NOTIFY changed)
    Q_PROPERTY(qreal phaseEndRatio READ phaseEndRatio NOTIFY changed)
    Q_PROPERTY(int phaseDurationMs READ phaseDurationMs NOTIFY changed)

public:
    explicit BreathingBridge(MainBridge* app, GameAudio* audio, QObject* parent = nullptr);

    bool running() const { return m_logic.running(); }
    int pattern() const { return static_cast<int>(m_logic.pattern()); }
    QString phaseLabel() const { return m_phaseLabel; }
    int secondsRemaining() const { return m_logic.secondsRemaining(); }
    int completedCycles() const { return m_logic.completedCycles(); }
    int phaseIndex() const { return m_logic.phaseIndex(); }
    qreal radiusRatio() const { return m_radiusRatio; }
    qreal phaseStartRatio() const;
    qreal phaseEndRatio() const;
    int phaseDurationMs() const;

    Q_INVOKABLE void startSession();
    Q_INVOKABLE void endSession();
    Q_INVOKABLE void toggleSession();
    Q_INVOKABLE void setPattern(int pattern);
    Q_INVOKABLE void clearForLock();

signals:
    void changed();
    void radiusChanged();

private:
    void onSecondTick();
    void beginCurrentPhase();

    MainBridge* m_app = nullptr;
    GameAudio* m_audio = nullptr;

    BreathingLogic m_logic;
    QTimer m_secondTimer;
    QVariantAnimation m_radiusAnim;
    QString m_phaseLabel;
    qreal m_radiusRatio = 0.35;
};

} // namespace moodboost::qml
