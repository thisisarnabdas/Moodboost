// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/Game2048Bridge.h"

#include "games/GameAudio.h"
#include "repositories/AchievementRepository.h"
#include "repositories/GameStatsRepository.h"
#include "core/MainBridge.h"

#include <algorithm>

namespace moodboost::qml {

Game2048Bridge::Game2048Bridge(MainBridge* app, GameAudio* audio, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_audio(audio) {
    resetInternal();
}

void Game2048Bridge::spawnFreshBoard() {
    m_board = Board2048{};
    m_prevBoard = Board2048{};
    m_hasUndo = false;
    m_board.spawnRandomTile();
    m_board.spawnRandomTile();
}

void Game2048Bridge::resetInternal() {
    spawnFreshBoard();
    if (m_app) {
        if (auto* stats = m_app->gameStatsRepository()) {
            m_highScore = std::max(m_highScore, stats->getOrDefault(QStringLiteral("2048")).highScore);
        }
    }
    emit changed();
}

void Game2048Bridge::refreshFromRepositories() {
    if (m_app) {
        if (auto* stats = m_app->gameStatsRepository()) {
            m_highScore = std::max(m_highScore, stats->getOrDefault(QStringLiteral("2048")).highScore);
            emit changed();
        }
    }
}

void Game2048Bridge::applyMoodTuning(const GameMoodTuning& tuning) {
    m_tuning = tuning;
    emit tuningChanged();
}

QVariantList Game2048Bridge::board() const {
    QVariantList cells;
    cells.reserve(16);
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            cells.push_back(m_board.grid[r][c]);
        }
    }
    return cells;
}

void Game2048Bridge::resetGame() {
    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    resetInternal();
}

void Game2048Bridge::undoMove() {
    if (!m_hasUndo) {
        return;
    }
    m_board = m_prevBoard;
    m_hasUndo = false;
    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    emit changed();
}

void Game2048Bridge::move(int direction) {
    switch (direction) {
    case 0:
        performMove(Board2048::Direction::Left);
        break;
    case 1:
        performMove(Board2048::Direction::Right);
        break;
    case 2:
        performMove(Board2048::Direction::Up);
        break;
    case 3:
        performMove(Board2048::Direction::Down);
        break;
    default:
        break;
    }
}

void Game2048Bridge::performMove(Board2048::Direction dir) {
    const Board2048 snapshot = m_board;
    if (!m_board.move(dir)) {
        return;
    }

    m_prevBoard = snapshot;
    m_hasUndo = true;
    m_board.spawnRandomTile();

    if (m_board.score > m_highScore) {
        m_highScore = m_board.score;
    }

    if (m_app) {
        if (auto* stats = m_app->gameStatsRepository()) {
            stats->recordScore(QStringLiteral("2048"), m_board.score);
        }
        if (auto* achievements = m_app->achievementRepository()) {
            const int mx = m_board.maxTile();
            if (mx >= 512) {
                achievements->unlock(QStringLiteral("2048_512"));
            }
            if (mx >= 2048) {
                achievements->unlock(QStringLiteral("2048_2048"));
            }
        }
    }

    if (m_audio) {
        if (!m_board.canMove()) {
            m_audio->play(QStringLiteral("gameover"));
        } else if (m_board.score > snapshot.score) {
            m_audio->play(QStringLiteral("pickup"));
        } else {
            m_audio->play(QStringLiteral("click"));
        }
    }

    emit changed();
}

void Game2048Bridge::clearForLock() {
    spawnFreshBoard();
    m_highScore = 0;
    m_tuning = GameMoodTuning{};
    emit tuningChanged();
    emit changed();
}

} // namespace moodboost::qml
