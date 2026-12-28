// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtTest>

#include "core/JweVault.h"
#include "core/SecureBuffer.h"
#include "core/Types.h"
#include "core/VaultService.h"
#include "core/VaultStore.h"
#include "repositories/AchievementRepository.h"
#include "repositories/ContentRepository.h"
#include "repositories/FeedbackRepository.h"
#include "repositories/GameStatsRepository.h"
#include "repositories/GratitudeRepository.h"
#include "repositories/MoodRepository.h"
#include "repositories/SettingsRepository.h"
#include "repositories/TaskRepository.h"

#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>

using namespace moodboost;

namespace {

SecureByteBuffer makeSecret(const char* utf8) {
    QString s = QString::fromUtf8(utf8);
    return secureFromQStringAndClear(s);
}

MoodEntry moodAt(qint64 utcMs, const QString& key, int valence, int tzOffsetMin) {
    MoodEntry e;
    e.moodKey = key;
    e.valence = valence;
    e.createdAt = utcMs;
    e.tzOffsetMin = tzOffsetMin;
    return e;
}

} // namespace

class TestRepositories : public QObject {
    Q_OBJECT

private slots:
    void testJsonRepositoriesRoundTripAcrossLock();
};

void TestRepositories::testJsonRepositoriesRoundTripAcrossLock() {
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());
    const char* pass = "RepositoryRoundTripPass2026!";

    qint64 mood1 = 0;
    qint64 mood2 = 0;
    qint64 taskA = 0;
    qint64 taskB = 0;
    qint64 taskC = 0;
    qint64 gratitude1 = 0;
    qint64 gratitude2 = 0;
    qint64 feedback1 = 0;
    qint64 feedback2 = 0;

    {
        VaultService vault(tmpDir.path());
        QVERIFY(vault.createVault(makeSecret(pass), QStringLiteral("RepoUser"),
                                  JweVault::kMinIterations).ok());
        VaultStore& store = vault.store();

        // Settings
        {
            SettingsRepository settings(store);
            QCOMPARE(settings.displayName(), QStringLiteral("RepoUser"));
            QVERIFY(settings.firstRunCompleted());
            QVERIFY(settings.notificationsEnabled());
            QVERIFY(settings.onlineContentEnabled());
            QVERIFY(settings.gameMoodTuningEnabled());
            QVERIFY(!settings.aiEnabled());
            settings.setDisplayName(QStringLiteral("Updated User"));
            settings.setAiEnabled(true);
            settings.setAutoLockMinutes(999);
            QCOMPARE(settings.autoLockMinutes(), 60);
            settings.setInt(QStringLiteral("custom_int"), 42);
            settings.setInt64(QStringLiteral("custom_int64"), 1773000000123LL);
            settings.setBool(QStringLiteral("custom_bool"), true);
            settings.setString(QStringLiteral("custom_text"), QStringLiteral("hello"));
            QCOMPARE(settings.getInt(QStringLiteral("custom_int"), -1), 42);
            QCOMPARE(settings.getInt64(QStringLiteral("custom_int64"), -1), 1773000000123LL);
            QVERIFY(settings.getBool(QStringLiteral("custom_bool")));
            QCOMPARE(settings.getString(QStringLiteral("custom_text")), QStringLiteral("hello"));

            // Batch writes should produce one vault save notification.
            QSignalSpy changedSpy(&settings, &SettingsRepository::settingChanged);
            store.beginBatch();
            settings.setString(QStringLiteral("b1"), QStringLiteral("v1"));
            settings.setString(QStringLiteral("b2"), QStringLiteral("v2"));
            store.endBatch();
            QCOMPARE(changedSpy.count(), 2);
            QCOMPARE(settings.getString(QStringLiteral("b1")), QStringLiteral("v1"));
            QCOMPARE(settings.getString(QStringLiteral("b2")), QStringLiteral("v2"));
        }

        // Moods
        {
            MoodRepository moods(store);
            mood1 = moods.insert(moodAt(1773000000000LL, QStringLiteral("happy"), 2, 60));
            mood2 = moods.insert(moodAt(1773086400000LL, QStringLiteral("sad"), -2, 60));
            QVERIFY(mood1 > 0 && mood2 > mood1);
            QVERIFY(moods.update(mood1, QStringLiteral("calm"), 1, QStringLiteral("Updated note")));
            QVERIFY(moods.saveReflection(mood2, QStringLiteral("A gentle reflection")));
            QCOMPARE(moods.totalCount(), 2);
            const auto latest = moods.latest();
            QVERIFY(latest.has_value());
            QCOMPARE(latest->id, mood2);
            QCOMPARE(latest->reflection, QStringLiteral("A gentle reflection"));
            const auto page = moods.fetchPage(1, 0);
            QCOMPARE(page.size(), 1);
            QCOMPARE(page.first().id, mood2);
            QCOMPARE(moods.distributionByMoodKey().value(QStringLiteral("calm")), 1);
            QCOMPARE(moods.distributionByMoodKey().value(QStringLiteral("sad")), 1);
        }

        // Tasks
        {
            TaskRepository tasks(store);
            QCOMPARE(TaskRepository::normalizeTags(QStringLiteral(" Work, work  urgent ")),
                     QStringLiteral("#work,#urgent"));
            TaskItem a;
            a.title = QStringLiteral("Task A");
            a.tags = QStringLiteral("home");
            a.priority = 9;
            taskA = tasks.insert(a);
            TaskItem b;
            b.title = QStringLiteral("Task B");
            b.notes = QStringLiteral("Notes B");
            b.dueDate = QStringLiteral("2026-12-30");
            b.priority = -3;
            taskB = tasks.insert(b);
            TaskItem c;
            c.title = QStringLiteral("Task C");
            taskC = tasks.insert(c);
            QVERIFY(taskA > 0 && taskB > 0 && taskC > 0);
            TaskItem loadedA = *tasks.findById(taskA);
            QCOMPARE(loadedA.priority, 2);
            QCOMPARE(loadedA.tags, QStringLiteral("#home"));
            QCOMPARE(loadedA.sortOrder, 0);
            QVERIFY(tasks.update(loadedA));
            QVERIFY(tasks.setCompleted(taskB, true));
            const auto doneB = tasks.findById(taskB);
            QVERIFY(doneB.has_value() && doneB->isCompleted && doneB->completedAt.has_value());
            QVERIFY(tasks.updateSortOrders({taskC, taskA, taskB}));
            const QVector<TaskItem> ordered = tasks.fetchAll();
            QCOMPARE(ordered.size(), 3);
            QCOMPARE(ordered.at(0).id, taskC);
            QCOMPARE(ordered.at(1).id, taskA);
            QCOMPARE(ordered.at(2).id, taskB);
        }

        // Gratitude
        {
            GratitudeRepository gratitude(store);
            GratitudeEntry g1;
            g1.prompt = QStringLiteral("What went well?");
            g1.response = QStringLiteral("A quiet morning");
            g1.durationSec = 30;
            g1.createdAt = 1773000000000LL;
            g1.tzOffsetMin = 60;
            gratitude1 = gratitude.insert(g1);
            GratitudeEntry g2;
            g2.prompt = QStringLiteral("Who helped you?");
            g2.response = QStringLiteral("A friend");
            g2.createdAt = 1773000100000LL;
            g2.tzOffsetMin = 60;
            gratitude2 = gratitude.insert(g2);
            QVERIFY(gratitude.saveReflection(gratitude1, QStringLiteral("Grateful reflection")));
            const auto all = gratitude.fetchAll();
            QCOMPARE(all.size(), 2);
            QCOMPARE(all.at(0).id, gratitude2);
            QCOMPARE(all.at(1).reflection, QStringLiteral("Grateful reflection"));
            QCOMPARE(gratitude.fetchAll(1).size(), 1);
        }

        // Feedback
        {
            FeedbackRepository feedback(store);
            FeedbackEntry f1;
            f1.type = QStringLiteral("General");
            f1.rating = 9;
            f1.message = QStringLiteral("First feedback");
            f1.createdAt = 1773000000000LL;
            feedback1 = feedback.insert(f1);
            FeedbackEntry f2;
            f2.type = QStringLiteral("Bug");
            f2.rating = 2;
            f2.message = QStringLiteral("Second feedback");
            f2.createdAt = 1773000200000LL;
            feedback2 = feedback.insert(f2);
            const auto all = feedback.fetchAll();
            QCOMPARE(all.size(), 2);
            QCOMPARE(all.at(0).id, feedback2);
            QCOMPARE(all.at(1).rating, 5);
            const QString text = feedback.formatAsPlainText();
            QVERIFY(text.contains(QStringLiteral("Second feedback")));
            QVERIFY(text.contains(QStringLiteral("First feedback")));
        }

        // Content cache and history
        {
            ContentRepository content(store);
            CachedContentItem favorite;
            favorite.identifier = QStringLiteral("fav_book");
            favorite.title = QStringLiteral("Favorite Book");
            favorite.mediaType = QStringLiteral("text");
            favorite.isFavorite = true;
            favorite.cachedAt = 1000;
            favorite.expiresAt = 999999;
            CachedContentItem expired;
            expired.identifier = QStringLiteral("old_audio");
            expired.title = QStringLiteral("Old Audio");
            expired.mediaType = QStringLiteral("audio");
            expired.cachedAt = 1000;
            QVERIFY(content.upsertCachedBatch({favorite, expired}));
            QVERIFY(content.isFavorite(QStringLiteral("fav_book")));
            QVERIFY(!content.isFavorite(QStringLiteral("old_audio")));
            QCOMPARE(content.fetchAllCached(true).size(), 1);
            QCOMPARE(content.fetchAllCached(false).size(), 2);
            QCOMPARE(content.fetchAllCached(true).first().mediaType, QStringLiteral("texts"));
            QVERIFY(content.upsertCachedContent(favorite));
            // Non-favorite expires at cachedAt + 30 days; purge after that.
            QCOMPARE(content.purgeExpired(1000 + 30LL * 24 * 3600 * 1000), 1);
            QVERIFY(content.findCached(QStringLiteral("old_audio")) == std::nullopt);
            QVERIFY(content.findCached(QStringLiteral("fav_book")).has_value());

            content.recordView(QStringLiteral("ia"), QStringLiteral("fav_book"), 500000);
            content.recordView(QStringLiteral("ia"), QStringLiteral("another_item"), 1000);
            const qint64 dayMs = 24LL * 3600 * 1000;
            const QSet<QString> recent = content.recentlyViewedRefs(
                QStringLiteral("ia"), 7, 500000 + 7 * dayMs);
            QVERIFY(recent.contains(QStringLiteral("fav_book")));
            QVERIFY(!recent.contains(QStringLiteral("another_item")));
            QVERIFY(content.recentlyViewedRefs(QStringLiteral("ia"), 7, 500000 + 8 * dayMs).isEmpty());
        }

        // Achievements
        {
            AchievementRepository achievements(store);
            QVERIFY(achievements.unlock(QStringLiteral("streak_3"), 2000));
            QVERIFY(!achievements.unlock(QStringLiteral("streak_3"), 3000));
            QVERIFY(achievements.unlock(QStringLiteral("streak_7"), 1000));
            QVERIFY(achievements.isUnlocked(QStringLiteral("streak_3")));
            const auto unlocked = achievements.fetchUnlockedDesc();
            QCOMPARE(unlocked.size(), 2);
            QCOMPARE(unlocked.at(0).achievementId, QStringLiteral("streak_3"));
            QCOMPARE(unlocked.at(1).achievementId, QStringLiteral("streak_7"));
        }

        // Game stats
        {
            GameStatsRepository games(store);
            QVERIFY(games.recordScore(QStringLiteral("snake"), 10));
            QVERIFY(games.recordScore(QStringLiteral("snake"), 5));   // no decrease
            QVERIFY(games.recordScore(QStringLiteral("snake"), 25));  // raises high score
            QCOMPARE(games.getOrDefault(QStringLiteral("snake")).highScore, 25);

            QVERIFY(games.recordCompletionTime(QStringLiteral("memory"), 5000));
            QVERIFY(games.recordCompletionTime(QStringLiteral("memory"), 7000)); // no increase
            QVERIFY(games.recordCompletionTime(QStringLiteral("memory"), 3000)); // faster
            const auto memory = games.getOrDefault(QStringLiteral("memory"));
            QVERIFY(memory.bestTimeMs.has_value());
            QCOMPARE(*memory.bestTimeMs, 3000);

            QVERIFY(games.recordMatchOutcome(QStringLiteral("ttt"), 1, QStringLiteral("hard")));
            QVERIFY(games.recordMatchOutcome(QStringLiteral("ttt"), 0, QStringLiteral("hard")));
            QVERIFY(games.recordMatchOutcome(QStringLiteral("ttt"), -1, QStringLiteral("hard")));
            const auto ttt = games.getOrDefault(QStringLiteral("ttt"), QStringLiteral("hard"));
            QCOMPARE(ttt.wins, 1);
            QCOMPARE(ttt.draws, 1);
            QCOMPARE(ttt.losses, 1);
            QCOMPARE(games.fetchAll().size(), 3);
        }

        QVERIFY(vault.flushPendingSave());
        vault.lockVault();
        QVERIFY(!vault.isUnlocked());
    }

    // Only the single JWE vault file exists in the fresh data directory.
    const QFileInfoList entries = QDir(tmpDir.path()).entryInfoList(QDir::Files | QDir::Hidden);
    QCOMPARE(entries.size(), 1);
    QCOMPARE(entries.first().fileName(), QStringLiteral("moodboost.jwe"));

    // Reopen with a brand-new VaultService and verify every repository persisted.
    {
        VaultService vault(tmpDir.path());
        const VaultResult unlock = vault.unlockVault(makeSecret(pass));
        QVERIFY2(unlock.ok(), qPrintable(unlock.errorMessage));
        VaultStore& store = vault.store();

        SettingsRepository settings(store);
        QCOMPARE(settings.displayName(), QStringLiteral("Updated User"));
        QVERIFY(settings.aiEnabled());
        QCOMPARE(settings.getInt(QStringLiteral("custom_int"), -1), 42);
        QCOMPARE(settings.getInt64(QStringLiteral("custom_int64"), -1), 1773000000123LL);
        QVERIFY(settings.getBool(QStringLiteral("custom_bool")));
        QCOMPARE(settings.getString(QStringLiteral("b2")), QStringLiteral("v2"));

        MoodRepository moods(store);
        QCOMPARE(moods.totalCount(), 2);
        const auto loadedMood = moods.findById(mood1);
        QVERIFY(loadedMood.has_value());
        QCOMPARE(loadedMood->moodKey, QStringLiteral("calm"));
        QCOMPARE(loadedMood->note, QStringLiteral("Updated note"));
        QCOMPARE(moods.findById(mood2)->reflection, QStringLiteral("A gentle reflection"));

        TaskRepository tasks(store);
        const QVector<TaskItem> ordered = tasks.fetchAll();
        QCOMPARE(ordered.size(), 3);
        QCOMPARE(ordered.at(0).id, taskC);
        QCOMPARE(ordered.at(1).id, taskA);
        QCOMPARE(ordered.at(2).id, taskB);
        QVERIFY(ordered.at(2).isCompleted);
        QCOMPARE(ordered.at(1).tags, QStringLiteral("#home"));

        GratitudeRepository gratitude(store);
        const auto gratitudes = gratitude.fetchAll();
        QCOMPARE(gratitudes.size(), 2);
        QCOMPARE(gratitudes.at(0).id, gratitude2);
        QCOMPARE(gratitudes.at(1).id, gratitude1);
        QCOMPARE(gratitudes.at(1).reflection, QStringLiteral("Grateful reflection"));

        FeedbackRepository feedback(store);
        const auto feedbackItems = feedback.fetchAll();
        QCOMPARE(feedbackItems.size(), 2);
        QCOMPARE(feedbackItems.at(0).id, feedback2);
        QCOMPARE(feedbackItems.at(1).id, feedback1);
        QCOMPARE(feedbackItems.at(1).rating, 5);

        ContentRepository content(store);
        QVERIFY(content.isFavorite(QStringLiteral("fav_book")));
        QVERIFY(!content.findCached(QStringLiteral("old_audio")).has_value());
        QVERIFY(content.recentlyViewedRefs(QStringLiteral("ia"), 7, 500000 + 7LL * 24 * 3600 * 1000)
                    .contains(QStringLiteral("fav_book")));

        AchievementRepository achievements(store);
        QVERIFY(achievements.isUnlocked(QStringLiteral("streak_3")));
        QVERIFY(achievements.isUnlocked(QStringLiteral("streak_7")));
        QCOMPARE(achievements.fetchUnlockedDesc().size(), 2);

        GameStatsRepository games(store);
        QCOMPARE(games.getOrDefault(QStringLiteral("snake")).highScore, 25);
        QCOMPARE(*games.getOrDefault(QStringLiteral("memory")).bestTimeMs, 3000);
        const auto ttt = games.getOrDefault(QStringLiteral("ttt"), QStringLiteral("hard"));
        QCOMPARE(ttt.wins, 1);
        QCOMPARE(ttt.draws, 1);
        QCOMPARE(ttt.losses, 1);
    }
}

QTEST_MAIN(TestRepositories)
#include "tst_repositories.moc"
