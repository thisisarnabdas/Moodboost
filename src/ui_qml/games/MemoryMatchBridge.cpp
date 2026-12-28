// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/MemoryMatchBridge.h"

#include "games/GameAudio.h"
#include "repositories/AchievementRepository.h"
#include "repositories/GameStatsRepository.h"
#include "core/MainBridge.h"

#include <QVariantMap>

namespace moodboost::qml {

MemoryMatchBridge::MemoryMatchBridge(MainBridge* app, GameAudio* audio, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_audio(audio) {
    m_uiTimer.setInterval(250);
    m_hideTimer.setSingleShot(true);
    m_hideTimer.setInterval(700);
    connect(&m_uiTimer, &QTimer::timeout, this, &MemoryMatchBridge::onUiTick);
    connect(&m_hideTimer, &QTimer::timeout, this, [this]() {
        m_logic.resolveMismatch(m_pendingFirst, m_pendingSecond);
        m_pendingFirst = -1;
        m_pendingSecond = -1;
        emit changed();
    });
    resetInternal();
}

void MemoryMatchBridge::resetInternal() {
    m_uiTimer.stop();
    m_hideTimer.stop();
    m_pendingFirst = -1;
    m_pendingSecond = -1;
    m_elapsed.invalidate();
    m_elapsedSeconds = 0;
    m_logic.reset();
    refreshBest();
    emit hudChanged();
    emit changed();
}

void MemoryMatchBridge::refreshBest() {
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
    const auto rec = stats->getOrDefault(QStringLiteral("memory"));
    if (rec.bestTimeMs.has_value()) {
        m_hasBestTime = true;
        m_bestTimeSeconds = static_cast<double>(*rec.bestTimeMs) / 1000.0;
    } else {
        m_hasBestTime = false;
        m_bestTimeSeconds = 0.0;
    }
}

void MemoryMatchBridge::refreshFromRepositories() {
    refreshBest();
    emit changed();
}

QVariantList MemoryMatchBridge::cards() const {
    QVariantList result;
    result.reserve(MemoryMatchLogic::kCardCount);
    for (int i = 0; i < MemoryMatchLogic::kCardCount; ++i) {
        const bool faceUp = m_logic.isFaceUp(i);
        QVariantMap card;
        card.insert(QStringLiteral("index"), i);
        card.insert(QStringLiteral("text"), faceUp ? m_logic.symbols.at(i) : QStringLiteral("?"));
        card.insert(QStringLiteral("faceUp"), faceUp);
        card.insert(QStringLiteral("matched"), m_logic.matched.at(i));
        card.insert(QStringLiteral("enabled"), !m_logic.matched.at(i));
        result.push_back(card);
    }
    return result;
}

int MemoryMatchBridge::elapsedSeconds() const {
    return m_elapsedSeconds;
}

void MemoryMatchBridge::onUiTick() {
    if (!m_elapsed.isValid()) {
        return;
    }
    const int sec = static_cast<int>(m_elapsed.elapsed() / 1000);
    if (sec != m_elapsedSeconds) {
        m_elapsedSeconds = sec;
        emit hudChanged();
    }
}

void MemoryMatchBridge::resetGame() {
    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }
    resetInternal();
}

void MemoryMatchBridge::pickCard(int index) {
    if (m_logic.locked || index < 0 || index >= MemoryMatchLogic::kCardCount
        || m_logic.matched.at(index) || index == m_logic.firstPick) {
        return;
    }

    if (!m_elapsed.isValid()) {
        m_elapsed.start();
        m_elapsedSeconds = 0;
        m_uiTimer.start();
    }

    const int firstBefore = m_logic.firstPick;
    const MemoryMatchLogic::PickResult result = m_logic.pick(index);
    if (!result.accepted) {
        return;
    }

    if (m_audio) {
        m_audio->play(QStringLiteral("click"));
    }

    if (result.matched) {
        if (result.completed) {
            m_uiTimer.stop();
            const qint64 elapsedMs = m_elapsed.elapsed();
            m_elapsedSeconds = static_cast<int>(elapsedMs / 1000);
            if (m_audio) {
                m_audio->play(QStringLiteral("win"));
            }
            if (m_app) {
                if (auto* stats = m_app->gameStatsRepository()) {
                    stats->recordCompletionTime(QStringLiteral("memory"), elapsedMs);
                }
                if (elapsedMs < 45000) {
                    if (auto* achievements = m_app->achievementRepository()) {
                        achievements->unlock(QStringLiteral("memory_fast"));
                    }
                }
            }
            refreshBest();
            emit hudChanged();
        } else if (m_audio) {
            m_audio->play(QStringLiteral("pickup"));
        }
        emit changed();
    } else if (result.mismatch) {
        m_pendingFirst = firstBefore;
        m_pendingSecond = index;
        m_hideTimer.start();
        emit changed();
    } else {
        emit changed();
    }
}

void MemoryMatchBridge::clearForLock() {
    m_uiTimer.stop();
    m_hideTimer.stop();
    m_pendingFirst = -1;
    m_pendingSecond = -1;
    m_elapsed.invalidate();
    m_elapsedSeconds = 0;
    m_logic.reset();
    m_hasBestTime = false;
    m_bestTimeSeconds = 0.0;
    emit hudChanged();
    emit changed();
}

} // namespace moodboost::qml
