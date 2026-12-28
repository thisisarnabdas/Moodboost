// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/TetrisBridge.h"

#include "games/GameAudio.h"
#include "repositories/AchievementRepository.h"
#include "repositories/GameStatsRepository.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QPoint>
#include <QVariantMap>
#include <algorithm>

namespace moodboost::qml {

TetrisBridge::TetrisBridge(MainBridge* app, GameAudio* audio, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_audio(audio) {
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &TetrisBridge::onGravityTick);
    resetInternal();
}

void TetrisBridge::resetInternal() {
    m_timer.stop();
    m_engine.reset();
    m_paused = true;
    m_actionText = QCoreApplication::translate("TetrisWidget", "Start");
    if (m_app) {
        if (auto* stats = m_app->gameStatsRepository()) {
            m_highScore = std::max(m_highScore, stats->getOrDefault(QStringLiteral("tetris")).highScore);
        }
    }
    updateGravityInterval();
    emit changed();
}

void TetrisBridge::refreshFromRepositories() {
    if (m_app) {
        if (auto* stats = m_app->gameStatsRepository()) {
            m_highScore = std::max(m_highScore, stats->getOrDefault(QStringLiteral("tetris")).highScore);
            emit changed();
        }
    }
}

void TetrisBridge::applyMoodTuning(const GameMoodTuning& tuning) {
    m_tuning = tuning;
    updateGravityInterval();
    emit tuningChanged();
}

QVariantList TetrisBridge::board() const {
    if (m_boardCacheValid && m_boardCacheSnapshot == m_engine.board) {
        return m_boardCache;
    }
    QVariantList cells;
    cells.reserve(TetrisEngine::kCols * TetrisEngine::kRows);
    for (int r = 0; r < TetrisEngine::kRows; ++r) {
        for (int c = 0; c < TetrisEngine::kCols; ++c) {
            cells.push_back(m_engine.board[r][c]);
        }
    }
    m_boardCache = cells;
    m_boardCacheSnapshot = m_engine.board;
    m_boardCacheValid = true;
    return cells;
}

QVariantList TetrisBridge::activeCells() const {
    QVariantList cells;
    cells.reserve(8);
    if (m_engine.gameOver) {
        return cells;
    }

    QPoint ghostPos = m_engine.pos;
    while (!m_engine.collides(m_engine.activeType, m_engine.rotation, ghostPos + QPoint(0, 1))) {
        ghostPos.ry() += 1;
    }

    const auto blocks = TetrisEngine::shapeBlocks(m_engine.activeType, m_engine.rotation);
    auto appendCells = [&cells](QPoint base, int type, const std::array<QPoint, 4>& shape, bool ghost) {
        for (const QPoint& b : shape) {
            const int gx = base.x() + b.x();
            const int gy = base.y() + b.y();
            if (gx < 0 || gx >= TetrisEngine::kCols || gy < 0 || gy >= TetrisEngine::kRows) {
                continue;
            }
            QVariantMap cell;
            cell.insert(QStringLiteral("x"), gx);
            cell.insert(QStringLiteral("y"), gy);
            cell.insert(QStringLiteral("type"), type);
            cell.insert(QStringLiteral("ghost"), ghost);
            cells.push_back(cell);
        }
    };

    appendCells(ghostPos, m_engine.activeType, blocks, true);
    appendCells(m_engine.pos, m_engine.activeType, blocks, false);
    return cells;
}

QVariantList TetrisBridge::nextCells() const {
    QVariantList cells;
    cells.reserve(4);
    const auto blocks = TetrisEngine::shapeBlocks(m_engine.nextType, 0);
    for (const QPoint& b : blocks) {
        QVariantMap cell;
        cell.insert(QStringLiteral("x"), b.x());
        cell.insert(QStringLiteral("y"), b.y());
        cells.push_back(cell);
    }
    return cells;
}

void TetrisBridge::resetGame() {
    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    resetInternal();
}

void TetrisBridge::togglePause() {
    if (m_engine.gameOver) {
        resetInternal();
    }
    m_paused = !m_paused;
    if (m_paused) {
        m_timer.stop();
        m_actionText = QCoreApplication::translate("TetrisWidget", "Resume");
    } else {
        updateGravityInterval();
        m_timer.start();
        m_actionText = QCoreApplication::translate("TetrisWidget", "Pause");
    }
    emit changed();
}

void TetrisBridge::pauseKey() {
    if (m_engine.gameOver) {
        return;
    }
    togglePause();
}

void TetrisBridge::pauseGame() {
    if (m_engine.gameOver || m_paused) {
        return;
    }
    m_paused = true;
    m_timer.stop();
    m_actionText = QCoreApplication::translate("TetrisWidget", "Resume");
    emit changed();
}

void TetrisBridge::updateGravityInterval() {
    const int baseMs = std::max(100, 650 - (m_engine.level - 1) * 55);
    const double mult = (m_tuning.speedMultiplier > 0.1) ? m_tuning.speedMultiplier : 1.0;
    const int scaledMs = std::clamp(static_cast<int>(baseMs / mult), 70, 1000);
    m_timer.setInterval(scaledMs);
}

void TetrisBridge::afterAction() {
    if (m_engine.score > m_highScore) {
        m_highScore = m_engine.score;
    }
    if (m_app) {
        if (auto* stats = m_app->gameStatsRepository()) {
            stats->recordScore(QStringLiteral("tetris"), m_engine.score);
        }
        if (m_engine.score >= 1000) {
            if (auto* achievements = m_app->achievementRepository()) {
                achievements->unlock(QStringLiteral("tetris_1000"));
            }
        }
    }
    if (m_engine.gameOver) {
        m_timer.stop();
        m_actionText = QCoreApplication::translate("TetrisWidget", "Play Again");
    }
    emit changed();
}

void TetrisBridge::moveLeft() {
    if (m_paused || m_engine.gameOver) {
        return;
    }
    m_engine.tryMove(-1, 0);
    afterAction();
}

void TetrisBridge::moveRight() {
    if (m_paused || m_engine.gameOver) {
        return;
    }
    m_engine.tryMove(1, 0);
    afterAction();
}

void TetrisBridge::softDrop() {
    if (m_paused || m_engine.gameOver) {
        return;
    }
    if (m_engine.tryMove(0, 1)) {
        m_engine.score += 1;
    }
    afterAction();
}

void TetrisBridge::rotateCW() {
    if (m_paused || m_engine.gameOver) {
        return;
    }
    if (m_engine.tryRotateSRS(+1) && m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    afterAction();
}

void TetrisBridge::rotateCCW() {
    if (m_paused || m_engine.gameOver) {
        return;
    }
    if (m_engine.tryRotateSRS(-1) && m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    afterAction();
}

void TetrisBridge::hardDrop() {
    if (m_paused || m_engine.gameOver) {
        return;
    }
    const int prevLines = m_engine.linesCleared;
    m_engine.hardDrop();
    const int cleared = m_engine.linesCleared - prevLines;
    if (m_audio) {
        if (m_engine.gameOver) {
            m_audio->play(QStringLiteral("gameover"));
        } else if (cleared > 0) {
            m_audio->play(QStringLiteral("clear"));
        } else {
            m_audio->play(QStringLiteral("pickup"));
        }
    }
    updateGravityInterval();
    afterAction();
}

void TetrisBridge::handleEnter() {
    if (!m_engine.gameOver) {
        return;
    }
    resetInternal();
    togglePause();
}

void TetrisBridge::onGravityTick() {
    if (m_paused || m_engine.gameOver) {
        return;
    }

    if (!m_engine.tryMove(0, 1)) {
        const int cleared = m_engine.lockAndClearLines();
        if (m_audio) {
            if (m_engine.gameOver) {
                m_audio->play(QStringLiteral("gameover"));
            } else if (cleared > 0) {
                m_audio->play(QStringLiteral("clear"));
            } else {
                m_audio->play(QStringLiteral("click"));
            }
        }
        if (m_engine.score > m_highScore) {
            m_highScore = m_engine.score;
        }
        if (m_app) {
            if (auto* stats = m_app->gameStatsRepository()) {
                stats->recordScore(QStringLiteral("tetris"), m_engine.score);
            }
            if (m_engine.score >= 1000) {
                if (auto* achievements = m_app->achievementRepository()) {
                    achievements->unlock(QStringLiteral("tetris_1000"));
                }
            }
        }
        if (m_engine.gameOver) {
            m_timer.stop();
            m_actionText = QCoreApplication::translate("TetrisWidget", "Play Again");
        } else if (cleared > 0) {
            updateGravityInterval();
        }
    }

    emit changed();
}

void TetrisBridge::clearForLock() {
    m_timer.stop();
    m_engine.reset();
    m_boardCache.clear();
    m_boardCacheSnapshot = {};
    m_boardCacheValid = false;
    m_paused = true;
    m_highScore = 0;
    m_tuning = GameMoodTuning{};
    m_actionText = QCoreApplication::translate("TetrisWidget", "Start");
    emit tuningChanged();
    emit changed();
}

} // namespace moodboost::qml
