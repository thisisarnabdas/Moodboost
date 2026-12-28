// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "games/BreathingBridge.h"
#include "games/Game2048Bridge.h"
#include "games/GratitudeBridge.h"
#include "games/MemoryMatchBridge.h"
#include "games/MinesweeperBridge.h"
#include "games/SnakeGameBridge.h"
#include "games/TetrisBridge.h"
#include "games/TicTacToeBridge.h"

#include <QMetaObject>
#include <QPointer>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class GameAudio;
}

namespace moodboost::qml {

class MainBridge;

class MOODBOOST_QML_API GamesBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(moodboost::qml::SnakeGameBridge* snake READ snake CONSTANT)
    Q_PROPERTY(moodboost::qml::TicTacToeBridge* ticTacToe READ ticTacToe CONSTANT)
    Q_PROPERTY(moodboost::qml::MemoryMatchBridge* memoryMatch READ memoryMatch CONSTANT)
    Q_PROPERTY(moodboost::qml::Game2048Bridge* game2048 READ game2048 CONSTANT)
    Q_PROPERTY(moodboost::qml::MinesweeperBridge* minesweeper READ minesweeper CONSTANT)
    Q_PROPERTY(moodboost::qml::TetrisBridge* tetris READ tetris CONSTANT)
    Q_PROPERTY(moodboost::qml::GratitudeBridge* gratitude READ gratitude CONSTANT)
    Q_PROPERTY(moodboost::qml::BreathingBridge* breathing READ breathing CONSTANT)

    Q_PROPERTY(int currentTool READ currentTool NOTIFY currentToolChanged)
    Q_PROPERTY(QString currentToolTitle READ currentToolTitle NOTIFY currentToolChanged)
    Q_PROPERTY(bool soundMuted READ soundMuted WRITE setSoundMuted NOTIFY soundMutedChanged)

    Q_PROPERTY(QString moodBanner READ moodBanner NOTIFY stateChanged)
    Q_PROPERTY(QString latestMoodKey READ latestMoodKey NOTIFY stateChanged)
    Q_PROPERTY(QString latestMoodLabel READ latestMoodLabel NOTIFY stateChanged)
    Q_PROPERTY(QString latestMoodEmoji READ latestMoodEmoji NOTIFY stateChanged)
    Q_PROPERTY(bool hasLatestMood READ hasLatestMood NOTIFY stateChanged)
    Q_PROPERTY(bool calmPalette READ calmPalette NOTIFY stateChanged)
    Q_PROPERTY(double speedMultiplier READ speedMultiplier NOTIFY stateChanged)
    Q_PROPERTY(bool moodTuningEnabled READ moodTuningEnabled NOTIFY stateChanged)
    Q_PROPERTY(QVariantList recommendedTools READ recommendedTools NOTIFY stateChanged)
    Q_PROPERTY(QVariantList allTools READ allTools CONSTANT)
    Q_PROPERTY(QVariantList achievements READ achievements NOTIFY stateChanged)

public:
    explicit GamesBridge(MainBridge* app, QObject* parent = nullptr);

    SnakeGameBridge* snake() const { return m_snake; }
    TicTacToeBridge* ticTacToe() const { return m_ticTacToe; }
    MemoryMatchBridge* memoryMatch() const { return m_memoryMatch; }
    Game2048Bridge* game2048() const { return m_game2048; }
    MinesweeperBridge* minesweeper() const { return m_minesweeper; }
    TetrisBridge* tetris() const { return m_tetris; }
    GratitudeBridge* gratitude() const { return m_gratitude; }
    BreathingBridge* breathing() const { return m_breathing; }

    int currentTool() const { return m_currentTool; }
    QString currentToolTitle() const;
    bool soundMuted() const { return m_soundMuted; }
    void setSoundMuted(bool muted);

    QString moodBanner() const { return m_moodBanner; }
    QString latestMoodKey() const { return m_latestMoodKey; }
    QString latestMoodLabel() const { return m_latestMoodLabel; }
    QString latestMoodEmoji() const { return m_latestMoodEmoji; }
    bool hasLatestMood() const { return m_hasLatestMood; }
    bool calmPalette() const { return m_calmPalette; }
    double speedMultiplier() const { return m_speedMultiplier; }
    bool moodTuningEnabled() const { return m_moodTuningEnabled; }
    QVariantList recommendedTools() const { return m_recommendedTools; }
    QVariantList allTools() const;
    QVariantList achievements() const { return m_achievements; }

    Q_INVOKABLE void openTool(int index);
    Q_INVOKABLE void closeTool();
    Q_INVOKABLE void openBreathingTool();
    Q_INVOKABLE void openGratitudeTool();
    Q_INVOKABLE void pauseActiveTool();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshState();
    Q_INVOKABLE void clearForLock();

signals:
    void currentToolChanged();
    void soundMutedChanged();
    void stateChanged();

private:
    struct ToolMeta {
        int stackIndex = 0;
        QString title;
        QString subtitle;
        QString icon;
    };

    void bindRepositorySignals();
    void unbindRepositorySignals();
    void rebuildAchievements();
    void rebuildRecommended();
    const ToolMeta* toolByIndex(int index) const;

    MainBridge* m_app = nullptr;
    GameAudio* m_audio = nullptr;

    SnakeGameBridge* m_snake = nullptr;
    TicTacToeBridge* m_ticTacToe = nullptr;
    MemoryMatchBridge* m_memoryMatch = nullptr;
    Game2048Bridge* m_game2048 = nullptr;
    MinesweeperBridge* m_minesweeper = nullptr;
    TetrisBridge* m_tetris = nullptr;
    GratitudeBridge* m_gratitude = nullptr;
    BreathingBridge* m_breathing = nullptr;

    QVector<ToolMeta> m_allTools;
    QVector<QMetaObject::Connection> m_connections;
    // Repositories currently bound in m_connections (QPointer auto-nulls
    // if a repository is destroyed, forcing a rebind on next refresh).
    QPointer<QObject> m_boundMoodRepo;
    QPointer<QObject> m_boundSettingsRepo;
    QPointer<QObject> m_boundAchievementRepo;

    int m_currentTool = 0;
    bool m_soundMuted = false;

    QString m_moodBanner;
    QString m_latestMoodKey;
    QString m_latestMoodLabel;
    QString m_latestMoodEmoji;
    bool m_hasLatestMood = false;
    bool m_calmPalette = false;
    double m_speedMultiplier = 1.0;
    bool m_moodTuningEnabled = true;
    QVariantList m_recommendedTools;
    QVariantList m_achievements;
};

} // namespace moodboost::qml
