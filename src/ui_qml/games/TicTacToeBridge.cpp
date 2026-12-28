// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/TicTacToeBridge.h"

#include "games/GameAudio.h"
#include "repositories/AchievementRepository.h"
#include "repositories/GameStatsRepository.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QString>

namespace moodboost::qml {

TicTacToeBridge::TicTacToeBridge(MainBridge* app, GameAudio* audio, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_audio(audio) {
    resetBoardInternal();
}

void TicTacToeBridge::resetBoardInternal() {
    m_board.fill(0);
    m_finished = false;
    m_statusText = QCoreApplication::translate("TicTacToeWidget", "Your turn (X)");
    updateStats();
    emit changed();
}

QVariantList TicTacToeBridge::board() const {
    QVariantList cells;
    cells.reserve(9);
    for (int v : m_board) {
        cells.push_back(v);
    }
    return cells;
}

QString TicTacToeBridge::difficultyLabel() const {
    switch (m_difficulty) {
    case TicTacToeEngine::Difficulty::Easy:
        return QCoreApplication::translate("TicTacToeWidget", "Easy");
    case TicTacToeEngine::Difficulty::Hard:
        return QCoreApplication::translate("TicTacToeWidget", "Hard");
    case TicTacToeEngine::Difficulty::Medium:
        break;
    }
    return QCoreApplication::translate("TicTacToeWidget", "Medium");
}

void TicTacToeBridge::updateStats() {
    if (!m_app) {
        m_hasStats = false;
        m_wins = m_draws = m_losses = 0;
        return;
    }
    auto* stats = m_app->gameStatsRepository();
    if (!stats) {
        m_hasStats = false;
        m_wins = m_draws = m_losses = 0;
        return;
    }
    const GameStatRecord rec = stats->getOrDefault(QStringLiteral("tictactoe"),
                                                   TicTacToeEngine::difficultyVariantKey(m_difficulty));
    m_wins = rec.wins;
    m_draws = rec.draws;
    m_losses = rec.losses;
    m_hasStats = true;
}

void TicTacToeBridge::refreshStats() {
    updateStats();
    emit changed();
}

void TicTacToeBridge::setDifficulty(int difficulty) {
    if (difficulty < 0 || difficulty > 2) {
        return;
    }
    const auto next = static_cast<TicTacToeEngine::Difficulty>(difficulty);
    if (next == m_difficulty) {
        return;
    }
    m_difficulty = next;
    resetBoardInternal();
}

void TicTacToeBridge::newGame() {
    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    resetBoardInternal();
}

void TicTacToeBridge::cellClicked(int index) {
    if (m_finished || index < 0 || index >= 9 || m_board[index] != 0) {
        return;
    }

    m_board[index] = 1;
    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }

    const int status = TicTacToeEngine::evaluateBoardStatus(m_board);
    if (status != 0) {
        m_finished = true;
        const QString variant = TicTacToeEngine::difficultyVariantKey(m_difficulty);

        if (status == 1) {
            m_statusText = QCoreApplication::translate("TicTacToeWidget", "You win!");
            if (m_audio) {
                m_audio->play(QStringLiteral("win"));
            }
            if (m_app) {
                if (auto* stats = m_app->gameStatsRepository()) {
                    stats->recordMatchOutcome(QStringLiteral("tictactoe"), 1, variant);
                }
                if (m_difficulty == TicTacToeEngine::Difficulty::Hard) {
                    if (auto* achievements = m_app->achievementRepository()) {
                        achievements->unlock(QStringLiteral("ttt_hard_win"));
                    }
                }
            }
        } else {
            m_statusText = QCoreApplication::translate("TicTacToeWidget", "It's a draw!");
            if (m_audio) {
                m_audio->play(QStringLiteral("clear"));
            }
            if (m_app) {
                if (auto* stats = m_app->gameStatsRepository()) {
                    stats->recordMatchOutcome(QStringLiteral("tictactoe"), 0, variant);
                }
            }
        }
        updateStats();
        emit changed();
        return;
    }

    makeComputerMove();
    emit changed();
}

void TicTacToeBridge::makeComputerMove() {
    bool hasEmpty = false;
    for (int v : m_board) {
        if (v == 0) {
            hasEmpty = true;
            break;
        }
    }
    if (!hasEmpty) {
        return;
    }

    const int chosen = TicTacToeEngine::chooseComputerMove(m_board, m_difficulty);
    if (chosen < 0 || chosen >= 9 || m_board[chosen] != 0) {
        return;
    }

    m_board[chosen] = 2;

    const int status = TicTacToeEngine::evaluateBoardStatus(m_board);
    if (status != 0) {
        m_finished = true;
        const QString variant = TicTacToeEngine::difficultyVariantKey(m_difficulty);
        if (status == 2) {
            m_statusText = QCoreApplication::translate("TicTacToeWidget", "Computer wins!");
            if (m_audio) {
                m_audio->play(QStringLiteral("gameover"));
            }
            if (m_app) {
                if (auto* stats = m_app->gameStatsRepository()) {
                    stats->recordMatchOutcome(QStringLiteral("tictactoe"), -1, variant);
                }
            }
        } else {
            m_statusText = QCoreApplication::translate("TicTacToeWidget", "It's a draw!");
            if (m_audio) {
                m_audio->play(QStringLiteral("clear"));
            }
            if (m_app) {
                if (auto* stats = m_app->gameStatsRepository()) {
                    stats->recordMatchOutcome(QStringLiteral("tictactoe"), 0, variant);
                }
            }
        }
        updateStats();
    } else {
        m_statusText = QCoreApplication::translate("TicTacToeWidget", "Your turn (X)");
    }
}

void TicTacToeBridge::clearForLock() {
    m_board.fill(0);
    m_finished = false;
    m_difficulty = TicTacToeEngine::Difficulty::Medium;
    m_statusText = QCoreApplication::translate("TicTacToeWidget", "Your turn (X)");
    m_hasStats = false;
    m_wins = m_draws = m_losses = 0;
    emit changed();
}

} // namespace moodboost::qml
