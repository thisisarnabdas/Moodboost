// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "games/logic/GameMoodTuning.h"
#include "games/logic/SnakeLogic.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class GameAudio;
}

namespace moodboost::qml {

class MainBridge;

class MOODBOOST_QML_API SnakeGameBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by GamesBridge")

    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(bool gameOver READ gameOver NOTIFY changed)
    Q_PROPERTY(int score READ score NOTIFY changed)
    Q_PROPERTY(int highScore READ highScore NOTIFY changed)
    Q_PROPERTY(int cols READ cols CONSTANT)
    Q_PROPERTY(int rows READ rows CONSTANT)
    Q_PROPERTY(QVariantList snakeCells READ snakeCells NOTIFY changed)
    Q_PROPERTY(QVariantMap food READ food NOTIFY changed)
    Q_PROPERTY(QString actionText READ actionText NOTIFY changed)
    Q_PROPERTY(QString statusText READ statusText NOTIFY changed)
    Q_PROPERTY(bool calmPalette READ calmPalette NOTIFY tuningChanged)

public:
    explicit SnakeGameBridge(MainBridge* app, GameAudio* audio, QObject* parent = nullptr);

    bool paused() const { return m_paused; }
    bool gameOver() const { return m_logic.gameOver; }
    int score() const { return m_logic.score; }
    int highScore() const { return m_highScore; }
    int cols() const { return SnakeLogic::kCols; }
    int rows() const { return SnakeLogic::kRows; }
    QVariantList snakeCells() const;
    QVariantMap food() const;
    QString actionText() const { return m_actionText; }
    QString statusText() const;
    bool calmPalette() const { return m_tuning.calmPalette; }

    void applyMoodTuning(const GameMoodTuning& tuning);
    void refreshFromRepositories();

    Q_INVOKABLE void resetGame();
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void pauseKey();
    Q_INVOKABLE void pauseGame();
    Q_INVOKABLE void handleDirection(int dx, int dy);
    Q_INVOKABLE void handleEnter();
    Q_INVOKABLE void clearForLock();

signals:
    void changed();
    void tuningChanged();

private:
    void resetInternal();
    void updateInterval();
    void onTick();
    void setActionText(const QString& text);

    MainBridge* m_app = nullptr;
    GameAudio* m_audio = nullptr;

    SnakeLogic m_logic;
    QTimer m_timer;
    int m_highScore = 0;
    bool m_paused = true;
    QString m_actionText;
    GameMoodTuning m_tuning;
};

} // namespace moodboost::qml
