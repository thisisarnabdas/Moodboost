// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/GamesBridge.h"
#include "games/logic/GameMoodTuning.h"

#include "core/Types.h"
#include "games/GameAudio.h"
#include "repositories/AchievementRepository.h"
#include "repositories/GameStatsRepository.h"
#include "repositories/MoodRepository.h"
#include "repositories/SettingsRepository.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QMap>
#include <QVariantMap>

namespace moodboost::qml {

namespace {

QString trGames(const char* text) {
    return QCoreApplication::translate("GamesWidget", text);
}

} // namespace

GamesBridge::GamesBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app) {
    m_audio = new GameAudio(this);

    m_snake = new SnakeGameBridge(app, m_audio, this);
    m_ticTacToe = new TicTacToeBridge(app, m_audio, this);
    m_memoryMatch = new MemoryMatchBridge(app, m_audio, this);
    m_game2048 = new Game2048Bridge(app, m_audio, this);
    m_minesweeper = new MinesweeperBridge(app, m_audio, this);
    m_tetris = new TetrisBridge(app, m_audio, this);
    m_gratitude = new GratitudeBridge(app, this);
    m_breathing = new BreathingBridge(app, m_audio, this);

    m_allTools = {
        {1, trGames("Breathing Exercise"), trGames("Guided Box (4-4-4-4) and 4-7-8 calm breathing"), QStringLiteral("qrc:/icons/ui/breathing.svg")},
        {2, trGames("Gratitude Journal"), trGames("Daily prompts, gentle reflection, and history"), QStringLiteral("qrc:/icons/ui/gratitude.svg")},
        {3, trGames("Memory Match"), trGames("Relaxing 4x4 card matching puzzle"), QStringLiteral("qrc:/icons/ui/memory.svg")},
        {4, trGames("2048"), trGames("Calm sliding tile puzzle with undo"), QStringLiteral("qrc:/icons/ui/game2048.svg")},
        {5, trGames("Snake"), trGames("Classic focus game paced to your mood"), QStringLiteral("qrc:/icons/ui/snake.svg")},
        {6, trGames("Tic-Tac-Toe"), trGames("Easy, Medium, or Hard computer opponent"), QStringLiteral("qrc:/icons/ui/tictactoe.svg")},
        {7, trGames("Minesweeper"), trGames("Logic grid with a guaranteed safe first click"), QStringLiteral("qrc:/icons/ui/minesweeper.svg")},
        {8, trGames("Tetris"), trGames("Mindful block stacking puzzle"), QStringLiteral("qrc:/icons/ui/tetris.svg")}
    };

    refreshState();
}

const GamesBridge::ToolMeta* GamesBridge::toolByIndex(int index) const {
    for (const ToolMeta& meta : m_allTools) {
        if (meta.stackIndex == index) {
            return &meta;
        }
    }
    return nullptr;
}

QVariantList GamesBridge::allTools() const {
    QVariantList list;
    list.reserve(m_allTools.size());
    for (const ToolMeta& meta : m_allTools) {
        QVariantMap map;
        map.insert(QStringLiteral("index"), meta.stackIndex);
        map.insert(QStringLiteral("title"), meta.title);
        map.insert(QStringLiteral("subtitle"), meta.subtitle);
        map.insert(QStringLiteral("icon"), meta.icon);
        list.push_back(map);
    }
    return list;
}

QString GamesBridge::currentToolTitle() const {
    if (const ToolMeta* meta = toolByIndex(m_currentTool)) {
        return meta->title;
    }
    return QString();
}

void GamesBridge::setSoundMuted(bool muted) {
    if (m_soundMuted == muted) {
        return;
    }
    m_soundMuted = muted;
    if (m_audio) {
        m_audio->setMuted(muted);
    }
    emit soundMutedChanged();
}

void GamesBridge::unbindRepositorySignals() {
    for (const QMetaObject::Connection& c : m_connections) {
        QObject::disconnect(c);
    }
    m_connections.clear();
    m_boundMoodRepo.clear();
    m_boundSettingsRepo.clear();
    m_boundAchievementRepo.clear();
}

