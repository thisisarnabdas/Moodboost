// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtTest>

#include "AiCompanion.h"
#include "ai/ChatModeration.h"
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
#include "ui_qml/core/MainBridge.h"
#include "ui_qml/core/PassphraseField.h"
#include "ui_qml/games/GamesBridge.h"
#include "ui_qml/social/CompanionBridge.h"
#include "ui_qml/social/ProfileBridge.h"
#include "ui_qml/social/TorChatBridge.h"

#include <QDir>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QQmlApplicationEngine>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QUrl>

#include <functional>
#include <memory>

using namespace moodboost;
using namespace moodboost::qml;

extern void qml_register_types_App_Companion();

namespace {

const QString kPass = QStringLiteral("JourneyPass-2026-Secure");
const QString kNewPass = QStringLiteral("JourneyNew-2026-Secure");

struct Harness {
    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow* window = nullptr;
    MainBridge* bridge = nullptr;
    QStringList warnings;

    bool start(QString* errorOut = nullptr)
    {
        engine = std::make_unique<QQmlApplicationEngine>();
        warnings.clear();
        QObject::connect(engine.get(), &QQmlEngine::warnings, engine.get(),
                         [this](const QList<QQmlError>& list) {
                             for (const QQmlError& e : list) {
                                 warnings.append(e.toString());
                             }
                         });
        auto& companion = moodboost::companion::AiCompanion::instance();
        engine->setExternalSingletonInstance(QStringLiteral("App.Companion"),
                                             QStringLiteral("AiCompanion"), &companion);
        engine->loadFromModule(QStringLiteral("Moodboost"), QStringLiteral("Main"));
        if (engine->rootObjects().isEmpty()) {
            if (errorOut) *errorOut = warnings.join(QLatin1Char('\n'));
            return false;
        }
        window = qobject_cast<QQuickWindow*>(engine->rootObjects().constFirst());
        bridge = engine->singletonInstance<MainBridge*>(QStringLiteral("Moodboost"),
                                                        QStringLiteral("MainBridge"));
        if (!window || !bridge) {
            if (errorOut) *errorOut = QStringLiteral("Could not obtain app window / MainBridge");
            return false;
        }
        return true;
    }

    void stop()
    {
        window = nullptr;
        bridge = nullptr;
        engine.reset();
        QCoreApplication::processEvents();
    }
};

void collectPassphraseFields(QQuickItem* item, QList<PassphraseField*>& out)
{
    if (!item) return;
    if (auto* field = qobject_cast<PassphraseField*>(item)) {
        if (field->isVisible() && !out.contains(field)) out.append(field);
    }
    for (QQuickItem* child : item->childItems()) collectPassphraseFields(child, out);
}

QList<PassphraseField*> visiblePassphraseFields(QWindow* window)
{
    QList<PassphraseField*> fields;
    if (auto* quickWindow = qobject_cast<QQuickWindow*>(window)) {
        collectPassphraseFields(quickWindow->contentItem(), fields);
    }
    for (PassphraseField* field : window->findChildren<PassphraseField*>()) {
        if (field->isVisible() && !fields.contains(field)) fields.append(field);
    }
    return fields;
}

PassphraseField* passphraseByPlaceholder(QWindow* window, const QString& contains)
{
    for (PassphraseField* field : visiblePassphraseFields(window)) {
        if (field->placeholder().contains(contains, Qt::CaseInsensitive)) return field;
    }
    return nullptr;
}

void typeIntoPassphrase(QWindow* window, PassphraseField* field, const QString& text)
{
    Q_UNUSED(window);
    field->forceActiveFocus(Qt::OtherFocusReason);
    QTest::qWait(30);
    for (const QChar ch : text) {
        const Qt::KeyboardModifiers mods = ch.isUpper() ? Qt::ShiftModifier : Qt::NoModifier;
        QKeyEvent press(QEvent::KeyPress, ch.unicode(), mods, QString(ch));
        QCoreApplication::sendEvent(field, &press);
        QKeyEvent release(QEvent::KeyRelease, ch.unicode(), mods, QString(ch));
        QCoreApplication::sendEvent(field, &release);
    }
    QTest::qWait(30);
}

QQuickItem* visibleItemMatching(QQuickItem* root, const std::function<bool(QQuickItem*)>& pred)
{
    if (!root || !root->isVisible() || root->opacity() <= 0.0) return nullptr;
    if (pred(root)) return root;
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = visibleItemMatching(child, pred)) return found;
    }
    return nullptr;
}

QQuickItem* findObject(QQuickItem* root, const QString& objectName)
{
    return visibleItemMatching(root, [&](QQuickItem* i) { return i->objectName() == objectName; });
}

QQuickItem* findButton(QQuickItem* root, const QString& text)
{
    return visibleItemMatching(root, [&](QQuickItem* i) {
        return i->property("pressed").isValid() && i->property("text").toString() == text;
    });
}

QQuickItem* findAccessible(QQuickItem* root, const QString& accessibleText)
{
    return visibleItemMatching(root, [&](QQuickItem* i) {
        return i->property("accessibleText").toString() == accessibleText;
    });
}

QQuickItem* pageSlot(QQuickWindow* window, int page)
{
    QQuickItem* host = window->findChild<QQuickItem*>(QStringLiteral("moodboostPageHost"));
    if (!host) return nullptr;
    const QString name = QStringLiteral("moodboostPageSlot%1").arg(page);
    for (QQuickItem* child : host->childItems()) {
        if (child->objectName() == name) return child;
    }
    return nullptr;
}

QQuickItem* pageContent(QQuickWindow* window, int page)
{
    QQuickItem* slot = pageSlot(window, page);
    return slot ? slot->property("item").value<QQuickItem*>() : nullptr;
}

bool goToPage(MainBridge* bridge, QQuickWindow* window, int page)
{
    QQuickItem* host = window->findChild<QQuickItem*>(QStringLiteral("moodboostPageHost"));
    if (!host) return false;
    QElapsedTimer timer;
    timer.start();
    // Let any in-flight transition settle before requesting the next page.
    while (timer.elapsed() < 3000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        if (!host->property("switching").toBool()) break;
        QTest::qWait(20);
    }
    bridge->navigateTo(page);
    timer.restart();
    while (timer.elapsed() < 4000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QQuickItem* slot = pageSlot(window, page);
        if (!host->property("switching").toBool()
            && host->property("activePage").toInt() == page
            && slot && slot->isVisible() && slot->isEnabled()
            && slot->property("item").value<QQuickItem*>() != nullptr
            && bridge->currentPage() == page) {
            QTest::qWait(100);
            return true;
        }
        QTest::qWait(20);
    }
    return false;
}

void ensureVisible(QQuickItem* item)
{
    for (QQuickItem* cur = item ? item->parentItem() : nullptr; cur; cur = cur->parentItem()) {
        QQuickItem* flick = nullptr;
        const QVariant flickProp = cur->property("flick");
        if (flickProp.isValid()) {
            flick = flickProp.value<QQuickItem*>();
        } else if (cur->property("contentY").isValid()
                   && cur->property("contentHeight").isValid()
                   && cur->property("contentItem").isValid()) {
            flick = cur;
        }
        if (!flick) continue;
        const QPointF pos = item->mapToItem(flick, QPointF(0, 0));
        if (pos.y() < 4.0 || pos.y() + item->height() > flick->height() - 4.0) {
            const qreal maxY = qMax(0.0, flick->property("contentHeight").toReal() - flick->height());
            const qreal target = qBound(0.0, pos.y() - flick->height() / 2.0 + item->height() / 2.0, maxY);
            flick->setProperty("contentY", target);
            QTest::qWait(80);
        }
        return;
    }
}

void clickItem(QWindow* window, QQuickItem* item)
{
    QVERIFY(item);
    ensureVisible(item);
    const QPointF center = item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
    QTest::qWait(120);
}

void typeText(QWindow* window, const QString& text)
{
    for (const QChar ch : text) {
        if (ch == QLatin1Char(' ')) {
            QTest::keyClick(window, Qt::Key_Space);
        } else {
            QTest::keyClick(window, ch.toLatin1());
        }
    }
}

void typeIntoTextArea(QWindow* window, QQuickItem* area, const QString& text)
{
    QQuickItem* edit = area->property("textArea").value<QQuickItem*>();
    if (!edit) edit = area;
    ensureVisible(area);
    edit->forceActiveFocus(Qt::OtherFocusReason);
    QTest::qWait(30);
    typeText(window, text);
    QTest::qWait(30);
}

