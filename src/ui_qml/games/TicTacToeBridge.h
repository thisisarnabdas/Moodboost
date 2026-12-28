// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#define MOODBOOST_TICTACTOE_WIDGET_CLASS 1
#include "games/logic/TicTacToeEngine.h"
#undef MOODBOOST_TICTACTOE_WIDGET_CLASS

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <array>

namespace moodboost {
class GameAudio;
}

namespace moodboost::qml {

class MainBridge;

class MOODBOOST_QML_API TicTacToeBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by GamesBridge")

    Q_PROPERTY(QVariantList board READ board NOTIFY changed)
    Q_PROPERTY(int difficulty READ difficulty NOTIFY changed)
    Q_PROPERTY(QString difficultyLabel READ difficultyLabel NOTIFY changed)
    Q_PROPERTY(QString statusText READ statusText NOTIFY changed)
    Q_PROPERTY(bool finished READ finished NOTIFY changed)
    Q_PROPERTY(bool hasStats READ hasStats NOTIFY changed)
    Q_PROPERTY(int wins READ wins NOTIFY changed)
    Q_PROPERTY(int draws READ draws NOTIFY changed)
    Q_PROPERTY(int losses READ losses NOTIFY changed)

public:
    explicit TicTacToeBridge(MainBridge* app, GameAudio* audio, QObject* parent = nullptr);

    QVariantList board() const;
    int difficulty() const { return static_cast<int>(m_difficulty); }
    QString difficultyLabel() const;
    QString statusText() const { return m_statusText; }
    bool finished() const { return m_finished; }
    bool hasStats() const { return m_hasStats; }
    int wins() const { return m_wins; }
    int draws() const { return m_draws; }
    int losses() const { return m_losses; }

    void refreshStats();

    /// Difficulty: 0 = Easy, 1 = Medium, 2 = Hard. Resets the board (no click sound).
    Q_INVOKABLE void setDifficulty(int difficulty);
    Q_INVOKABLE void newGame();
    Q_INVOKABLE void cellClicked(int index);
    Q_INVOKABLE void clearForLock();

signals:
    void changed();

private:
    void resetBoardInternal();
    void makeComputerMove();
    void updateStats();

    MainBridge* m_app = nullptr;
    GameAudio* m_audio = nullptr;

    std::array<int, 9> m_board{};
    TicTacToeEngine::Difficulty m_difficulty = TicTacToeEngine::Difficulty::Medium;
    bool m_finished = false;
    QString m_statusText;
    bool m_hasStats = false;
    int m_wins = 0;
    int m_draws = 0;
    int m_losses = 0;
};

} // namespace moodboost::qml