void GamesBridge::bindRepositorySignals() {
    if (!m_app) {
        unbindRepositorySignals();
        return;
    }
    // refreshState() runs on every moodsChanged/settingChanged; rebinding
    // identical repositories each time only churns connections.
    if (m_boundMoodRepo.data() == m_app->moodRepository()
        && m_boundSettingsRepo.data() == m_app->settingsRepository()
        && m_boundAchievementRepo.data() == m_app->achievementRepository()) {
        return;
    }
    unbindRepositorySignals();
    m_boundMoodRepo = m_app->moodRepository();
    m_boundSettingsRepo = m_app->settingsRepository();
    m_boundAchievementRepo = m_app->achievementRepository();

    if (auto* moodRepo = m_app->moodRepository()) {
        m_connections.push_back(connect(moodRepo, &MoodRepository::moodsChanged,
                                        this, &GamesBridge::refreshState));
    }
    if (auto* settingsRepo = m_app->settingsRepository()) {
        m_connections.push_back(connect(settingsRepo, &SettingsRepository::settingChanged,
                                        this, [this](const QString& key) {
                                            if (key == QStringLiteral("game_mood_tuning")) {
                                                refreshState();
                                            }
                                        }));
    }
    if (auto* achievementRepo = m_app->achievementRepository()) {
        m_connections.push_back(connect(achievementRepo, &AchievementRepository::achievementUnlocked,
                                        this, [this](const QString&) {
                                            rebuildAchievements();
                                            emit stateChanged();
                                        }));
    }
}

void GamesBridge::rebuildAchievements() {
    QMap<QString, qint64> unlockedMap;
    if (m_app) {
        if (auto* repo = m_app->achievementRepository()) {
            const auto unlocked = repo->fetchUnlockedDesc();
            for (const AchievementRecord& rec : unlocked) {
                unlockedMap.insert(rec.achievementId, rec.unlockedAt);
            }
        }
    }

    m_achievements.clear();
    const auto& defs = AchievementRepository::allDefinitions();
    m_achievements.reserve(defs.size());
    for (const AchievementDefinition& def : defs) {
        const bool isUnlocked = unlockedMap.contains(def.id);
        QVariantMap item;
        item.insert(QStringLiteral("id"), def.id);
        item.insert(QStringLiteral("title"), def.title);
        item.insert(QStringLiteral("description"), def.description);
        item.insert(QStringLiteral("unlocked"), isUnlocked);
        item.insert(QStringLiteral("unlockedDate"),
                    isUnlocked ? QDateTime::fromMSecsSinceEpoch(unlockedMap.value(def.id)).toString(QStringLiteral("yyyy-MM-dd"))
                               : QString());
        item.insert(QStringLiteral("icon"),
                    isUnlocked ? QStringLiteral("qrc:/icons/ui/trophy.svg") : QStringLiteral("qrc:/icons/lock.svg"));
        m_achievements.push_back(item);
    }
}

void GamesBridge::rebuildRecommended() {
    static const QVector<int> kDefault = {2, 1, 4, 3};
    QVector<int> indices;
    if (m_latestMoodKey == QStringLiteral("anxious") || m_latestMoodKey == QStringLiteral("stressed")) {
        indices = {1, 2, 3, 4};
    } else if (m_latestMoodKey == QStringLiteral("sad") || m_latestMoodKey == QStringLiteral("lonely")) {
        indices = {2, 1, 3, 6};
    } else if (m_latestMoodKey == QStringLiteral("angry")) {
        indices = {1, 8, 4, 2};
    } else if (m_latestMoodKey == QStringLiteral("bored") || m_latestMoodKey == QStringLiteral("tired")) {
        indices = {5, 8, 7, 4};
    } else {
        indices = kDefault;
    }

    m_recommendedTools.clear();
    m_recommendedTools.reserve(indices.size());
    for (int targetIdx : indices) {
        const ToolMeta* meta = toolByIndex(targetIdx);
        if (!meta) {
            continue;
        }
        QVariantMap card;
        card.insert(QStringLiteral("index"), meta->stackIndex);
        card.insert(QStringLiteral("title"), meta->title);
        card.insert(QStringLiteral("subtitle"), meta->subtitle);
        card.insert(QStringLiteral("icon"), meta->icon);
        m_recommendedTools.push_back(card);
    }
}