QByteArray readAll(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QJsonObject envelopeHeader(const QString& path)
{
    const QJsonObject env = QJsonDocument::fromJson(readAll(path)).object();
    const auto decoded = QByteArray::fromBase64Encoding(
        env.value(QStringLiteral("protected")).toString().toLatin1(),
        QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    return decoded ? QJsonDocument::fromJson(*decoded).object() : QJsonObject();
}

int persistedHeaderScale(const QString& path)
{
    return envelopeHeader(path).value(QStringLiteral("ui")).toObject()
        .value(QStringLiteral("textScale")).toInt();
}

void unlockViaField(MainBridge* bridge, QWindow* window, PassphraseField* field, const QString& pass)
{
    typeIntoPassphrase(window, field, pass);
    bridge->unlockBridge()->submit(field);
}

} // namespace

class TestUserJourney : public QObject {
    Q_OBJECT

private slots:
    void testFullOfflineUserJourneyPersistence();
};

void TestUserJourney::testFullOfflineUserJourneyPersistence()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("MoodboostJourneyTest"));
    QCoreApplication::setApplicationName(QStringLiteral("MoodboostJourneyTest-%1")
                                             .arg(QCoreApplication::applicationPid()));
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir(dataDir).removeRecursively();
    QVERIFY(QDir().mkpath(dataDir));
    auto cleanup = qScopeGuard([&dataDir]() {
        moodboost::ChatModerationLockStore::clear();
        QDir(dataDir).removeRecursively();
    });
    moodboost::ChatModerationLockStore::clear();
    ::qml_register_types_App_Companion();

    QTemporaryDir vaultDir;
    QVERIFY(vaultDir.isValid());
    const QString vaultPath = QDir(vaultDir.path()).filePath(QStringLiteral("journey-vault.jwe"));
    const QString backupPath = QDir(vaultDir.path()).filePath(QStringLiteral("journey-backup.jwe"));
    const QString feedbackPath = QDir(dataDir).filePath(QStringLiteral("journey-feedback-export.txt"));

    QStringList expectedTaskOrder;
    qint64 editedMoodId = 0;
    qint64 quickMoodId = 0;
    qint64 groceriesId = 0;
    qint64 weekendId = 0;
    int expectedMemBestMs = 0;
    QString expectedCountry;
    QString backupRawBeforePassChange;

    // ======================= SESSION 1: first launch, use every feature, lock =======================
    {
        Harness h;
        QString startError;
        QVERIFY2(h.start(&startError), qPrintable(startError));
        MainBridge* b = h.bridge;
        QVERIFY(b && h.window);
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Welcome, 5000);
        QVERIFY(h.warnings.isEmpty());
        QVERIFY(b->welcomeBridge()->recentVaults().isEmpty());

        // Create a real vault through the setup screen fields.
        b->createNewVaultAt(vaultPath);
        QCOMPARE(b->screen(), MainBridge::Setup);
        QTRY_COMPARE_WITH_TIMEOUT(visiblePassphraseFields(h.window).size(), 2, 3000);
        auto setupFields = visiblePassphraseFields(h.window);
        typeIntoPassphrase(h.window, setupFields.at(0), kPass);
        typeIntoPassphrase(h.window, setupFields.at(1), kPass);
        b->vaultSetupBridge()->validateFields(setupFields.at(0), setupFields.at(1));
        QVERIFY(b->vaultSetupBridge()->canCreate());
        b->vaultSetupBridge()->createVault(setupFields.at(0), setupFields.at(1),
                                           QStringLiteral("Journey User"));
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Unlocked, 30000);
        QVERIFY(b->unlocked());
        QVERIFY(QFileInfo::exists(vaultPath));
        QCOMPARE(QDir(vaultDir.path()).entryList(QDir::Files | QDir::Hidden).size(), 1);
        QVERIFY(readAll(vaultPath).startsWith("{\""));
        QCOMPARE(envelopeHeader(vaultPath).value(QStringLiteral("p2c")).toInt(), 600000);
        QCOMPARE(envelopeHeader(vaultPath).value(QStringLiteral("alg")).toString(),
                 QStringLiteral("PBES2-HS512+A256KW"));
        QCOMPARE(envelopeHeader(vaultPath).value(QStringLiteral("enc")).toString(),
                 QStringLiteral("A256GCM"));
        QVERIFY(!readAll(vaultPath).contains("Journey User"));
        QCOMPARE(b->homeBridge()->displayName(), QStringLiteral("Journey User"));

        // Profile, UI prefs, settings, language switch, auto-save.
        QVERIFY(goToPage(b, h.window, 8));
        ProfileBridge* profile = b->profileBridge();
        profile->loadSettingsIntoUi();
        profile->setDisplayName(QStringLiteral("Journey Tester"));
        profile->setThemeMode(QStringLiteral("dark"));
        profile->setTextScale(115);
        profile->setLanguageCode(QStringLiteral("en"));
        profile->setDailyReminderEnabled(true);
        profile->setReminderTime(QStringLiteral("08:15"));
        profile->setAutoLockMinutes(12);
        profile->setLockOnMinimize(false);
        profile->setReduceMotion(true);
        profile->setOnlineContentEnabled(false);
        profile->setGameMoodTuningEnabled(true);
        profile->setAiEnabled(true);
        profile->setTorChatEnabled(true);
        profile->setTorSocksHost(QStringLiteral("127.0.0.1"));
        profile->setTorSocksPort(9150);
        profile->setTorOnionPort(6697);
        profile->setTorOnionUseTls(true);
        profile->acceptHelplineCountryPrompt(0);
        expectedCountry = profile->helplineCountryCode();
        QVERIFY(profile->saveGeneralSettings());
        QVERIFY(profile->autoSaveError().isEmpty());
        QCOMPARE(b->themeMode(), QStringLiteral("dark"));
        QCOMPARE(b->textScale(), 115);
        QCOMPARE(b->languageCode(), QStringLiteral("en"));
        QTRY_VERIFY_WITH_TIMEOUT(b->companionAvailable(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(b->torChatAvailable(), 3000);
        SettingsRepository* sr = b->settingsRepository();
        QCOMPARE(sr->displayName(), QStringLiteral("Journey Tester"));
        QVERIFY(sr->dailyReminderEnabled());
        QCOMPARE(sr->reminderTime(), QStringLiteral("08:15"));
        QCOMPARE(sr->autoLockMinutes(), 12);
        QVERIFY(sr->getBool(QStringLiteral("reduce_motion")));
        QVERIFY(!sr->onlineContentEnabled());
        QVERIFY(sr->gameMoodTuningEnabled());
        QVERIFY(sr->aiEnabled());
        QVERIFY(sr->torChatEnabled());
        QCOMPARE(sr->torSocksPort(), 9150);
        QCOMPARE(sr->torOnionPort(), 6697);
        QVERIFY(sr->torOnionUseTls());
        QCOMPARE(sr->helplineCountry(), expectedCountry);
        QVERIFY(sr->helplineCountryExplicitlyChosen());

        // Auto-save: change scale without pressing save; header must update on disk.
        profile->setTextScale(120);
        QTRY_COMPARE_WITH_TIMEOUT(b->vaultService()->readUiPrefs().textScale, 120, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(persistedHeaderScale(vaultPath), 120, 3000);
        profile->setTextScale(115);
        QVERIFY(profile->saveGeneralSettings());
        QTRY_COMPARE_WITH_TIMEOUT(persistedHeaderScale(vaultPath), 115, 3000);
        // Language switch and return.
        profile->setLanguageCode(QStringLiteral("es"));
        QVERIFY(profile->saveGeneralSettings());
        QCOMPARE(b->languageCode(), QStringLiteral("es"));
        profile->setLanguageCode(QStringLiteral("en"));
        QVERIFY(profile->saveGeneralSettings());
        QCOMPARE(b->languageCode(), QStringLiteral("en"));

        // Mood Journal via UI: select mood, type note, save.
        QVERIFY(goToPage(b, h.window, 1));
        QQuickItem* journalPage = pageContent(h.window, 1);
        QVERIFY(journalPage);
        clickItem(h.window, findButton(journalPage, QStringLiteral("Sad")));
        QQuickItem* journalNote = findAccessible(journalPage, QStringLiteral("Journal note"));
        QVERIFY(journalNote);
        typeIntoTextArea(h.window, journalNote, QStringLiteral("Journal UI check-in"));
        clickItem(h.window, findButton(journalPage, QStringLiteral("Save Entry")));
        MoodRepository* moods = b->moodRepository();
        QTRY_COMPARE_WITH_TIMEOUT(moods->totalCount(), 1, 3000);
        MoodEntry firstMood = moods->fetchAll().first();
        editedMoodId = firstMood.id;
        QCOMPARE(firstMood.note, QStringLiteral("Journal UI check-in"));
        // Edit, add temporary, delete temporary through the bridge.
        b->journalBridge()->editEntry(editedMoodId, QStringLiteral("calm"),
                                      QStringLiteral("Edited journal note"));
        QTRY_COMPARE_WITH_TIMEOUT(b->journalBridge()->entries().first().toMap()
                                      .value(QStringLiteral("note")).toString(),
                                  QStringLiteral("Edited journal note"), 2000);
        b->journalBridge()->saveEntry(QStringLiteral("anxious"), QStringLiteral("Temporary anxious entry"));
        QTRY_COMPARE_WITH_TIMEOUT(moods->totalCount(), 2, 2000);
        const qint64 tempMoodId = b->journalBridge()->entries().first().toMap()
                                      .value(QStringLiteral("id")).toLongLong();
        b->journalBridge()->deleteEntry(tempMoodId);
        QTRY_COMPARE_WITH_TIMEOUT(moods->totalCount(), 1, 2000);

        // Historical entries yesterday and the day before -> 3-day streak with today.
        const qint64 tz = currentTzOffsetMinutes();
        auto localNoonMs = [](const QDate& d) {
            return QDateTime(d, QTime(12, 0), QTimeZone::systemTimeZone()).toMSecsSinceEpoch();
        };
        MoodEntry yesterday;
        yesterday.moodKey = QStringLiteral("grateful");
        yesterday.valence = 2;
        yesterday.note = QStringLiteral("Grateful yesterday");
        yesterday.createdAt = localNoonMs(QDate::currentDate().addDays(-1));
        yesterday.tzOffsetMin = static_cast<int>(tz);
        QVERIFY(moods->insert(yesterday) > 0);
        MoodEntry twoDaysAgo;
        twoDaysAgo.moodKey = QStringLiteral("sad");
        twoDaysAgo.valence = -2;
        twoDaysAgo.note = QStringLiteral("Sad two days ago");
        twoDaysAgo.createdAt = localNoonMs(QDate::currentDate().addDays(-2));
        twoDaysAgo.tzOffsetMin = static_cast<int>(tz);
        QVERIFY(moods->insert(twoDaysAgo) > 0);
        QTRY_COMPARE_WITH_TIMEOUT(moods->totalCount(), 3, 2000);

        // Home via UI: quick note + Happy mood + Save Mood.
        QVERIFY(goToPage(b, h.window, 0));
        QQuickItem* homePage = pageContent(h.window, 0);
        QVERIFY(homePage);
        QQuickItem* quickNote = findObject(homePage, QStringLiteral("moodboostQuickNote"));
        QVERIFY(quickNote);
        typeIntoTextArea(h.window, quickNote, QStringLiteral("Home UI quick note"));
        clickItem(h.window, findButton(homePage, QStringLiteral("Happy")));
        clickItem(h.window, findButton(homePage, QStringLiteral("Save Mood")));
        QTRY_COMPARE_WITH_TIMEOUT(moods->totalCount(), 4, 3000);
        MoodEntry quickMood = moods->fetchAll().first();
        quickMoodId = quickMood.id;
        QCOMPARE(quickMood.note, QStringLiteral("Home UI quick note"));
        QCOMPARE(quickMood.moodKey, QStringLiteral("happy"));
        QTRY_COMPARE_WITH_TIMEOUT(b->homeBridge()->totalEntries(), 4, 2000);
        QVERIFY(b->homeBridge()->currentStreak() >= 3);
        QVERIFY(b->achievementRepository()->isUnlocked(QStringLiteral("streak_3")));
        QVERIFY(!b->homeBridge()->affirmationText().isEmpty());
        b->homeBridge()->refreshAffirmation();
        QTRY_VERIFY_WITH_TIMEOUT(!b->homeBridge()->affirmationText().isEmpty()
                                     && !b->homeBridge()->affirmationBusy(), 2000);
        b->homeBridge()->dismissSupportBanner();
        QVERIFY(sr->supportBannerDismissedAtMs() > 0);

        // Analytics page.
        QVERIFY(goToPage(b, h.window, 2));
        QTRY_COMPARE_WITH_TIMEOUT(b->analyticsBridge()->totalEntries(), 4, 3000);
        QVERIFY(b->analyticsBridge()->currentStreak() >= 3);
        QCOMPARE(b->analyticsBridge()->trend().size(), 7);
        QCOMPARE(b->analyticsBridge()->recentEntries().size(), 4);
        QVERIFY(b->analyticsBridge()->distribution().size() >= 4);

        // Tasks: quick add via UI Enter, bridge CRUD, filtering, reorder, Pomodoro.
        QVERIFY(goToPage(b, h.window, 4));
        QQuickItem* tasksPage = pageContent(h.window, 4);
        QVERIFY(tasksPage);
        QQuickItem* quickAdd = findAccessible(tasksPage, QStringLiteral("Quick add task"));
        QVERIFY(quickAdd);
        ensureVisible(quickAdd);
        clickItem(h.window, quickAdd);
        typeText(h.window, QStringLiteral("Buy groceries"));
        QTest::keyClick(h.window, Qt::Key_Return);
        TasksBridge* tasks = b->tasksBridge();
        TaskRepository* taskRepo = b->taskRepository();
        QTRY_COMPARE_WITH_TIMEOUT(taskRepo->fetchAll().size(), 1, 3000);
        tasks->setQuickAddText(QStringLiteral("Plan weekend trip"));
        QVERIFY(tasks->submitQuickAdd());
        QTRY_COMPARE_WITH_TIMEOUT(taskRepo->fetchAll().size(), 2, 2000);
        QVERIFY(tasks->saveEditedTask(0, QStringLiteral("Call dentist"),
                                      QStringLiteral("Book annual checkup"), true,
                                      QStringLiteral("2026-12-31"), 2, QStringLiteral("health, phone"), false));
        QTRY_COMPARE_WITH_TIMEOUT(taskRepo->fetchAll().size(), 3, 2000);
        auto taskIdByTitle = [&](const QString& title) -> qint64 {
            for (const TaskItem& t : taskRepo->fetchAll()) {
                if (t.title == title) return t.id;
            }
            return 0;
        };
        groceriesId = taskIdByTitle(QStringLiteral("Buy groceries"));
        weekendId = taskIdByTitle(QStringLiteral("Plan weekend trip"));
        const qint64 dentistId = taskIdByTitle(QStringLiteral("Call dentist"));
        QVERIFY(groceriesId > 0 && weekendId > 0 && dentistId > 0);
        QVERIFY(tasks->saveEditedTask(groceriesId, QStringLiteral("Buy weekly groceries"),
                                      QStringLiteral("From market"), false, QString(), 1,
                                      QStringLiteral("home, errands"), false));
        QTRY_VERIFY_WITH_TIMEOUT(
            taskRepo->findById(groceriesId).has_value()
                && taskRepo->findById(groceriesId)->tags == QStringLiteral("#home,#errands"), 2000);
        QVERIFY(tasks->setTaskCompleted(weekendId, true));
        QTRY_VERIFY_WITH_TIMEOUT(
            taskRepo->findById(weekendId).has_value() && taskRepo->findById(weekendId)->isCompleted, 2000);
        tasks->setViewFilter(0);
        tasks->setSortMode(0);
        QVERIFY(tasks->reorderAllowed());
        QVERIFY(tasks->moveTask(0, 2));
        QTRY_COMPARE_WITH_TIMEOUT(tasks->tasks().size(), 3, 2000);
        expectedTaskOrder.clear();
        for (const QVariant& v : tasks->tasks()) expectedTaskOrder.append(v.toMap().value(QStringLiteral("title")).toString());
        QVERIFY(expectedTaskOrder.contains(QStringLiteral("Call dentist")));
        tasks->setSearchQuery(QStringLiteral("dentist"));
        QTRY_COMPARE_WITH_TIMEOUT(tasks->tasks().size(), 1, 2000);
        QCOMPARE(tasks->tasks().first().toMap().value(QStringLiteral("title")).toString(),
                 QStringLiteral("Call dentist"));
        tasks->setSearchQuery(QString());
        QTRY_COMPARE_WITH_TIMEOUT(tasks->tasks().size(), 3, 2000);
        tasks->setQuickAddText(QStringLiteral("Temporary task"));
        QVERIFY(tasks->submitQuickAdd());
        QTRY_COMPARE_WITH_TIMEOUT(taskRepo->fetchAll().size(), 4, 2000);
        const qint64 tempTaskId = taskIdByTitle(QStringLiteral("Temporary task"));
        QVERIFY(tempTaskId > 0);
        tasks->selectTask(tempTaskId, QStringLiteral("Temporary task"));
        QVERIFY(tasks->deleteSelectedTask());
        QTRY_COMPARE_WITH_TIMEOUT(taskRepo->fetchAll().size(), 3, 2000);
        tasks->selectTask(groceriesId, QStringLiteral("Buy weekly groceries"));
        tasks->togglePomodoro();
        QVERIFY(tasks->pomodoroRunning());
        QTest::qWait(1100);
        tasks->resetPomodoro();
        QVERIFY(!tasks->pomodoroRunning());
        QVERIFY(tasks->clockText().contains(QStringLiteral("25:00")));
        tasks->clearTaskSelection();
        expectedTaskOrder.clear();
        for (const QVariant& v : tasks->tasks()) expectedTaskOrder.append(v.toMap().value(QStringLiteral("title")).toString());

        // Games, Gratitude, Breathing.
        QVERIFY(goToPage(b, h.window, 5));
        GamesBridge* games = b->gamesBridge();
        games->refresh();
        QCOMPARE(games->allTools().size(), 8);
        QVERIFY(games->hasLatestMood());
        QCOMPARE(games->latestMoodKey(), QStringLiteral("happy"));
        QVERIFY(!games->moodBanner().isEmpty());
        QVERIFY(games->moodTuningEnabled());

        // 2048.
        games->openTool(4);
        auto* g2048 = games->game2048();
        for (int round = 0; round < 6 && b->gameStatsRepository()->getOrDefault(QStringLiteral("2048")).highScore <= 0; ++round) {
            g2048->resetGame();
            for (int i = 0; i < 80 && g2048->score() <= 0; ++i) g2048->move(i % 4);
        }
        QTRY_VERIFY_WITH_TIMEOUT(
            b->gameStatsRepository()->getOrDefault(QStringLiteral("2048")).highScore > 0, 2000);
        // Tic-Tac-Toe Hard: play to completion and verify stats.
        games->openTool(6);
        auto* ttt = games->ticTacToe();
        ttt->setDifficulty(2);
        ttt->newGame();
        for (int guard = 0; guard < 9 && !ttt->finished(); ++guard) {
            const QVariantList board = ttt->board();
            for (int i = 0; i < board.size(); ++i) {
                if (board.at(i).toInt() == 0) {
                    ttt->cellClicked(i);
                    break;
                }
            }
        }
        QVERIFY(ttt->finished());
        QVERIFY(ttt->hasStats());
        int tttTotal = 0;
        for (const GameStatRecord& r : b->gameStatsRepository()->fetchAll()) {
            if (r.gameId == QStringLiteral("tictactoe")) tttTotal += r.wins + r.draws + r.losses;
        }
        QCOMPARE(tttTotal, 1);

        // Memory Match: solve using observed face-up symbols.
        games->openTool(3);
        auto* memory = games->memoryMatch();
        memory->resetGame();
        QHash<QString, QVector<int>> knownSymbols;
        QSet<int> knownMatched;
        auto cardText = [&](int idx) {
            return memory->cards().at(idx).toMap().value(QStringLiteral("text")).toString();
        };
        auto isKnown = [&](int idx) {
            for (auto it = knownSymbols.cbegin(); it != knownSymbols.cend(); ++it) {
                if (it.value().contains(idx)) return true;
            }
            return false;
        };
        for (int guard = 0; guard < 50 && memory->pairsFound() < 8; ++guard) {
            int a = -1, b = -1;
            for (auto it = knownSymbols.cbegin(); it != knownSymbols.cend(); ++it) {
                QVector<int> avail;
                for (int idx : it.value()) if (!knownMatched.contains(idx)) avail.append(idx);
                if (avail.size() >= 2) { a = avail.at(0); b = avail.at(1); break; }
            }
            if (a >= 0) {
                memory->pickCard(a);
                memory->pickCard(b);
                knownMatched.insert(a);
                knownMatched.insert(b);
                continue;
            }
            for (int i = 0; i < 16 && a < 0; ++i) {
                if (!knownMatched.contains(i) && !isKnown(i)) a = i;
            }
            QVERIFY(a >= 0);
            const int before = memory->pairsFound();
            memory->pickCard(a);
            const QString symA = cardText(a);
            knownSymbols[symA].append(a);
            b = -1;
            for (int idx : knownSymbols.value(symA)) {
                if (idx != a && !knownMatched.contains(idx)) { b = idx; break; }
            }
            if (b < 0) {
                for (int i = 0; i < 16 && b < 0; ++i) {
                    if (i != a && !knownMatched.contains(i) && !isKnown(i)) b = i;
                }
            }
            if (b < 0) {
                for (int i = 0; i < 16 && b < 0; ++i) if (i != a && !knownMatched.contains(i)) b = i;
            }
            QVERIFY(b >= 0);
            memory->pickCard(b);
            const QString symB = cardText(b);
            if (!knownSymbols.value(symB).contains(b)) knownSymbols[symB].append(b);
            if (memory->pairsFound() > before) {
                knownMatched.insert(a);
                knownMatched.insert(b);
            } else {
                QTest::qWait(820);
            }
        }
        QCOMPARE(memory->pairsFound(), 8);
        QVERIFY(memory->hasBestTime());
        const auto memStat = b->gameStatsRepository()->getOrDefault(QStringLiteral("memory"));
        QVERIFY(memStat.bestTimeMs.has_value());
        expectedMemBestMs = static_cast<int>(*memStat.bestTimeMs);
        QVERIFY2(b->achievementRepository()->isUnlocked(QStringLiteral("memory_fast")),
                 qPrintable(QStringLiteral("Memory Match took %1 ms").arg(expectedMemBestMs)));

        // Minesweeper: reveal every safe cell after guaranteed-safe first click.
        games->openTool(7);
        auto* mines = games->minesweeper();
        mines->setDifficulty(0);
        mines->resetGame();
        mines->revealCell(4, 4);
        const QVariantList mineCells = mines->cells();
        for (const QVariant& v : mineCells) {
            const QVariantMap cell = v.toMap();
            if (!cell.value(QStringLiteral("hasMine")).toBool()) {
                mines->revealCell(cell.value(QStringLiteral("x")).toInt(),
                                  cell.value(QStringLiteral("y")).toInt());
            }
        }
        QVERIFY(mines->won());
        QVERIFY(b->gameStatsRepository()->getOrDefault(QStringLiteral("minesweeper"),
                                                        QStringLiteral("beginner")).bestTimeMs.has_value());
        QVERIFY(b->achievementRepository()->isUnlocked(QStringLiteral("minesweeper_win")));

        // Tetris: start, move/rotate/drop, pause; verify score persistence.
        games->openTool(8);
        auto* tetris = games->tetris();
        tetris->resetGame();
        tetris->togglePause();
        tetris->softDrop();
        tetris->softDrop();
        tetris->rotateCW();
        tetris->moveLeft();
        tetris->moveRight();
        tetris->hardDrop();
        tetris->pauseGame();
        QVERIFY(b->gameStatsRepository()->getOrDefault(QStringLiteral("tetris")).highScore > 0);

        // Snake: UI start/pause smoke test; seed a high score for persistence surfaces.
        games->openTool(5);
        auto* snake = games->snake();
        snake->resetGame();
        snake->togglePause();
        QTest::qWait(150);
        snake->pauseGame();
        QVERIFY(b->gameStatsRepository()->recordScore(QStringLiteral("snake"), 120));
        QVERIFY(b->achievementRepository()->unlock(QStringLiteral("snake_100")));
        games->refresh();
        QVERIFY(snake->highScore() >= 120);

        // Gratitude Journal: prompt, save two entries, reflection, history.
        games->openTool(2);
        auto* gratitude = games->gratitude();
        const QString promptBefore = gratitude->promptText();
        gratitude->nextPrompt();
        QVERIFY(gratitude->promptText() != promptBefore);
        gratitude->setDraftText(QStringLiteral("Grateful for a quiet morning and supportive friends"));
        gratitude->saveEntry();
        QTRY_COMPARE_WITH_TIMEOUT(gratitude->history().size(), 1, 2000);
        const qint64 firstGratitudeId = b->gratitudeRepository()->fetchAll().first().id;
        gratitude->setDraftText(QStringLiteral("Grateful for a healthy day"));
        gratitude->saveEntry();
        QTRY_COMPARE_WITH_TIMEOUT(gratitude->history().size(), 2, 2000);
        QVERIFY(b->gratitudeRepository()->saveReflection(firstGratitudeId,
                                                         QStringLiteral("Saved gratitude reflection")));
        gratitude->reloadHistory();
        bool sawReflection = false;
        for (const QVariant& v : gratitude->history()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("id")).toLongLong() == firstGratitudeId
                && m.value(QStringLiteral("reflection")).toString() == QStringLiteral("Saved gratitude reflection")) {
                sawReflection = true;
            }
        }
        QVERIFY(sawReflection);
        gratitude->requestReflection();
        QVERIFY(gratitude->reflectionVisible());
        QVERIFY(gratitude->reflectionText().contains(QStringLiteral("AI model")));
        gratitude->dismissReflection();

        // Breathing: pattern/session start/stop.
        games->openTool(1);
        auto* breathing = games->breathing();
        breathing->setPattern(1);
        breathing->startSession();
        QVERIFY(breathing->running());
        QVERIFY(!breathing->phaseLabel().isEmpty());
        QTest::qWait(1100);
        breathing->endSession();
        QVERIFY(!breathing->running());
        games->closeTool();

        // Achievements page/state.
        games->refresh();
        QSet<QString> unlockedIds;
        for (const QVariant& v : games->achievements()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("unlocked")).toBool()) unlockedIds.insert(m.value(QStringLiteral("id")).toString());
        }
        QVERIFY(unlockedIds.contains(QStringLiteral("streak_3")));
        QVERIFY(unlockedIds.contains(QStringLiteral("memory_fast")));
        QVERIFY(unlockedIds.contains(QStringLiteral("minesweeper_win")));
        QVERIFY(unlockedIds.contains(QStringLiteral("snake_100")));

        // Library (offline cached mode): suggestion/detail, favorite, history, cached results, player URL guard.
        QVERIFY(goToPage(b, h.window, 3));
        LibraryBridge* library = b->libraryBridge();
        library->refreshLibrary();
        library->openArchiveSuggestion(QStringLiteral("journey-book"), QStringLiteral("Journey Book"),
                                       QStringLiteral("A calm cached book"), QStringLiteral("texts"),
                                       QStringLiteral("https://archive.org/details/journey-book"),
                                       QStringLiteral("Mindfulness"));
        QVERIFY(library->hasActiveItem());
        QVERIFY(library->detailOpen());
        QCOMPARE(library->activeItem().value(QStringLiteral("title")).toString(), QStringLiteral("Journey Book"));
        library->toggleFavoriteForActive();
        QVERIFY(b->contentRepository()->isFavorite(QStringLiteral("journey-book")));
        CachedContentItem audio;
        audio.identifier = QStringLiteral("journey-audio");
        audio.title = QStringLiteral("Journey Audio");
        audio.mediaType = QStringLiteral("audio");
        audio.category = QStringLiteral("Calm");
        QVERIFY(b->contentRepository()->upsertCachedContent(audio));
        library->closeDetail();
        library->refreshLibrary();
        QTRY_VERIFY_WITH_TIMEOUT(library->favorites().size() >= 1, 2000);
        QVERIFY(library->results().size() >= 2);
        library->openFavoriteItem(QStringLiteral("journey-book"));
        QVERIFY(library->hasActiveItem());
        QVERIFY(library->activeItem().value(QStringLiteral("isFavorite")).toBool());
        library->closeDetail();
        QVERIFY(b->contentRepository()->recentlyViewedRefs(QStringLiteral("ia"), 7)
                    .contains(QStringLiteral("journey-book")));
        PlayerBridge* player = library->player();
        player->setVolume(0.5);
        QCOMPARE(player->volume(), 0.5);
        player->playStream(QUrl(QStringLiteral("http://example.invalid/test.mp3")),
                           QStringLiteral("Bad stream"), false);
        QVERIFY(!player->hasMedia());
        QCOMPARE(player->title(), QStringLiteral("Invalid media stream URL"));
        if (qEnvironmentVariableIsSet("MOODBOOST_LIVE_ONLINE_TEST")) {
            // Optional live Internet Archive smoke check (not part of offline CI).
            library->setSearchQuery(QStringLiteral("meditation"));
            profile->setOnlineContentEnabled(true);
            QVERIFY(profile->saveGeneralSettings());
            library->submitSearch();
            QTRY_VERIFY_WITH_TIMEOUT(library->statusMessage().contains(QStringLiteral("Showing"))
                                         || library->statusMessage().contains(QStringLiteral("No archive.org")), 30000);
            QVERIFY2(library->statusMessage().contains(QStringLiteral("Showing")),
                     qPrintable(library->statusMessage()));
            QVERIFY(library->results().size() > 0);
            QVERIFY(library->onlineEnabled());
            profile->setOnlineContentEnabled(false);
            QVERIFY(profile->saveGeneralSettings());
            library->refreshLibrary();
        }

        // Feedback save + plaintext export.
        b->feedbackBridge()->reset();
        QVERIFY(b->feedbackBridge()->saveFeedback(QStringLiteral("Suggestion"), 5,
                                                  QStringLiteral("Journey feedback message")));
        QTRY_COMPARE_WITH_TIMEOUT(b->feedbackRepository()->fetchAll().size(), 1, 2000);
        b->feedbackBridge()->exportPlaintext(feedbackPath, QStringLiteral("Suggestion"), 4,
                                             QStringLiteral("Draft feedback note"));
        QVERIFY(QFileInfo::exists(feedbackPath));
        const QByteArray feedbackBytes = readAll(feedbackPath);
        QVERIFY(feedbackBytes.contains("Journey feedback message"));
        QVERIFY(feedbackBytes.contains("Draft feedback note"));

        // Tor chat with a loopback mock relay, through TorChatBridge moderation.
        TorChatBridge* torBridge = b->torChatBridge();
        QTRY_VERIFY_WITH_TIMEOUT(torBridge->moderationModelReady(), 10000);
        QTcpServer mockServer;
        QVERIFY(mockServer.listen(QHostAddress::LocalHost, 0));
        QStringList receivedFromClient;
        QStringList joinedNicks;
        QObject::connect(&mockServer, &QTcpServer::newConnection, &mockServer, [&]() {
            QTcpSocket* client = mockServer.nextPendingConnection();
            QObject::connect(client, &QTcpSocket::readyRead, client, [&, client]() {
                while (client->canReadLine()) {
                    const QString line = QString::fromUtf8(client->readLine()).trimmed();
                    receivedFromClient.append(line);
                    if (line.startsWith(QLatin1String("NICK "))) {
                        const QString nick = line.mid(5).trimmed();
                        joinedNicks.append(nick);
                        client->write(QStringLiteral(":mock.onion 001 %1 :Welcome\r\n").arg(nick).toUtf8());
                    } else if (line.startsWith(QLatin1String("JOIN "))) {
                        const QString chan = line.mid(5).trimmed();
                        const QString nick = joinedNicks.isEmpty() ? QStringLiteral("JourneyNick") : joinedNicks.last();
                        client->write(QStringLiteral(":%1!u@tor.onion JOIN %2\r\n").arg(nick, chan).toUtf8());
                        client->write(QStringLiteral(":mock.onion 353 %1 = %2 :%1 KindPine204\r\n")
                                          .arg(nick, chan).toUtf8());
                        client->write(QStringLiteral(":mock.onion 366 %1 %2 :End of /NAMES list.\r\n")
                                          .arg(nick, chan).toUtf8());
                        client->write("PING :journey-token\r\n");
                        client->write(QStringLiteral(":KindPine204!u@tor.onion PRIVMSG %1 :Hi journey, calm day!\r\n")
                                          .arg(chan).toUtf8());
                    }
                }
            });
        });
        TorChatService* torService = b->torChatService();
        QVERIFY(torService);
        torService->connectLoopbackForTest(mockServer.serverPort(), QStringLiteral("JourneyNick"));
        QTRY_COMPARE_WITH_TIMEOUT(torService->state(), TorChatService::ConnectionState::Joined, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(receivedFromClient.contains(QStringLiteral("PONG :journey-token")), 3000);
        // Peer message must pass local moderation then appear in the bridge model.
        auto hasTorContent = [&](const QString& needle) {
            for (int row = 0; row < torBridge->messagesModel()->rowCount(); ++row) {
                const QModelIndex idx = torBridge->messagesModel()->index(row, 0);
                if (idx.data(TorChatMessageModel::ContentRole).toString().contains(needle)) return true;
            }
            return false;
        };
        QTRY_VERIFY_WITH_TIMEOUT(hasTorContent(QStringLiteral("calm day")), 10000);
        // TorChatPage UI outgoing message through moderation.
        QVERIFY(goToPage(b, h.window, 7));
        QQuickItem* torPage = pageContent(h.window, 7);
        QVERIFY(torPage);
        QQuickItem* torInput = findObject(torPage, QStringLiteral("torChatInputField"));
        QQuickItem* torSend = findObject(torPage, QStringLiteral("torSendButton"));
        QVERIFY(torInput && torSend);
        ensureVisible(torInput);
        clickItem(h.window, torInput);
        typeText(h.window, QStringLiteral("Hello from Tor UI"));
        QTRY_VERIFY_WITH_TIMEOUT(torSend->isEnabled(), 2000);
        clickItem(h.window, torSend);
        QTRY_VERIFY_WITH_TIMEOUT(
            receivedFromClient.contains(QStringLiteral("PRIVMSG #moodboost-community :Hello from Tor UI")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(torBridge->messagesModel()->rowCount() >= 2, 3000);
        QVERIFY(torService->isJoined());
        torBridge->muteSender(QStringLiteral("QuietJourney"));
        torBridge->blockSender(QStringLiteral("BlockedJourney"));
        QVERIFY(sr->getString(QStringLiteral("tor_chat_muted_senders"))
                    .contains(QStringLiteral("QuietJourney")));
        QVERIFY(sr->getString(QStringLiteral("tor_chat_blocked_senders"))
                    .contains(QStringLiteral("BlockedJourney")));

        // AI Companion: ephemeral transcript cleared by New chat and by lock.
        QVERIFY(goToPage(b, h.window, 6));
        CompanionBridge* companion = b->companionBridge();
        auto* chatModel = static_cast<CompanionMessageModel*>(companion->messagesModel());
        QVERIFY(chatModel);
        moodboost::AIMessage ephemeral;
        ephemeral.role = QStringLiteral("user");
        ephemeral.content = QStringLiteral("ephemeral chatter");
        ephemeral.createdAt = moodboost::currentUtcMs();
        chatModel->appendMessage(ephemeral);
        QCOMPARE(chatModel->rowCount(), 1);
        companion->newConversation();
        QCOMPARE(chatModel->rowCount(), 0);
        chatModel->appendMessage(ephemeral);
        QCOMPARE(chatModel->rowCount(), 1);
        QVERIFY(!b->companionBridge()->modelInstalled());

        // Draft to be persisted through lock.
        b->setDraft(QStringLiteral("home_quick_note"), QStringLiteral("Draft kept across lock"));
        QVERIFY(h.warnings.isEmpty());

        // Lock via Ctrl+L. All dirty data must be flushed by the lock sequence.
        QTest::keyClick(h.window, Qt::Key_L, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Unlock, 5000);
        QVERIFY(!b->unlocked());
        QVERIFY(torBridge->messagesModel()->rowCount() == 0);
        QVERIFY(chatModel->rowCount() == 0);
        QVERIFY(torService->state() == TorChatService::ConnectionState::Disconnected);
        const QByteArray lockedRaw = readAll(vaultPath);
        QVERIFY(!lockedRaw.isEmpty());
        for (const char* secret : {"Journal UI check-in", "Edited journal note", "Draft kept across lock",
                                   "ephemeral chatter", "Journey feedback message", "Journey Tester",
                                   "Grateful yesterday", "Saved gratitude reflection"}) {
            QVERIFY2(!lockedRaw.contains(secret), secret);
        }
        QCOMPARE(QDir(vaultDir.path()).entryList(QDir::Files | QDir::Hidden).size(), 1);

        // Wrong passphrase rejected through Unlock UI, then correct passphrase.
        auto unlockFields = visiblePassphraseFields(h.window);
        QCOMPARE(unlockFields.size(), 1);
        unlockViaField(b, h.window, unlockFields.first(), QStringLiteral("WrongJourneyPass-2026"));
        QTRY_VERIFY_WITH_TIMEOUT(!b->unlockBridge()->busy() && !b->unlockBridge()->error().isEmpty(), 30000);
        QVERIFY(!b->unlocked());
        QTRY_VERIFY_WITH_TIMEOUT(!b->unlockBridge()->busy() && b->unlockBridge()->canUnlock(), 5000);
        unlockFields = visiblePassphraseFields(h.window);
        QCOMPARE(unlockFields.size(), 1);
        unlockViaField(b, h.window, unlockFields.first(), kPass);
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Unlocked, 30000);
        QVERIFY(b->unlocked());

        // Verify in-session restore after lock/unlock.
        QTRY_COMPARE_WITH_TIMEOUT(b->homeBridge()->displayName(), QStringLiteral("Journey Tester"), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(b->homeBridge()->totalEntries(), 4, 3000);
        QVERIFY(b->homeBridge()->currentStreak() >= 3);
        QQuickItem* restoredHome = pageContent(h.window, 0);
        QVERIFY(restoredHome);
        QQuickItem* restoredQuickNote = findObject(restoredHome, QStringLiteral("moodboostQuickNote"));
        QVERIFY(restoredQuickNote);
        QTRY_COMPARE_WITH_TIMEOUT(restoredQuickNote->property("text").toString(),
                                  QStringLiteral("Draft kept across lock"), 3000);
        QVERIFY(goToPage(b, h.window, 1));
        QTRY_COMPARE_WITH_TIMEOUT(b->journalBridge()->entries().size(), 4, 3000);
        QVERIFY(goToPage(b, h.window, 4));
        QTRY_COMPARE_WITH_TIMEOUT(b->tasksBridge()->tasks().size(), 3, 3000);
        QStringList restoredTasks;
        for (const QVariant& v : b->tasksBridge()->tasks()) {
            restoredTasks.append(v.toMap().value(QStringLiteral("title")).toString());
        }
        QCOMPARE(restoredTasks, expectedTaskOrder);
        QVERIFY(b->taskRepository()->findById(weekendId)->isCompleted);
        QVERIFY(goToPage(b, h.window, 5));
        b->gamesBridge()->refresh();
        QVERIFY(b->gamesBridge()->snake()->highScore() >= 120);
        QVERIFY(b->gamesBridge()->memoryMatch()->hasBestTime());
        QVERIFY(b->gamesBridge()->gratitude()->history().size() == 2);
        QVERIFY(b->gamesBridge()->achievements().size() >= 15);
        QVERIFY(goToPage(b, h.window, 3));
        b->libraryBridge()->refreshLibrary();
        QTRY_VERIFY_WITH_TIMEOUT(b->libraryBridge()->favorites().size() >= 1, 2000);
        QVERIFY(b->feedbackRepository()->fetchAll().size() == 1);
        QVERIFY(sr->getString(QStringLiteral("tor_chat_muted_senders")).contains(QStringLiteral("QuietJourney")));
        QVERIFY(h.warnings.isEmpty());
        b->clearDraft(QStringLiteral("home_quick_note"));
        // Let pending clearDraft persist on lock/restart.
        QTest::keyClick(h.window, Qt::Key_L, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Unlock, 5000);
        QVERIFY(h.warnings.isEmpty());
        h.stop();
    }

    // ======================= SESSION 2: full process restart, backup, password, restore =======================
    {
        Harness h;
        QString startError;
        QVERIFY2(h.start(&startError), qPrintable(startError));
        MainBridge* b = h.bridge;
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Welcome, 5000);
        const QVariantList recent = b->welcomeBridge()->recentVaults();
        QVERIFY(!recent.isEmpty());
        QCOMPARE(QDir::cleanPath(recent.first().toMap().value(QStringLiteral("path")).toString()),
                 QDir::cleanPath(vaultPath));

        b->openVaultFile(vaultPath);
        QCOMPARE(b->screen(), MainBridge::Unlock);
        // UI prefs read from the protected header before unlock.
        QCOMPARE(b->themeMode(), QStringLiteral("dark"));
        QCOMPARE(b->textScale(), 115);
        QCOMPARE(b->languageCode(), QStringLiteral("en"));
        auto fields = visiblePassphraseFields(h.window);
        QCOMPARE(fields.size(), 1);
        unlockViaField(b, h.window, fields.first(), kPass);
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Unlocked, 30000);
        QVERIFY(b->unlocked());

        // Fresh-process persistence check across all data types.
        QTRY_COMPARE_WITH_TIMEOUT(b->homeBridge()->displayName(), QStringLiteral("Journey Tester"), 3000);
        QCOMPARE(b->homeBridge()->totalEntries(), 4);
        QVERIFY(b->homeBridge()->currentStreak() >= 3);
        QVERIFY(b->settingsRepository()->dailyReminderEnabled());
        QCOMPARE(b->settingsRepository()->reminderTime(), QStringLiteral("08:15"));
        QCOMPARE(b->settingsRepository()->autoLockMinutes(), 12);
        QVERIFY(b->settingsRepository()->getBool(QStringLiteral("reduce_motion")));
        QVERIFY(!b->settingsRepository()->onlineContentEnabled());
        QVERIFY(b->settingsRepository()->aiEnabled());
        QVERIFY(b->settingsRepository()->torChatEnabled());
        QCOMPARE(b->settingsRepository()->torSocksPort(), 9150);
        QCOMPARE(b->settingsRepository()->torOnionPort(), 6697);
        QCOMPARE(b->settingsRepository()->helplineCountry(), expectedCountry);
        QVERIFY(b->settingsRepository()->supportBannerDismissedAtMs() > 0);
        QVERIFY(b->settingsRepository()->getString(QStringLiteral("tor_chat_muted_senders")).contains(QStringLiteral("QuietJourney")));
        QVERIFY(b->settingsRepository()->getString(QStringLiteral("tor_chat_blocked_senders")).contains(QStringLiteral("BlockedJourney")));

        QVERIFY(goToPage(b, h.window, 1));
        QTRY_COMPARE_WITH_TIMEOUT(b->journalBridge()->entries().size(), 4, 3000);
        const auto restoredEdited = b->moodRepository()->findById(editedMoodId);
        QVERIFY(restoredEdited.has_value());
        QCOMPARE(restoredEdited->moodKey, QStringLiteral("calm"));
        QCOMPARE(restoredEdited->note, QStringLiteral("Edited journal note"));
        QVERIFY(b->moodRepository()->findById(quickMoodId).has_value());
        QVERIFY(goToPage(b, h.window, 2));
        QTRY_COMPARE_WITH_TIMEOUT(b->analyticsBridge()->totalEntries(), 4, 3000);
        QCOMPARE(b->analyticsBridge()->recentEntries().size(), 4);
        QVERIFY(goToPage(b, h.window, 4));
        QTRY_COMPARE_WITH_TIMEOUT(b->tasksBridge()->tasks().size(), 3, 3000);
        QStringList tasksAfterRestart;
        for (const QVariant& v : b->tasksBridge()->tasks()) {
            tasksAfterRestart.append(v.toMap().value(QStringLiteral("title")).toString());
        }
        QCOMPARE(tasksAfterRestart, expectedTaskOrder);
        QVERIFY(b->taskRepository()->findById(weekendId)->isCompleted);
        QCOMPARE(b->taskRepository()->findById(groceriesId)->tags, QStringLiteral("#home,#errands"));
        QVERIFY(goToPage(b, h.window, 5));
        b->gamesBridge()->refresh();
        QVERIFY(b->gamesBridge()->snake()->highScore() >= 120);
        QVERIFY(b->gamesBridge()->memoryMatch()->hasBestTime());
        QCOMPARE(static_cast<int>(b->gamesBridge()->memoryMatch()->bestTimeSeconds() * 1000.0),
                 expectedMemBestMs);
        QVERIFY(b->gamesBridge()->minesweeper()->hasBestTime());
        QVERIFY(b->gamesBridge()->tetris()->highScore() > 0);
        QVERIFY(b->gamesBridge()->game2048()->highScore() > 0);
        QVERIFY(b->gamesBridge()->gratitude()->history().size() == 2);
        bool restoredReflectionSeen = false;
        for (const QVariant& v : b->gamesBridge()->gratitude()->history()) {
            if (v.toMap().value(QStringLiteral("reflection")).toString() == QStringLiteral("Saved gratitude reflection")) {
                restoredReflectionSeen = true;
            }
        }
        QVERIFY(restoredReflectionSeen);
        QSet<QString> restoredAchievements;
        for (const QVariant& v : b->gamesBridge()->achievements()) {
            if (v.toMap().value(QStringLiteral("unlocked")).toBool()) restoredAchievements.insert(v.toMap().value(QStringLiteral("id")).toString());
        }
        QVERIFY(restoredAchievements.contains(QStringLiteral("streak_3")));
        QVERIFY(restoredAchievements.contains(QStringLiteral("memory_fast")));
        QVERIFY(restoredAchievements.contains(QStringLiteral("minesweeper_win")));
        QVERIFY(restoredAchievements.contains(QStringLiteral("snake_100")));
        QVERIFY(goToPage(b, h.window, 3));
        b->libraryBridge()->refreshLibrary();
        QTRY_VERIFY_WITH_TIMEOUT(b->libraryBridge()->favorites().size() >= 1, 2000);
        QVERIFY(b->contentRepository()->isFavorite(QStringLiteral("journey-book")));
        QVERIFY(b->contentRepository()->findCached(QStringLiteral("journey-audio")).has_value());
        QVERIFY(b->contentRepository()->recentlyViewedRefs(QStringLiteral("ia"), 7).contains(QStringLiteral("journey-book")));
        QVERIFY(b->feedbackRepository()->fetchAll().size() == 1);
        QVERIFY(b->feedbackRepository()->fetchAll().first().message == QStringLiteral("Journey feedback message"));
        // Draft was cleared before lock; Home must not restore it.
        QVERIFY(goToPage(b, h.window, 0));
        QQuickItem* freshHome = pageContent(h.window, 0);
        QQuickItem* freshNote = findObject(freshHome, QStringLiteral("moodboostQuickNote"));
        QVERIFY(freshNote);
        QVERIFY(freshNote->property("text").toString().isEmpty());
        QVERIFY(b->companionBridge()->messagesModel()->rowCount() == 0);

        // Profile settings loaded fresh.
        QVERIFY(goToPage(b, h.window, 8));
        ProfileBridge* profile = b->profileBridge();
        QTRY_COMPARE_WITH_TIMEOUT(profile->displayName(), QStringLiteral("Journey Tester"), 2000);
        QCOMPARE(profile->themeMode(), QStringLiteral("dark"));
        QCOMPARE(profile->textScale(), 115);
        QCOMPARE(profile->reminderTime(), QStringLiteral("08:15"));
        QCOMPARE(profile->autoLockMinutes(), 12);
        QVERIFY(profile->reduceMotion());
        QVERIFY(!profile->onlineContentEnabled());
        QVERIFY(profile->aiEnabled());
        QVERIFY(profile->torChatEnabled());
        QCOMPARE(profile->torSocksPort(), 9150);
        QCOMPARE(profile->torOnionPort(), 6697);
        QCOMPARE(profile->helplineCountryCode(), expectedCountry);

        // Export backup (asynchronous MainBridge path), verify exact JWE copy.
        QSignalSpy exportSpy(b, SIGNAL(exportFinished(bool,QString)));
        b->exportBackup(backupPath);
        QTRY_VERIFY_WITH_TIMEOUT(exportSpy.count() == 1, 10000);
        QVERIFY(exportSpy.first().at(0).toBool());
        QVERIFY(QFileInfo::exists(backupPath));
        QCOMPARE(readAll(backupPath), readAll(vaultPath));
        backupRawBeforePassChange = readAll(backupPath);

        // Mutate live vault after backup, then restore backup through MainBridge import + dialog field.
        b->journalBridge()->saveEntry(QStringLiteral("angry"), QStringLiteral("Post-backup mutation"));
        QTRY_COMPARE_WITH_TIMEOUT(b->moodRepository()->totalCount(), 5, 3000);
        QCOMPARE(b->journalBridge()->entries().size(), 5);
        b->requestBackupImport();
        QTRY_VERIFY_WITH_TIMEOUT(passphraseByPlaceholder(h.window, QStringLiteral("Vault passphrase")) != nullptr, 3000);
        PassphraseField* importPass = passphraseByPlaceholder(h.window, QStringLiteral("Vault passphrase"));
        QVERIFY(importPass);
        typeIntoPassphrase(h.window, importPass, kPass);
        QSignalSpy importSpy(b, SIGNAL(importFinished(bool,QString)));
        b->importBackup(backupPath, QString(), importPass, true);
        QTRY_VERIFY_WITH_TIMEOUT(importSpy.count() == 1, 15000);
        QVERIFY2(importSpy.first().at(0).toBool(), qPrintable(importSpy.first().at(1).toString()));
        QVERIFY(b->unlocked());
        QCOMPARE(b->moodRepository()->totalCount(), 4);
        QTRY_COMPARE_WITH_TIMEOUT(b->journalBridge()->entries().size(), 4, 3000);
        QVERIFY(b->homeBridge()->totalEntries() == 4);
        QVERIFY(b->journalBridge()->entries().first().toMap().value(QStringLiteral("moodKey")).toString() != QStringLiteral("angry"));
        // Did the profile UI refresh after import? It should reload from restored store.
        QCOMPARE(b->profileBridge()->displayName(), QStringLiteral("Journey Tester"));

        // Change passphrase through Profile UI fields; re-encrypts the vault.
        QVERIFY(goToPage(b, h.window, 8));
        profile->loadSettingsIntoUi();
        PassphraseField* curField = passphraseByPlaceholder(h.window, QStringLiteral("Current passphrase"));
        PassphraseField* newField = passphraseByPlaceholder(h.window, QStringLiteral("New passphrase (10+"));
        PassphraseField* confirmField = passphraseByPlaceholder(h.window, QStringLiteral("Confirm new passphrase"));
        QVERIFY(curField && newField && confirmField);
        typeIntoPassphrase(h.window, curField, kPass);
        typeIntoPassphrase(h.window, newField, kNewPass);
        typeIntoPassphrase(h.window, confirmField, kNewPass);
        QSignalSpy passSpy(profile, SIGNAL(passphraseChangeSucceeded()));
        profile->changePassphrase(curField, newField, confirmField);
        QTRY_VERIFY_WITH_TIMEOUT(passSpy.count() == 1
                                     || (!profile->changePassphraseBusy()
                                         && !profile->changePassphraseError().isEmpty()),
                                 30000);
        QVERIFY2(passSpy.count() == 1, qPrintable(profile->changePassphraseError()));
        QVERIFY(!profile->changePassphraseBusy());
        QVERIFY(profile->changePassphraseError().isEmpty());
        QVERIFY(readAll(vaultPath) != backupRawBeforePassChange);
        QVERIFY(readAll(vaultPath).contains("protected"));

        // Lock, old passphrase rejected, new passphrase accepted.
        QTest::keyClick(h.window, Qt::Key_L, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Unlock, 5000);
        fields = visiblePassphraseFields(h.window);
        QCOMPARE(fields.size(), 1);
        unlockViaField(b, h.window, fields.first(), kPass);
        QTRY_VERIFY_WITH_TIMEOUT(!b->unlockBridge()->busy() && !b->unlockBridge()->error().isEmpty(), 30000);
        QVERIFY(!b->unlocked());
        QTRY_VERIFY_WITH_TIMEOUT(!b->unlockBridge()->busy() && b->unlockBridge()->canUnlock(), 5000);
        fields = visiblePassphraseFields(h.window);
        QCOMPARE(fields.size(), 1);
        unlockViaField(b, h.window, fields.first(), kNewPass);
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Unlocked, 30000);
        QVERIFY(b->unlocked());
        QTRY_COMPARE_WITH_TIMEOUT(b->homeBridge()->totalEntries(), 4, 3000);
        QVERIFY(h.warnings.isEmpty());
        h.stop();
    }

    // ======================= SESSION 3: new process with new passphrase, then secure wipe =======================
    {
        Harness h;
        QString startError;
        QVERIFY2(h.start(&startError), qPrintable(startError));
        MainBridge* b = h.bridge;
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Welcome, 5000);
        b->openVaultFile(vaultPath);
        QCOMPARE(b->screen(), MainBridge::Unlock);
        auto fields = visiblePassphraseFields(h.window);
        QCOMPARE(fields.size(), 1);
        unlockViaField(b, h.window, fields.first(), kPass);
        QTRY_VERIFY_WITH_TIMEOUT(!b->unlockBridge()->busy() && !b->unlockBridge()->error().isEmpty(), 30000);
        QVERIFY(!b->unlocked());
        QTRY_VERIFY_WITH_TIMEOUT(!b->unlockBridge()->busy() && b->unlockBridge()->canUnlock(), 5000);
        fields = visiblePassphraseFields(h.window);
        QCOMPARE(fields.size(), 1);
        unlockViaField(b, h.window, fields.first(), kNewPass);
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Unlocked, 30000);
        QVERIFY(b->unlocked());
        QTRY_COMPARE_WITH_TIMEOUT(b->homeBridge()->totalEntries(), 4, 3000);
        QVERIFY(b->tasksBridge() != nullptr);
        QVERIFY(goToPage(b, h.window, 4));
        QTRY_COMPARE_WITH_TIMEOUT(b->tasksBridge()->tasks().size(), 3, 3000);
        QVERIFY(goToPage(b, h.window, 8));
        ProfileBridge* profile = b->profileBridge();
        profile->loadSettingsIntoUi();
        QTRY_COMPARE_WITH_TIMEOUT(profile->displayName(), QStringLiteral("Journey Tester"), 3000);

        // Wipe through Profile UI: open dialog, type passphrase + DELETE, confirm.
        clickItem(h.window, findAccessible(pageContent(h.window, 8), QStringLiteral("Delete this journal")));
        QTRY_VERIFY_WITH_TIMEOUT(passphraseByPlaceholder(h.window, QStringLiteral("Current password")) != nullptr, 3000);
        PassphraseField* wipePass = passphraseByPlaceholder(h.window, QStringLiteral("Current password"));
        QVERIFY(wipePass);
        typeIntoPassphrase(h.window, wipePass, kNewPass);
        QQuickItem* deleteWord = findAccessible(pageContent(h.window, 8),
                                               QStringLiteral("Type DELETE to confirm deleting this journal"));
        if (!deleteWord) {
            deleteWord = visibleItemMatching(h.window->contentItem(), [](QQuickItem* i) {
                return i->property("accessibleText").toString().contains(QStringLiteral("Type DELETE"));
            });
        }
        QVERIFY(deleteWord);
        ensureVisible(deleteWord);
        clickItem(h.window, deleteWord);
        typeText(h.window, QStringLiteral("DELETE"));
        QTRY_VERIFY_WITH_TIMEOUT(deleteWord->property("text").toString() == QStringLiteral("DELETE"), 2000);
        QQuickItem* wipeButton = visibleItemMatching(h.window->contentItem(), [](QQuickItem* i) {
            return i->property("pressed").isValid() && i->isEnabled()
                   && i->property("text").toString() == QStringLiteral("Delete this journal permanently");
        });
        QVERIFY(wipeButton);
        clickItem(h.window, wipeButton);
        QTRY_COMPARE_WITH_TIMEOUT(b->screen(), MainBridge::Welcome, 15000);
        QVERIFY(!b->unlocked());
        QVERIFY(!QFileInfo::exists(vaultPath));
        QVERIFY(QFileInfo::exists(backupPath)); // other backup files are intentionally preserved
        QVERIFY(h.warnings.isEmpty());
        h.stop();
    }
}

QTEST_MAIN(TestUserJourney)
#include "tst_user_journey.moc"
