// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "games/logic/GameMoodTuning.h"
#include "games/logic/MinesweeperBoard.h"

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class GameAudio;
}

namespace moodboost::qml {

class MainBridge;

class MOODBOOST_QML_API MinesweeperBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by GamesBridge")

    Q_PROPERTY(int difficulty READ difficulty NOTIFY changed)
    Q_PROPERTY(int cols READ cols NOTIFY changed)
    Q_PROPERTY(int rows READ rows NOTIFY changed)
    Q_PROPERTY(int totalMines READ totalMines NOTIFY changed)
    Q_PROPERTY(bool exploded READ exploded NOTIFY changed)
    Q_PROPERTY(bool won READ won NOTIFY changed)
    Q_PROPERTY(QVariantList cells READ cells NOTIFY changed)
    Q_PROPERTY(int remainingMines READ remainingMines NOTIFY hudChanged)
    Q_PROPERTY(int elapsedSeconds READ elapsedSeconds NOTIFY hudChanged)
    Q_PROPERTY(bool hasBestTime READ hasBestTime NOTIFY hudChanged)
    Q_PROPERTY(double bestTimeSeconds READ bestTimeSeconds NOTIFY hudChanged)
    Q_PROPERTY(bool calmPalette READ calmPalette NOTIFY tuningChanged)

public:
    explicit MinesweeperBridge(MainBridge* app, GameAudio* audio, QObject* parent = nullptr);

    int difficulty() const { return m_difficulty; }
    int cols() const { return m_board.cols; }
    int rows() const { return m_board.rows; }
    int totalMines() const { return m_board.totalMines; }
    bool exploded() const { return m_board.exploded; }
    bool won() const { return m_board.won; }
    QVariantList cells() const;
    int remainingMines() const { return m_board.totalMines - m_board.flaggedCount(); }
    int elapsedSeconds() const;
    bool hasBestTime() const { return m_hasBestTime; }
    double bestTimeSeconds() const { return m_bestTimeSeconds; }
    bool calmPalette() const { return m_tuning.calmPalette; }

    void applyMoodTuning(const GameMoodTuning& tuning);
    void refreshFromRepositories();

    Q_INVOKABLE void resetGame();
    Q_INVOKABLE void setDifficulty(int difficulty);
    Q_INVOKABLE void revealCell(int x, int y);
    Q_INVOKABLE void toggleFlag(int x, int y);
    Q_INVOKABLE void clearForLock();

signals:
    void changed();
    void hudChanged();
    void tuningChanged();

private:
    void resetInternal();
    void refreshBest();
    void onUiTick();
    QString currentVariantKey() const;

    MainBridge* m_app = nullptr;
    GameAudio* m_audio = nullptr;

    MinesweeperBoard m_board;
    QElapsedTimer m_elapsed;
    QTimer m_uiTimer;
    bool m_timerRunning = false;
    int m_difficulty = 0;
    int m_elapsedSeconds = 0;
    bool m_hasBestTime = false;
    double m_bestTimeSeconds = 0.0;
    GameMoodTuning m_tuning;
};

} // namespace moodboost::qml
