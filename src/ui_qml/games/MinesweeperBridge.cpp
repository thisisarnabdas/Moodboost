// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/MinesweeperBridge.h"

#include "games/GameAudio.h"
#include "repositories/AchievementRepository.h"
#include "repositories/GameStatsRepository.h"
#include "core/MainBridge.h"

#include <QVariantMap>

namespace moodboost::qml {

MinesweeperBridge::MinesweeperBridge(MainBridge* app, GameAudio* audio, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_audio(audio) {
    m_uiTimer.setInterval(250);
    connect(&m_uiTimer, &QTimer::timeout, this, &MinesweeperBridge::onUiTick);
    resetInternal();
}

QString MinesweeperBridge::currentVariantKey() const {
    switch (m_difficulty) {
    case 1:
        return QStringLiteral("intermediate");
    case 2:
        return QStringLiteral("expert");
    default:
        return QStringLiteral("beginner");
    }
}

void MinesweeperBridge::resetInternal() {
    m_uiTimer.stop();
    m_elapsed.invalidate();
    m_timerRunning = false;
    m_elapsedSeconds = 0;

    if (m_difficulty == 1) {
        m_board.reset(16, 16, 40);
    } else if (m_difficulty == 2) {
        m_board.reset(30, 16, 99);
    } else {
        m_board.reset(9, 9, 10);
    }

    refreshBest();
    emit hudChanged();
    emit changed();
}

void MinesweeperBridge::refreshBest() {
    if (!m_app) {
        m_hasBestTime = false;
        m_bestTimeSeconds = 0.0;
        return;
    }
    auto* stats = m_app->gameStatsRepository();
    if (!stats) {
        m_hasBestTime = false;
        m_bestTimeSeconds = 0.0;
        return;
    }
    const auto rec = stats->getOrDefault(QStringLiteral("minesweeper"), currentVariantKey());
    if (rec.bestTimeMs.has_value()) {
        m_hasBestTime = true;
        m_bestTimeSeconds = static_cast<double>(*rec.bestTimeMs) / 1000.0;
    } else {
        m_hasBestTime = false;
        m_bestTimeSeconds = 0.0;
    }
}

void MinesweeperBridge::refreshFromRepositories() {
    refreshBest();
    emit hudChanged();
}

void MinesweeperBridge::applyMoodTuning(const GameMoodTuning& tuning) {
    m_tuning = tuning;
    emit tuningChanged();
}

QVariantList MinesweeperBridge::cells() const {
    QVariantList result;
    result.reserve(m_board.cells.size());
    for (int y = 0; y < m_board.rows; ++y) {
        for (int x = 0; x < m_board.cols; ++x) {
            const auto& c = m_board.cells.at(m_board.idx(x, y));
            QVariantMap cell;
            cell.insert(QStringLiteral("x"), x);
            cell.insert(QStringLiteral("y"), y);
            cell.insert(QStringLiteral("revealed"), c.revealed);
            cell.insert(QStringLiteral("flagged"), c.flagged);
            cell.insert(QStringLiteral("hasMine"), c.hasMine);
            cell.insert(QStringLiteral("adjacent"), c.adjacentMines);
            cell.insert(QStringLiteral("explodedMine"), m_board.exploded && c.hasMine);
            cell.insert(QStringLiteral("hitMine"), c.revealed && c.hasMine);
            result.push_back(cell);
        }
    }
    return result;
}

int MinesweeperBridge::elapsedSeconds() const {
    return m_elapsedSeconds;
}

void MinesweeperBridge::onUiTick() {
    if (!m_elapsed.isValid()) {
        return;
    }
    const int sec = static_cast<int>(m_elapsed.elapsed() / 1000);
    if (sec != m_elapsedSeconds) {
        m_elapsedSeconds = sec;
        emit hudChanged();
    }
}

void MinesweeperBridge::resetGame() {
    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    resetInternal();
}

void MinesweeperBridge::setDifficulty(int difficulty) {
    if (difficulty < 0 || difficulty > 2 || difficulty == m_difficulty) {
        return;
    }
    m_difficulty = difficulty;
    resetInternal();
}

void MinesweeperBridge::revealCell(int x, int y) {
    if (m_board.exploded || m_board.won) {
        return;
    }

    if (!m_timerRunning) {
        m_elapsed.start();
        m_elapsedSeconds = 0;
        m_uiTimer.start();
        m_timerRunning = true;
    }

    const int result = m_board.revealIterative(x, y);
    if (result == -1) {
        m_elapsedSeconds = static_cast<int>(m_elapsed.elapsed() / 1000);
        m_uiTimer.stop();
        m_timerRunning = false;
        if (m_audio) {
            m_audio->play(QStringLiteral("gameover"));
        }
    } else if (result > 0) {
        if (m_board.checkWinCondition()) {
            const qint64 elapsedMs = m_elapsed.elapsed();
            m_elapsedSeconds = static_cast<int>(elapsedMs / 1000);
            m_uiTimer.stop();
            m_timerRunning = false;
            if (m_audio) {
                m_audio->play(QStringLiteral("win"));
            }
            if (m_app) {
                if (auto* stats = m_app->gameStatsRepository()) {
                    stats->recordCompletionTime(QStringLiteral("minesweeper"), elapsedMs, currentVariantKey());
                }
                if (auto* achievements = m_app->achievementRepository()) {
                    achievements->unlock(QStringLiteral("minesweeper_win"));
                }
            }
            refreshBest();
        } else if (m_audio) {
            m_audio->play(QStringLiteral("click"));
        }
    }

    emit hudChanged();
    emit changed();
}

void MinesweeperBridge::toggleFlag(int x, int y) {
    if (m_board.exploded || m_board.won) {
        return;
    }
    m_board.toggleFlag(x, y);
    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    if (m_elapsed.isValid()) {
        m_elapsedSeconds = static_cast<int>(m_elapsed.elapsed() / 1000);
    }
    emit hudChanged();
    emit changed();
}

void MinesweeperBridge::clearForLock() {
    m_uiTimer.stop();
    m_elapsed.invalidate();
    m_timerRunning = false;
    m_elapsedSeconds = 0;
    m_difficulty = 0;
    m_board.reset(9, 9, 10);
    m_hasBestTime = false;
    m_bestTimeSeconds = 0.0;
    m_tuning = GameMoodTuning{};
    emit tuningChanged();
    emit hudChanged();
    emit changed();
}

} // namespace moodboost::qml
