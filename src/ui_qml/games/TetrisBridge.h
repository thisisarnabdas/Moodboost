// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "games/logic/GameMoodTuning.h"
#include "games/logic/TetrisEngine.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <array>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class GameAudio;
}

namespace moodboost::qml {

class MainBridge;

class MOODBOOST_QML_API TetrisBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by GamesBridge")

    Q_PROPERTY(int score READ score NOTIFY changed)
    Q_PROPERTY(int lines READ lines NOTIFY changed)
    Q_PROPERTY(int level READ level NOTIFY changed)
    Q_PROPERTY(int highScore READ highScore NOTIFY changed)
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(bool gameOver READ gameOver NOTIFY changed)
    Q_PROPERTY(QString actionText READ actionText NOTIFY changed)
    Q_PROPERTY(QVariantList board READ board NOTIFY changed)
    Q_PROPERTY(QVariantList activeCells READ activeCells NOTIFY changed)
    Q_PROPERTY(QVariantList nextCells READ nextCells NOTIFY changed)
    Q_PROPERTY(int nextType READ nextType NOTIFY changed)
    Q_PROPERTY(bool calmPalette READ calmPalette NOTIFY tuningChanged)

public:
    explicit TetrisBridge(MainBridge* app, GameAudio* audio, QObject* parent = nullptr);

    int score() const { return m_engine.score; }
    int lines() const { return m_engine.linesCleared; }
    int level() const { return m_engine.level; }
    int highScore() const { return m_highScore; }
    bool paused() const { return m_paused; }
    bool gameOver() const { return m_engine.gameOver; }
    QString actionText() const { return m_actionText; }
    QVariantList board() const;
    QVariantList activeCells() const;
    QVariantList nextCells() const;
    int nextType() const { return m_engine.nextType; }
    bool calmPalette() const { return m_tuning.calmPalette; }

    void applyMoodTuning(const GameMoodTuning& tuning);
    void refreshFromRepositories();

    Q_INVOKABLE void resetGame();
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void pauseKey();
    Q_INVOKABLE void pauseGame();
    Q_INVOKABLE void moveLeft();
    Q_INVOKABLE void moveRight();
    Q_INVOKABLE void softDrop();
    Q_INVOKABLE void rotateCW();
    Q_INVOKABLE void rotateCCW();
    Q_INVOKABLE void hardDrop();
    Q_INVOKABLE void handleEnter();
    Q_INVOKABLE void clearForLock();

signals:
    void changed();
    void tuningChanged();

private:
    void resetInternal();
    void updateGravityInterval();
    void afterAction();
    void onGravityTick();

    MainBridge* m_app = nullptr;
    GameAudio* m_audio = nullptr;

    TetrisEngine m_engine;
    // Cached board() result: QML re-reads the property for every cell
    // binding on each changed() (gravity tick / keypress), while the
    // locked board only changes when a piece locks. Snapshot compare
    // (200 ints) is far cheaper than rebuilding 200 QVariants; returning
    // the cache is a shared-copy. Cleared on lock.
    mutable QVariantList m_boardCache;
    mutable std::array<std::array<int, TetrisEngine::kCols>, TetrisEngine::kRows>
        m_boardCacheSnapshot{};
    mutable bool m_boardCacheValid = false;
    QTimer m_timer;
    bool m_paused = true;
    int m_highScore = 0;
    QString m_actionText;
    GameMoodTuning m_tuning;
};

} // namespace moodboost::qml