void GamesBridge::refreshState() {
    bindRepositorySignals();

    QString moodKey;
    QString moodLabel;
    QString moodEmoji;
    bool tuningEnabled = true;

    if (m_app) {
        if (auto* moodRepo = m_app->moodRepository()) {
            if (auto latest = moodRepo->latest()) {
                moodKey = latest->moodKey;
                if (auto def = findMoodDefinition(moodKey)) {
                    moodLabel = def->label;
                    moodEmoji = def->emoji;
                }
            }
        }
        if (auto* settingsRepo = m_app->settingsRepository()) {
            tuningEnabled = settingsRepo->gameMoodTuningEnabled();
        }
    }
    if (moodLabel.isEmpty()) {
        moodLabel = trGames("your current state");
    }

    m_latestMoodKey = moodKey;
    m_latestMoodLabel = moodLabel;
    m_latestMoodEmoji = moodEmoji;
    m_hasLatestMood = !moodKey.isEmpty();
    m_moodTuningEnabled = tuningEnabled;

    const GameMoodTuning tuning = computeGameMoodTuning(moodKey, tuningEnabled);
    m_calmPalette = tuning.calmPalette;
    m_speedMultiplier = tuning.speedMultiplier;

    m_snake->applyMoodTuning(tuning);
    m_game2048->applyMoodTuning(tuning);
    m_minesweeper->applyMoodTuning(tuning);
    m_tetris->applyMoodTuning(tuning);

    QString bannerMsg = trGames("Tailored suggestions for %1").arg(moodLabel);
    if (tuning.calmPalette) {
        bannerMsg += trGames(" (Calm colors and gentler game pace active.)");
    } else if (tuning.speedMultiplier > 1.05) {
        bannerMsg += trGames(" (Upbeat game pace active.)");
    }
    m_moodBanner = bannerMsg;

    rebuildRecommended();
    rebuildAchievements();

    m_gratitude->refresh();
    m_ticTacToe->refreshStats();
    m_memoryMatch->refreshFromRepositories();
    m_minesweeper->refreshFromRepositories();
    m_snake->refreshFromRepositories();
    m_tetris->refreshFromRepositories();
    m_game2048->refreshFromRepositories();

    emit stateChanged();
}

void GamesBridge::refresh() {
    refreshState();
}

void GamesBridge::openTool(int index) {
    if (index <= 0) {
        closeTool();
        return;
    }
    if (index > 8) {
        return;
    }
    if (m_currentTool == index) {
        return;
    }
    pauseActiveTool();
    m_currentTool = index;
    emit currentToolChanged();
}

void GamesBridge::closeTool() {
    pauseActiveTool();
    if (m_currentTool == 0) {
        return;
    }
    m_currentTool = 0;
    emit currentToolChanged();
}

void GamesBridge::openBreathingTool() {
    openTool(1);
}

void GamesBridge::openGratitudeTool() {
    openTool(2);
}

void GamesBridge::pauseActiveTool() {
    if (m_breathing) {
        m_breathing->endSession();
    }
    if (m_snake) {
        m_snake->pauseGame();
    }
    if (m_tetris) {
        m_tetris->pauseGame();
    }
}

void GamesBridge::clearForLock() {
    unbindRepositorySignals();

    m_snake->clearForLock();
    m_ticTacToe->clearForLock();
    m_memoryMatch->clearForLock();
    m_game2048->clearForLock();
    m_minesweeper->clearForLock();
    m_tetris->clearForLock();
    m_gratitude->clearForLock();
    m_breathing->clearForLock();

    m_currentTool = 0;
    m_moodBanner.clear();
    m_latestMoodKey.clear();
    m_latestMoodLabel.clear();
    m_latestMoodEmoji.clear();
    m_hasLatestMood = false;
    m_calmPalette = false;
    m_speedMultiplier = 1.0;
    m_moodTuningEnabled = true;
    m_recommendedTools.clear();
    m_achievements.clear();

    emit currentToolChanged();
    emit stateChanged();
}

} // namespace moodboost::qml
