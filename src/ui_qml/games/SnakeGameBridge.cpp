// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/SnakeGameBridge.h"

#include "games/GameAudio.h"
#include "repositories/AchievementRepository.h"
#include "repositories/GameStatsRepository.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QPoint>
#include <algorithm>

namespace moodboost::qml {

SnakeGameBridge::SnakeGameBridge(MainBridge* app, GameAudio* audio, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_audio(audio) {
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &SnakeGameBridge::onTick);
    resetInternal();
}

void SnakeGameBridge::resetInternal() {
    m_timer.stop();
    m_logic.reset();
    m_paused = true;
    m_actionText = QCoreApplication::translate("SnakeGameWidget", "Start");
    refreshFromRepositories();
    updateInterval();
    emit changed();
}

void SnakeGameBridge::refreshFromRepositories() {
    if (m_app) {
        if (auto* stats = m_app->gameStatsRepository()) {
            m_highScore = std::max(m_highScore, stats->getOrDefault(QStringLiteral("snake")).highScore);
        }
    }
}

void SnakeGameBridge::applyMoodTuning(const GameMoodTuning& tuning) {
    m_tuning = tuning;
    updateInterval();
    emit tuningChanged();
}

QVariantList SnakeGameBridge::snakeCells() const {
    QVariantList cells;
    cells.reserve(static_cast<int>(m_logic.snake.size()));
    for (std::size_t i = 0; i < m_logic.snake.size(); ++i) {
        const QPoint& p = m_logic.snake[i];
        QVariantMap cell;
        cell.insert(QStringLiteral("x"), p.x());
        cell.insert(QStringLiteral("y"), p.y());
        cell.insert(QStringLiteral("head"), i == 0);
        cells.push_back(cell);
    }
    return cells;
}

QVariantMap SnakeGameBridge::food() const {
    QVariantMap map;
    map.insert(QStringLiteral("x"), m_logic.food.x());
    map.insert(QStringLiteral("y"), m_logic.food.y());
    return map;
}

QString SnakeGameBridge::statusText() const {
    if (m_logic.gameOver) {
        return QCoreApplication::translate("SnakeGameWidget",
                                           "Game Over (Score: %1)\nPress Reset or Enter to Play Again")
            .arg(m_logic.score);
    }
    if (m_paused) {
        return QCoreApplication::translate("SnakeGameWidget",
                                           "Paused\nPress Start or Arrow / WASD Keys");
    }
    return QString();
}

void SnakeGameBridge::setActionText(const QString& text) {
    if (m_actionText == text) {
        return;
    }
    m_actionText = text;
    emit changed();
}

void SnakeGameBridge::resetGame() {
    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    resetInternal();
}

void SnakeGameBridge::togglePause() {
    if (m_logic.gameOver) {
        resetInternal();
    }
    if (m_logic.gameOver) {
        return;
    }
    m_paused = !m_paused;
    if (m_paused) {
        m_timer.stop();
        m_actionText = QCoreApplication::translate("SnakeGameWidget", "Resume");
    } else {
        updateInterval();
        m_timer.start();
        m_actionText = QCoreApplication::translate("SnakeGameWidget", "Pause");
    }
    emit changed();
}

void SnakeGameBridge::pauseKey() {
    if (m_logic.gameOver) {
        return;
    }
    togglePause();
}

void SnakeGameBridge::pauseGame() {
    if (m_logic.gameOver || m_paused) {
        return;
    }
    m_paused = true;
    m_timer.stop();
    m_actionText = QCoreApplication::translate("SnakeGameWidget", "Resume");
    emit changed();
}

void SnakeGameBridge::handleDirection(int dx, int dy) {
    const QPoint desired(dx, dy);
    if (desired == QPoint(0, 0)) {
        return;
    }
    if (m_paused && !m_logic.gameOver) {
        // Allow steering immediately to start playing
        if (desired + m_logic.dir != QPoint(0, 0)) {
            m_logic.nextDir = desired;
        }
        togglePause();
    } else if (desired + m_logic.dir != QPoint(0, 0)) {
        m_logic.nextDir = desired;
        emit changed();
    }
}

void SnakeGameBridge::handleEnter() {
    if (!m_logic.gameOver) {
        return;
    }
    resetInternal();
    togglePause();
}

void SnakeGameBridge::onTick() {
    if (m_paused || m_logic.gameOver || m_logic.snake.empty()) {
        return;
    }

    auto* stats = m_app ? m_app->gameStatsRepository() : nullptr;
    auto* achievements = m_app ? m_app->achievementRepository() : nullptr;

    const SnakeLogic::StepOutcome outcome = m_logic.advance();
    if (outcome == SnakeLogic::StepOutcome::WallHit || outcome == SnakeLogic::StepOutcome::SelfHit) {
        m_timer.stop();
        m_actionText = QCoreApplication::translate("SnakeGameWidget", "Play Again");
        if (m_audio) {
            m_audio->play(QStringLiteral("gameover"));
        }
        if (stats) {
            stats->recordScore(QStringLiteral("snake"), m_logic.score);
        }
        emit changed();
        return;
    }

    if (outcome == SnakeLogic::StepOutcome::Ate) {
        if (m_logic.score > m_highScore) {
            m_highScore = m_logic.score;
        }
        if (m_audio) {
            m_audio->play(QStringLiteral("pickup"));
        }
        if (stats) {
            stats->recordScore(QStringLiteral("snake"), m_logic.score);
        }
        if (achievements) {
            if (m_logic.score >= 100) {
                achievements->unlock(QStringLiteral("snake_100"));
            }
            if (m_logic.score >= 500) {
                achievements->unlock(QStringLiteral("snake_500"));
            }
        }
        if (m_logic.boardFilled) {
            // Board completely filled!
            m_timer.stop();
            m_actionText = QCoreApplication::translate("SnakeGameWidget", "Play Again");
            if (m_audio) {
                m_audio->play(QStringLiteral("win"));
            }
        }
        updateInterval();
    }

    emit changed();
}

void SnakeGameBridge::updateInterval() {
    m_timer.setInterval(m_logic.intervalMs(m_tuning.speedMultiplier));
}

void SnakeGameBridge::clearForLock() {
    m_timer.stop();
    m_logic.reset();
    m_paused = true;
    m_highScore = 0;
    m_tuning = GameMoodTuning{};
    m_actionText = QCoreApplication::translate("SnakeGameWidget", "Start");
    emit tuningChanged();
    emit changed();
}

} // namespace moodboost::qml
