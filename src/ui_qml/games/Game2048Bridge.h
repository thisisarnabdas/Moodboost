// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "games/logic/Board2048.h"
#include "games/logic/GameMoodTuning.h"

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class GameAudio;
}

namespace moodboost::qml {

class MainBridge;

class MOODBOOST_QML_API Game2048Bridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by GamesBridge")

    Q_PROPERTY(QVariantList board READ board NOTIFY changed)
    Q_PROPERTY(int score READ score NOTIFY changed)
    Q_PROPERTY(int highScore READ highScore NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool gameOver READ gameOver NOTIFY changed)
    Q_PROPERTY(bool calmPalette READ calmPalette NOTIFY tuningChanged)

public:
    explicit Game2048Bridge(MainBridge* app, GameAudio* audio, QObject* parent = nullptr);

    QVariantList board() const;
    int score() const { return m_board.score; }
    int highScore() const { return m_highScore; }
    bool canUndo() const { return m_hasUndo; }
    bool gameOver() const { return !m_board.canMove(); }
    bool calmPalette() const { return m_tuning.calmPalette; }

    void applyMoodTuning(const GameMoodTuning& tuning);
    void refreshFromRepositories();

    /// Direction: 0 = Left, 1 = Right, 2 = Up, 3 = Down.
    Q_INVOKABLE void move(int direction);
    Q_INVOKABLE void resetGame();
    Q_INVOKABLE void undoMove();
    Q_INVOKABLE void clearForLock();

signals:
    void changed();
    void tuningChanged();

private:
    void resetInternal();
    void spawnFreshBoard();
    void performMove(Board2048::Direction dir);

    MainBridge* m_app = nullptr;
    GameAudio* m_audio = nullptr;

    Board2048 m_board;
    Board2048 m_prevBoard;
    bool m_hasUndo = false;
    int m_highScore = 0;
    GameMoodTuning m_tuning;
};

} // namespace moodboost::qml
