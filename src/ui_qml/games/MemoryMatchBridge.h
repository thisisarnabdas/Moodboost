// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "games/logic/MemoryMatchLogic.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class GameAudio;
}

namespace moodboost::qml {

class MainBridge;

class MOODBOOST_QML_API MemoryMatchBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by GamesBridge")

    Q_PROPERTY(QVariantList cards READ cards NOTIFY changed)
    Q_PROPERTY(int pairsFound READ pairsFound NOTIFY changed)
    Q_PROPERTY(int attempts READ attempts NOTIFY changed)
    Q_PROPERTY(int elapsedSeconds READ elapsedSeconds NOTIFY hudChanged)
    Q_PROPERTY(bool hasBestTime READ hasBestTime NOTIFY changed)
    Q_PROPERTY(double bestTimeSeconds READ bestTimeSeconds NOTIFY changed)

public:
    explicit MemoryMatchBridge(MainBridge* app, GameAudio* audio, QObject* parent = nullptr);

    QVariantList cards() const;
    int pairsFound() const { return m_logic.pairsFound; }
    int attempts() const { return m_logic.attempts; }
    int elapsedSeconds() const;
    bool hasBestTime() const { return m_hasBestTime; }
    double bestTimeSeconds() const { return m_bestTimeSeconds; }

    void refreshFromRepositories();

    Q_INVOKABLE void resetGame();
    Q_INVOKABLE void pickCard(int index);
    Q_INVOKABLE void clearForLock();

signals:
    void changed();
    // Elapsed-seconds only: the 1s UI tick must not rebuild the card list
    // (changed() re-reads cards and recreates every delegate).
    void hudChanged();

private:
    void resetInternal();
    void refreshBest();
    void onUiTick();

    MainBridge* m_app = nullptr;
    GameAudio* m_audio = nullptr;

    MemoryMatchLogic m_logic;
    QElapsedTimer m_elapsed;
    QTimer m_uiTimer;
    QTimer m_hideTimer;
    int m_pendingFirst = -1;
    int m_pendingSecond = -1;
    int m_elapsedSeconds = 0;
    bool m_hasBestTime = false;
    double m_bestTimeSeconds = 0.0;
};

} // namespace moodboost::qml
