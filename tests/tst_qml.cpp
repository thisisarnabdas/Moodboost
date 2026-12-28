// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtTest>

#include "repositories/SettingsRepository.h"
#include "ai/ChatModeration.h"
#include "ai/ModelManager.h"
#include "AiCompanion.h"
#include "core/JweVault.h"
#include "core/SecureBuffer.h"
#include "services/TorChatService.h"
#include "ui_qml/core/MainBridge.h"
#include "ui_qml/core/PassphraseField.h"
#include "ui_qml/core/Theme.h"
#include "ui_qml/social/ProfileBridge.h"
#include "ui_qml/social/TorChatBridge.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlError>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

using namespace moodboost::qml;

extern void qml_register_types_App_Companion();

namespace {

void typeIntoPassphrase(QWindow* window, PassphraseField* field, const QString& text)
{
    field->forceActiveFocus(Qt::OtherFocusReason);
    QTest::qWait(30);
    for (const QChar ch : text) {
        QTest::keyClick(window, ch.toLatin1());
    }
    QTest::qWait(30);
}

QList<PassphraseField*> visiblePassphraseFields(QObject* root)
{
    QList<PassphraseField*> fields;
    const auto all = root->findChildren<PassphraseField*>();
    for (PassphraseField* field : all) {
        if (field->isVisible()) {
            fields.append(field);
        }
    }
    return fields;
}

QQuickItem* findVisualItem(QQuickItem* root, const QString& objectName)
{
    if (!root) {
        return nullptr;
    }
    if (root->objectName() == objectName) {
        return root;
    }
    const auto children = root->childItems();
    for (QQuickItem* child : children) {
        if (QQuickItem* found = findVisualItem(child, objectName)) {
            return found;
        }
    }
    return nullptr;
}

QQuickItem* pageSlotFor(QQuickItem* pageHost, int page)
{
    if (!pageHost) {
        return nullptr;
    }
    const QString name = QStringLiteral("moodboostPageSlot%1").arg(page);
    const auto children = pageHost->childItems();
    for (QQuickItem* child : children) {
        if (child->objectName() == name) {
            return child;
        }
    }
    return nullptr;
}

} // namespace

class TestQml : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void testLoadsEveryQmlFile();
    void testChatModeratorRoundTrip();
    void testPassphraseFieldNeverExposesText();
    void testThemeMatchesAndroidPalette();
    void testEphemeralChatUiHasNoHistoryControls();
    void testRealVaultLifecycleAndPages();
};

void TestQml::initTestCase()
{
    ::qml_register_types_App_Companion();
}

void TestQml::testLoadsEveryQmlFile()
{
    QStringList files;
    QDirIterator it(QStringLiteral(":/qt/qml/Moodboost"),
                    QStringList{QStringLiteral("*.qml")},
                    QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        files.append(it.next());
    }
    files.sort();

    QVERIFY2(!files.isEmpty(), "No QML files found in :/qt/qml/Moodboost");
    qInfo().noquote() << QStringLiteral("Loading %1 QML files").arg(files.size());

    QQmlEngine engine;
    QStringList failures;
    for (const QString& file : files) {
        QQmlComponent component(&engine, QUrl(QStringLiteral("qrc") + file));
        if (component.isError()) {
            const QString message = QStringLiteral("%1:\n%2").arg(file, component.errorString());
            qWarning().noquote() << message;
            failures.append(message);
        }
    }
    QVERIFY2(failures.isEmpty(),
             qPrintable(QStringLiteral("QML load errors:\n%1").arg(failures.join(QStringLiteral("\n")))));
}

void TestQml::testChatModeratorRoundTrip()
{
    using namespace moodboost::chatguard;
    ChatModerator moderator;
    QTRY_VERIFY_WITH_TIMEOUT(moderator.isReady(), 3000);

    struct Done {
        quint64 requestId = 0;
        int action = -1;
        float score = 0.0f;
        int stageUsed = -1;
        QString reason;
    };
    QList<Done> done;
    QObject::connect(&moderator, &ChatModerator::moderationFinished, this,
                     [&done](quint64 id, int action, float score, int stage, const QString& reason,
                             qint64) {
                         done.append(Done{id, action, score, stage, reason});
                     });
    const quint64 harmful = moderator.moderate(QStringLiteral("You are an idiot, shut up."));
    const quint64 benign = moderator.moderate(QStringLiteral("Hello, how are you today?"));
    const quint64 nudge = moderator.moderate(QStringLiteral("spam spam spam spam"));
    const quint64 flood = moderator.moderate(QStringLiteral(
        "https://a.test https://b.test https://c.test https://d.test"));
    QTRY_VERIFY_WITH_TIMEOUT(done.size() == 4, 5000);

    auto find = [&done](quint64 id) -> Done {
        for (const Done& item : done) {
            if (item.requestId == id) {
                return item;
            }
        }
        return {};
    };
    const Done harmfulDone = find(harmful);
    QCOMPARE(harmfulDone.action, static_cast<int>(ModerationAction::Block));
    QCOMPARE(harmfulDone.stageUsed, 1);
    QCOMPARE(harmfulDone.reason, QStringLiteral("stage1"));
    QVERIFY(harmfulDone.score > 0.85F);

    const Done benignDone = find(benign);
    QCOMPARE(benignDone.action, static_cast<int>(ModerationAction::Allow));
    QCOMPARE(benignDone.stageUsed, 1);

    const Done nudgeDone = find(nudge);
    QCOMPARE(nudgeDone.action, static_cast<int>(ModerationAction::Nudge));
    QCOMPARE(nudgeDone.stageUsed, 0);
    QCOMPARE(nudgeDone.reason, QStringLiteral("spam"));

    const Done floodDone = find(flood);
    QCOMPARE(floodDone.action, static_cast<int>(ModerationAction::Block));
    QCOMPARE(floodDone.stageUsed, 0);
    QCOMPARE(floodDone.reason, QStringLiteral("contact_link"));
}

void TestQml::testPassphraseFieldNeverExposesText()
{
    const QMetaObject& meta = PassphraseField::staticMetaObject;
    QCOMPARE(meta.indexOfProperty("text"), -1);
    QVERIFY(meta.indexOfProperty("placeholder") >= 0);
    QVERIFY(meta.indexOfProperty("hasText") >= 0);
    QVERIFY(meta.indexOfProperty("strengthScore") >= 0);
}

void TestQml::testThemeMatchesAndroidPalette()
{
    Theme theme;
    theme.setMode(QStringLiteral("light"));
    QCOMPARE(theme.base().name(), QStringLiteral("#f7f4ef"));
    QCOMPARE(theme.mantle().name(), QStringLiteral("#ffffff"));
    QCOMPARE(theme.surface0().name(), QStringLiteral("#ffffff"));
    QCOMPARE(theme.surface1().name(), QStringLiteral("#e4ddd0"));
    QCOMPARE(theme.text().name(), QStringLiteral("#1d2521"));
    QCOMPARE(theme.subtext().name(), QStringLiteral("#6b756f"));
    QCOMPARE(theme.accent().name(), QStringLiteral("#0f766e"));
    QCOMPARE(theme.onAccent().name(), QStringLiteral("#ffffff"));
    QCOMPARE(theme.green().name(), QStringLiteral("#10b981"));
    QCOMPARE(theme.peach().name(), QStringLiteral("#d97706"));
    QCOMPARE(theme.red().name(), QStringLiteral("#dc2626"));
    QVERIFY(!theme.dark());

    theme.setMode(QStringLiteral("dark"));
    QCOMPARE(theme.base().name(), QStringLiteral("#101315"));
    QCOMPARE(theme.mantle().name(), QStringLiteral("#1b2026"));
    QCOMPARE(theme.surface0().name(), QStringLiteral("#1b2026"));
    QCOMPARE(theme.surface1().name(), QStringLiteral("#2a323b"));
    QCOMPARE(theme.text().name(), QStringLiteral("#efebe3"));
    QCOMPARE(theme.subtext().name(), QStringLiteral("#9aa5b1"));
    QCOMPARE(theme.accent().name(), QStringLiteral("#0f766e"));
    QCOMPARE(theme.onAccent().name(), QStringLiteral("#ffffff"));
    QCOMPARE(theme.green().name(), QStringLiteral("#10b981"));
    QCOMPARE(theme.peach().name(), QStringLiteral("#d97706"));
    QCOMPARE(theme.red().name(), QStringLiteral("#dc2626"));
    QVERIFY(theme.dark());

    theme.setTextScale(10);
    QCOMPARE(theme.textScale(), 85);
    theme.setTextScale(500);
    QCOMPARE(theme.textScale(), 150);
}

void TestQml::testEphemeralChatUiHasNoHistoryControls()
{
    QFile companionPage(QStringLiteral(":/qt/qml/Moodboost/social/CompanionPage.qml"));
    QVERIFY(companionPage.open(QIODevice::ReadOnly));
    const QString companionSource = QString::fromUtf8(companionPage.readAll());
    QVERIFY(companionSource.contains(QStringLiteral("newConversation()")));
    QVERIFY(companionSource.contains(QStringLiteral("Private chat")));
    QVERIFY(companionSource.contains(QStringLiteral("Conversations are cleared when you lock Moodboost"), Qt::CaseInsensitive));
    QVERIFY(!companionSource.contains(QStringLiteral("memory only"), Qt::CaseInsensitive));
    QVERIFY(!companionSource.contains(QStringLiteral("saveHistory")));
    QVERIFY(!companionSource.contains(QStringLiteral("renameConversation")));
    QVERIFY(!companionSource.contains(QStringLiteral("deleteConversation")));

    QFile profilePage(QStringLiteral(":/qt/qml/Moodboost/social/ProfilePage.qml"));
    QVERIFY(profilePage.open(QIODevice::ReadOnly));
    const QString profileSource = QString::fromUtf8(profilePage.readAll());
    QVERIFY(!profileSource.contains(QStringLiteral("Save chat history")));
    QVERIFY(!profileSource.contains(QStringLiteral("Clear AI chat history")));
    QVERIFY(profileSource.contains(QStringLiteral("cleared when you lock Moodboost"), Qt::CaseInsensitive));
    QVERIFY(profileSource.contains(QStringLiteral("Encrypted backup (.jwe)")));

    QFile vaultCardExcerpt(QStringLiteral(":/qt/qml/Moodboost/core/BackupExportDialog.qml"));
    QVERIFY(vaultCardExcerpt.open(QIODevice::ReadOnly));
    const QString exportSource = QString::fromUtf8(vaultCardExcerpt.readAll());
    QVERIFY(exportSource.contains(QStringLiteral("same passphrase as this vault")));
    QVERIFY(!exportSource.contains(QStringLiteral("PassphraseField")));
}

void TestQml::testRealVaultLifecycleAndPages()
{
    // Isolate all vault and settings data in a dedicated test directory.
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("MoodboostQmlTest"));
    QCoreApplication::setApplicationName(QStringLiteral("MoodboostQmlTest-%1")
                                             .arg(QCoreApplication::applicationPid()));
    const QString testDataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QVERIFY2(testDataDir.contains(QStringLiteral("MoodboostQmlTest"), Qt::CaseInsensitive),
             qPrintable(QStringLiteral("Unexpected test data path: %1").arg(testDataDir)));
    QDir(testDataDir).removeRecursively();
    QVERIFY(QDir().mkpath(testDataDir));

    QStringList warnings;
    auto cleanup = qScopeGuard([&testDataDir]() {
        QDir(testDataDir).removeRecursively();
    });

    {
        QQmlApplicationEngine engine;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError>& list) {
                             for (const QQmlError& error : list) {
                                 warnings.append(error.toString());
                             }
                         });
        auto& companion = moodboost::companion::AiCompanion::instance();
        QVERIFY(engine.setExternalSingletonInstance(QStringLiteral("App.Companion"),
                                                    QStringLiteral("AiCompanion"), &companion));
        engine.loadFromModule(QStringLiteral("Moodboost"), QStringLiteral("Main"));
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        QVERIFY(window);
        QTRY_VERIFY_WITH_TIMEOUT(window->isVisible(), 2000);
        QVERIFY(window->property("menuBar").value<QObject*>() == nullptr);

        MainBridge* bridge = engine.singletonInstance<MainBridge*>(QStringLiteral("Moodboost"),
                                                                    QStringLiteral("MainBridge"));
        QVERIFY(bridge);

        const QString shotDir = qEnvironmentVariable("MOODBOOST_SCREENSHOT_DIR");
        if (!shotDir.isEmpty()) {
            QDir().mkpath(shotDir);
        }
        auto saveShot = [&](const QString& name) {
            if (!shotDir.isEmpty() && window) {
                window->grabWindow().save(QDir(shotDir).filePath(name));
            }
        };

        // Splash verifies the encrypted database, then routes a fresh profile to Welcome.
        QTRY_COMPARE_WITH_TIMEOUT(bridge->screen(), MainBridge::Welcome, 5000);
        QTest::qWait(250);
        saveShot(QStringLiteral("01-welcome.png"));

        // Start a new journal at an explicit path and wait for the setup page.
        const QString vaultPath = QDir(testDataDir).filePath(QStringLiteral("qml-e2e.jwe"));
        bridge->createNewVaultAt(vaultPath);
        QCOMPARE(bridge->screen(), MainBridge::Setup);
        QTRY_COMPARE_WITH_TIMEOUT(visiblePassphraseFields(window).size(), 2, 2000);
        QTest::qWait(200);
        saveShot(QStringLiteral("02-setup.png"));
        auto setupFields = visiblePassphraseFields(window);
        QCOMPARE(setupFields.size(), 2);

        const QString passphrase = QStringLiteral("moodboost-test-2026");
        typeIntoPassphrase(window, setupFields.at(0), passphrase);
        typeIntoPassphrase(window, setupFields.at(1), passphrase);
        QCOMPARE(setupFields.at(0)->length(), passphrase.size());
        QCOMPARE(setupFields.at(1)->length(), passphrase.size());
        bridge->vaultSetupBridge()->validateFields(setupFields.at(0), setupFields.at(1));
        QVERIFY(bridge->vaultSetupBridge()->canCreate());

        bridge->vaultSetupBridge()->createVault(setupFields.at(0), setupFields.at(1),
                                                QStringLiteral("Tester"));
        QTRY_COMPARE_WITH_TIMEOUT(bridge->screen(), MainBridge::Unlocked, 30000);
        QVERIFY(bridge->unlocked());
        QVERIFY(bridge->windowTitle().contains(QStringLiteral("qml-e2e.jwe")));
        QVERIFY(bridge->settingsRepository());

        // Avoid external network requests while exercising every page.
        bridge->settingsRepository()->setOnlineContentEnabled(false);
        ProfileBridge* profile = bridge->profileBridge();
        QVERIFY(profile);

        // The moderation classifier is bundled and loads on its background thread.
        QTRY_VERIFY_WITH_TIMEOUT(bridge->chatModerator()->isReady(), 5000);
        QVERIFY(profile->moderationModelInstalled());
        QVERIFY(profile->downloadModerationModelConfirmationText().isEmpty());
        bridge->settingsRepository()->setTorChatEnabled(true);
        bridge->syncRuntimeSettings();
        QTRY_VERIFY_WITH_TIMEOUT(bridge->settingsRepository()->torChatEnabled(), 2000);
        QVERIFY(bridge->torChatAvailable());

        bridge->settingsRepository()->setAiEnabled(true);
        bridge->settingsRepository()->setTorChatEnabled(true);
        bridge->syncRuntimeSettings();
        QTRY_VERIFY_WITH_TIMEOUT(bridge->companionAvailable(), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(bridge->torChatAvailable(), 2000);

        // Companion download gate: only the prompt + single action appear before
        // the companion is downloaded; errors stay generic.
        {
            auto& companion = moodboost::companion::AiCompanion::instance();
            QCOMPARE(engine.singletonInstance<moodboost::companion::AiCompanion*>(
                         QStringLiteral("App.Companion"), QStringLiteral("AiCompanion")),
                     &companion);
            companion.setStateForTesting(moodboost::companion::AiCompanion::Status::NotDownloaded);
            bridge->navigateTo(6);
            QTest::qWait(250);
            QQuickItem* gatePrompt = findVisualItem(window->contentItem(),
                                                    QStringLiteral("companionGatePrompt"));
            QVERIFY(gatePrompt);
            QVERIFY(gatePrompt->isVisible());
            QCOMPARE(gatePrompt->property("text").toString(),
                     QStringLiteral("Download AI companion for chat (English only)"));
            QQuickItem* gateAction = findVisualItem(window->contentItem(),
                                                    QStringLiteral("companionGateAction"));
            QVERIFY(gateAction);
            QVERIFY(gateAction->isVisible());
            QCOMPARE(gateAction->property("text").toString(),
                     QStringLiteral("Download for chatting"));
            QQuickItem* gateProgress = findVisualItem(window->contentItem(),
                                                      QStringLiteral("companionGateProgress"));
            QVERIFY(gateProgress);
            QVERIFY(!gateProgress->isVisible());
            saveShot(QStringLiteral("06a-companion-gate-not-downloaded.png"));

            companion.setStateForTesting(moodboost::companion::AiCompanion::Status::Downloading);
            QTest::qWait(80);
            QVERIFY(!gatePrompt->isVisible());
            QVERIFY(gateProgress->isVisible());
            QCOMPARE(gateAction->property("text").toString(), QStringLiteral("Cancel"));
            saveShot(QStringLiteral("06b-companion-gate-downloading.png"));

            companion.setStateForTesting(moodboost::companion::AiCompanion::Status::Verifying);
            QTest::qWait(80);
            QVERIFY(!gatePrompt->isVisible());
            QVERIFY(gateProgress->isVisible());
            QVERIFY(gateProgress->property("indeterminate").toBool());
            QCOMPARE(gateAction->property("text").toString(), QStringLiteral("Cancel"));

            companion.setStateForTesting(moodboost::companion::AiCompanion::Status::Error,
                                         QStringLiteral("Download failed. Please try again."));
            QTest::qWait(80);
            QQuickItem* gateError = findVisualItem(window->contentItem(),
                                                   QStringLiteral("companionGateError"));
            QVERIFY(gateError);
            QVERIFY(gateError->isVisible());
            QCOMPARE(gateError->property("text").toString(),
                     QStringLiteral("Download failed. Please try again."));
            QVERIFY(gatePrompt->isVisible());
            QVERIFY(!gateProgress->isVisible());
            QCOMPARE(gateAction->property("text").toString(), QStringLiteral("Download for chatting"));
            saveShot(QStringLiteral("06c-companion-gate-error.png"));

            companion.setStateForTesting(moodboost::companion::AiCompanion::Status::Ready);
            QTRY_VERIFY_WITH_TIMEOUT(gatePrompt->isVisible() == false, 1500);
            QTest::qWait(150);
            saveShot(QStringLiteral("06d-companion-chat-ready.png"));
        }

        for (int page = 0; page <= 8; ++page) {
            bridge->navigateTo(page);
            QCOMPARE(bridge->currentPage(), page);
            QTest::qWait(350);
            saveShot(QStringLiteral("page-%1.png").arg(page, 2, 10, QLatin1Char('0')));
            QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
        }

        auto scrollProfile = [&](qreal fraction) {
            auto* host = window->findChild<QQuickItem*>(QStringLiteral("moodboostPageHost"));
            auto* slot = pageSlotFor(host, 8);
            auto* content = slot ? slot->property("item").value<QQuickItem*>() : nullptr;
            auto* pageScroll = findVisualItem(content, QStringLiteral("moodboostPageScroll"));
            auto* flick = pageScroll ? pageScroll->property("contentItem").value<QQuickItem*>() : nullptr;
            if (!flick) {
                return;
            }
            const qreal maxY = qMax<qreal>(0.0, flick->property("contentHeight").toReal() - flick->height());
            flick->setProperty("contentY", maxY * fraction);
            QTest::qWait(200);
        };

        if (!shotDir.isEmpty()) {
            // Settings in light and dark themes at 100% and 150%, with Extra Features off/on.
            profile->setAiEnabled(false);
            profile->setTorChatEnabled(false);
            QTest::qWait(500);
            bridge->selectThemeMode(QStringLiteral("light"));
            profile->loadSettingsIntoUi();
            bridge->navigateTo(8);
            QTest::qWait(350);
            scrollProfile(0.0);
            saveShot(QStringLiteral("16-light-profile-100.png"));

            moodboost::VaultUiPrefs prefs = bridge->vaultService()->readUiPrefs();
            prefs.theme = QStringLiteral("light");
            prefs.textScale = 150;
            bridge->vaultService()->updateUiPrefs(prefs);
            bridge->reloadUiPrefs();
            profile->loadSettingsIntoUi();
            QTest::qWait(350);
            scrollProfile(0.0);
            saveShot(QStringLiteral("17-light-profile-150.png"));
            scrollProfile(0.35);
            saveShot(QStringLiteral("17b-light-profile-150-mid.png"));
            scrollProfile(1.0);
            saveShot(QStringLiteral("17c-light-profile-150-bottom.png"));

            profile->setAiEnabled(true);
            profile->setTorChatEnabled(true);
            QTest::qWait(700);
            scrollProfile(0.55);
            saveShot(QStringLiteral("18-light-profile-features-150-mid.png"));
            scrollProfile(0.78);
            saveShot(QStringLiteral("18b-light-profile-features-150-tor.png"));
            scrollProfile(1.0);
            saveShot(QStringLiteral("18c-light-profile-features-150-bottom.png"));
            if (auto* shotHost = window->findChild<QQuickItem*>(QStringLiteral("moodboostPageHost"))) {
                if (auto* slot = pageSlotFor(shotHost, 8)) {
                    if (auto* profileRoot = findVisualItem(slot->property("item").value<QQuickItem*>(),
                                                           QStringLiteral("profilePage"))) {
                        profileRoot->setProperty("advancedExpanded", true);
                        QTest::qWait(250);
                        scrollProfile(0.85);
                        saveShot(QStringLiteral("18d-light-profile-features-150-advanced.png"));
                        profileRoot->setProperty("advancedExpanded", false);
                    }
                }
            }

            profile->setAiEnabled(false);
            profile->setTorChatEnabled(false);
            QTest::qWait(600);
            prefs = bridge->vaultService()->readUiPrefs();
            prefs.theme = QStringLiteral("dark");
            prefs.textScale = 100;
            bridge->vaultService()->updateUiPrefs(prefs);
            bridge->reloadUiPrefs();
            profile->loadSettingsIntoUi();
            QTest::qWait(350);
            scrollProfile(0.0);
            saveShot(QStringLiteral("19-dark-profile-100.png"));

            prefs.textScale = 150;
            bridge->vaultService()->updateUiPrefs(prefs);
            bridge->reloadUiPrefs();
            profile->loadSettingsIntoUi();
            QTest::qWait(350);
            scrollProfile(0.0);
            saveShot(QStringLiteral("20-dark-profile-150.png"));
            scrollProfile(0.35);
            saveShot(QStringLiteral("20b-dark-profile-150-mid.png"));
            scrollProfile(1.0);
            saveShot(QStringLiteral("20c-dark-profile-150-bottom.png"));

            profile->setAiEnabled(true);
            profile->setTorChatEnabled(true);
            QTest::qWait(700);
            scrollProfile(0.55);
            saveShot(QStringLiteral("21-dark-profile-features-150-mid.png"));
            scrollProfile(0.78);
            saveShot(QStringLiteral("21b-dark-profile-features-150-tor.png"));

            // Companion gate and chat at 150% text scale in dark theme.
            auto& shotCompanion = moodboost::companion::AiCompanion::instance();
            shotCompanion.setStateForTesting(moodboost::companion::AiCompanion::Status::Error,
                                             QStringLiteral("Download failed. Please try again."));
            bridge->navigateTo(6);
            QTest::qWait(350);
            saveShot(QStringLiteral("22-dark-companion-gate-150-error.png"));
            shotCompanion.setStateForTesting(moodboost::companion::AiCompanion::Status::Ready);
            QTest::qWait(250);
            saveShot(QStringLiteral("22b-dark-companion-chat-150.png"));

            profile->setAiEnabled(false);
            profile->setTorChatEnabled(false);
            QTest::qWait(600);
            prefs = bridge->vaultService()->readUiPrefs();
            prefs.theme = QStringLiteral("system");
            prefs.textScale = 100;
            bridge->vaultService()->updateUiPrefs(prefs);
            bridge->reloadUiPrefs();
            profile->loadSettingsIntoUi();
            bridge->navigateTo(0);
            QTest::qWait(350);
            saveShot(QStringLiteral("13-dark-home.png"));
        }
        // Auto-save and optional-feature checks.
        profile->setTextScale(120);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->vaultService()->readUiPrefs().textScale, 120, 2500);
        profile->setTextScale(100);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->vaultService()->readUiPrefs().textScale, 100, 2500);
        profile->setAiEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(bridge->settingsRepository()->aiEnabled(), 2500);
        QVERIFY(!bridge->modelManager()->isModelInstalled());
        profile->setAiEnabled(false);
        QTRY_VERIFY_WITH_TIMEOUT(!bridge->settingsRepository()->aiEnabled(), 2500);
        profile->setTorChatEnabled(false);
        QTRY_VERIFY_WITH_TIMEOUT(!bridge->settingsRepository()->torChatEnabled(), 2500);
        auto* pageHost = window->findChild<QQuickItem*>(QStringLiteral("moodboostPageHost"));
        QVERIFY(pageHost);
        QCOMPARE(pageHost->clip(), true);
        for (int i = 0; i < 9; ++i) {
            QVERIFY2(pageSlotFor(pageHost, i), qPrintable(QStringLiteral("Missing page slot %1").arg(i)));
        }

        // Reach Home and wait for any running transition.
        bridge->navigateTo(0);
        QTRY_VERIFY_WITH_TIMEOUT(!pageHost->property("switching").toBool(), 3000);
        QCOMPARE(pageHost->property("activePage").toInt(), 0);
        QCOMPARE(bridge->currentPage(), 0);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("visible").toBool(), true);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("enabled").toBool(), true);
        QVERIFY(qAbs(pageSlotFor(pageHost, 0)->y()) < 0.01);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("opacity").toDouble(), 1.0);

        // At the default window size the sidebar navigation fits without scrolling.
        QQuickItem* sidebarNav = findVisualItem(window->contentItem(),
                                                QStringLiteral("sidebarNavFlickable"));
        QVERIFY(sidebarNav);
        QVERIFY2(sidebarNav->property("contentHeight").toReal() <= sidebarNav->height(),
                 qPrintable(QStringLiteral("Sidebar navigation should fit without scrolling: contentHeight=%1 height=%2")
                                .arg(sidebarNav->property("contentHeight").toReal())
                                .arg(sidebarNav->height())));

        // Shrink the window temporarily so the Home page overflows and wheel scrolling can
        // be verified independently of the taller default window height.
        const qreal defaultWindowHeight = window->height();
        window->setHeight(680);
        QTRY_COMPARE_WITH_TIMEOUT(window->height(), 680, 2000);
        QTest::qWait(120);

        // PageScroll exposes a real content height and wheel scrolling works.
        QQuickItem* homeContent = pageSlotFor(pageHost, 0)->property("item").value<QQuickItem*>();
        QVERIFY(homeContent);
        QQuickItem* homeScroll = findVisualItem(homeContent, QStringLiteral("moodboostPageScroll"));
        QVERIFY(homeScroll);
        QQuickItem* homeFlickable = homeScroll->property("contentItem").value<QQuickItem*>();
        QVERIFY(homeFlickable);
        QVERIFY2(homeScroll->property("contentHeight").toReal() > homeScroll->height(),
                 qPrintable(QStringLiteral("Home page should scroll: contentHeight=%1 height=%2")
                                .arg(homeScroll->property("contentHeight").toReal())
                                .arg(homeScroll->height())));
        QQuickItem* homeNote = findVisualItem(homeContent, QStringLiteral("moodboostQuickNote"));
        QVERIFY(homeNote);
        const QString draft = QStringLiteral("Saved draft text");
        homeNote->setProperty("text", draft);
        bridge->setDraft(QStringLiteral("home_quick_note"), draft);
        QCOMPARE(homeNote->property("text").toString(), draft);

        const qreal scrollStart = homeFlickable->property("contentY").toReal();
        const QPointF wheelPos = homeScroll->mapToScene(QPointF(homeScroll->width() / 2.0, 40.0));
        QTest::wheelEvent(window, wheelPos, QPoint(0, -120));
        QTRY_VERIFY_WITH_TIMEOUT(homeFlickable->property("contentY").toReal() > scrollStart + 1.0, 2000);
        QTest::qWait(400);
        const qreal savedScrollY = homeFlickable->property("contentY").toReal();

        // Clicking the current tab does nothing: no animation, no reload.
        const QString directionBeforeSame = pageHost->property("lastDirection").toString();
        bridge->navigateTo(0);
        QTest::qWait(40);
        QVERIFY(!pageHost->property("switching").toBool());
        QCOMPARE(pageHost->property("lastDirection").toString(), directionBeforeSame);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("item").value<QQuickItem*>(), homeContent);

        // Moving DOWN: old page slides up and out, new page enters from the bottom.
        bridge->navigateTo(1);
        QVERIFY(pageHost->property("switching").toBool());
        QCOMPARE(pageHost->property("lastDirection").toString(), QStringLiteral("down"));
        // Slide/fade animators run on the render thread, so the GUI-side y
        // property is not updated mid-animation. Verify both pages participate
        // until the transition finishes.
        QTest::qWait(80);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("visible").toBool(), true);
        QCOMPARE(pageSlotFor(pageHost, 1)->property("visible").toBool(), true);
        QTRY_VERIFY_WITH_TIMEOUT(!pageHost->property("switching").toBool(), 2000);
        QCOMPARE(pageHost->property("activePage").toInt(), 1);
        QCOMPARE(pageSlotFor(pageHost, 1)->property("visible").toBool(), true);
        QVERIFY(qAbs(pageSlotFor(pageHost, 1)->y()) < 0.01);
        QCOMPARE(pageSlotFor(pageHost, 1)->property("opacity").toDouble(), 1.0);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("visible").toBool(), false);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("enabled").toBool(), false);

        // Moving UP: old page slides down and out, new page enters from the top.
        bridge->navigateTo(0);
        QVERIFY(pageHost->property("switching").toBool());
        QCOMPARE(pageHost->property("lastDirection").toString(), QStringLiteral("up"));
        QTest::qWait(80);
        QCOMPARE(pageSlotFor(pageHost, 1)->property("visible").toBool(), true);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("visible").toBool(), true);
        QTRY_VERIFY_WITH_TIMEOUT(!pageHost->property("switching").toBool(), 2000);
        QCOMPARE(pageHost->property("activePage").toInt(), 0);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("visible").toBool(), true);
        QCOMPARE(pageSlotFor(pageHost, 0)->property("enabled").toBool(), true);
        QVERIFY(qAbs(pageSlotFor(pageHost, 0)->y()) < 0.01);
        QCOMPARE(pageSlotFor(pageHost, 1)->property("visible").toBool(), false);

        // The Home page was kept alive: same object, scroll position and draft text.
        QCOMPARE(pageSlotFor(pageHost, 0)->property("item").value<QQuickItem*>(), homeContent);
        QCOMPARE(findVisualItem(homeContent, QStringLiteral("moodboostPageScroll")), homeScroll);
        // Virtualized sections may re-polish delegate heights after being
        // hidden/shown, so assert the page stayed scrolled rather than
        // requiring the exact pixel offset.
        QVERIFY(homeFlickable->property("contentY").toReal() > 1.0);
        QCOMPARE(homeNote->property("text").toString(), draft);

        window->setHeight(defaultWindowHeight);
        QTRY_COMPARE_WITH_TIMEOUT(window->height(), defaultWindowHeight, 2000);
        QTest::qWait(120);

        // Rapid clicks must settle cleanly on the last requested page without overlap.
        const int rapidPages[] = {1, 2, 5, 8, 3, 6, 4, 2, 0};
        for (int page : rapidPages) {
            bridge->navigateTo(page);
            QTest::qWait(15);
        }
        QTRY_VERIFY_WITH_TIMEOUT(!pageHost->property("switching").toBool(), 3000);
        QCOMPARE(pageHost->property("activePage").toInt(), 0);
        QCOMPARE(bridge->currentPage(), 0);
        QCOMPARE(pageHost->property("lastDirection").toString(), QStringLiteral("up"));
        int visibleSlots = 0;
        for (int i = 0; i < 9; ++i) {
            QQuickItem* slot = pageSlotFor(pageHost, i);
            if (slot->property("visible").toBool()) {
                ++visibleSlots;
                QCOMPARE(i, 0);
                QCOMPARE(slot->property("enabled").toBool(), true);
                QVERIFY(qAbs(slot->y()) < 0.01);
                QCOMPARE(slot->property("opacity").toDouble(), 1.0);
            } else {
                QCOMPARE(slot->property("enabled").toBool(), false);
            }
        }
        QCOMPARE(visibleSlots, 1);
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
        // Locking mid-transition must stop the animation and destroy every page cleanly.
        bridge->navigateTo(1);
        QTest::qWait(60);
        QVERIFY(pageHost->property("switching").toBool());

        QPointer<QQuickItem> oldHomeContent(homeContent);
        const quintptr oldHomeAddress = reinterpret_cast<quintptr>(homeContent);

        // Locking via Ctrl+L destroys all pages and returns to Unlock.
        QTest::keyClick(window, Qt::Key_L, Qt::ControlModifier);
        QCOMPARE(bridge->screen(), MainBridge::Unlock);
        QVERIFY(!bridge->unlocked());
        QCOMPARE(bridge->currentPage(), 0);
        QTRY_VERIFY_WITH_TIMEOUT(oldHomeContent.isNull(), 2000);
        QCOMPARE(pageHost->property("activePage").toInt(), -1);
        QCOMPARE(pageHost->property("switching").toBool(), false);
        for (int i = 0; i < 9; ++i) {
            QQuickItem* slot = pageSlotFor(pageHost, i);
            QVERIFY(slot->property("item").value<QObject*>() == nullptr);
            QCOMPARE(slot->property("visible").toBool(), false);
        }
        QTRY_COMPARE_WITH_TIMEOUT(visiblePassphraseFields(window).size(), 1, 2000);
        QTest::qWait(250);
        saveShot(QStringLiteral("12-unlock.png"));

        // Navigation/edit shortcuts must be disabled while locked; F1 still works.
        {
            const QList<int> disabledKeys = {
                Qt::Key_1, Qt::Key_2, Qt::Key_3, Qt::Key_4, Qt::Key_5,
                Qt::Key_6, Qt::Key_7, Qt::Key_8, Qt::Key_9,
                Qt::Key_Comma, Qt::Key_N, Qt::Key_B, Qt::Key_G, Qt::Key_L
            };
            for (int key : disabledKeys) {
                QTest::keyClick(window, static_cast<Qt::Key>(key), Qt::ControlModifier);
                QTest::qWait(25);
                QCOMPARE(bridge->screen(), MainBridge::Unlock);
                QVERIFY(!bridge->unlocked());
            }
            auto* supportDialog = window->findChild<QObject*>(QStringLiteral("supportDialog"));
            QVERIFY(supportDialog);
            QTest::keyClick(window, Qt::Key_F1);
            QTRY_VERIFY_WITH_TIMEOUT(supportDialog->property("opened").toBool(), 1500);
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY_WITH_TIMEOUT(!supportDialog->property("opened").toBool(), 1500);
        }

        // A wrong passphrase reports an error without exposing the field content.
        {
            auto unlockFields = visiblePassphraseFields(window);
            QCOMPARE(unlockFields.size(), 1);
            typeIntoPassphrase(window, unlockFields.first(), QStringLiteral("wrong-passphrase-1"));
            bridge->unlockBridge()->submit(unlockFields.first());
            QTRY_VERIFY_WITH_TIMEOUT(!bridge->unlockBridge()->busy()
                                         && !bridge->unlockBridge()->error().isEmpty(),
                                     30000);
            QVERIFY(!bridge->unlocked());
        }

        // The correct passphrase unlocks the same vault again.
        QTRY_VERIFY_WITH_TIMEOUT(!bridge->unlockBridge()->busy()
                                     && bridge->unlockBridge()->canUnlock(),
                                 5000);
        {
            auto unlockFields = visiblePassphraseFields(window);
            QCOMPARE(unlockFields.size(), 1);
            typeIntoPassphrase(window, unlockFields.first(), passphrase);
            bridge->unlockBridge()->submit(unlockFields.first());
            QTRY_COMPARE_WITH_TIMEOUT(bridge->screen(), MainBridge::Unlocked, 30000);
            QVERIFY(bridge->unlocked());
            QTRY_VERIFY_WITH_TIMEOUT(pageHost->property("activePage").toInt() == 0
                                         && !pageHost->property("switching").toBool(),
                                     3000);
            auto* freshHome = pageSlotFor(pageHost, 0)->property("item").value<QQuickItem*>();
            QVERIFY(freshHome);
            QVERIFY(reinterpret_cast<quintptr>(freshHome) != oldHomeAddress);
            for (int i = 1; i < 9; ++i) {
                QVERIFY(pageSlotFor(pageHost, i)->property("item").value<QObject*>() == nullptr);
            }
            auto* restoredNote = findVisualItem(freshHome, QStringLiteral("moodboostQuickNote"));
            QVERIFY(restoredNote);
            QCOMPARE(restoredNote->property("text").toString(), draft);
        }

        // Sidebar bottom controls: Need help now? above Lock.
        auto* sidebarHelp = findVisualItem(window->contentItem(), QStringLiteral("sidebarHelpButton"));
        auto* sidebarLock = findVisualItem(window->contentItem(), QStringLiteral("sidebarLockButton"));
        QVERIFY(sidebarHelp);
        QVERIFY(sidebarLock);
        QVERIFY(sidebarHelp->isVisible());
        QVERIFY(sidebarLock->isVisible());
        QVERIFY(sidebarHelp->mapToScene(QPointF(0, 0)).y()
                < sidebarLock->mapToScene(QPointF(0, 0)).y());

        // Unlocked shortcuts keep working without the menu bar.
        QTest::keyClick(window, Qt::Key_2, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 1, 1500);
        QTest::keyClick(window, Qt::Key_3, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 2, 1500);
        QTest::keyClick(window, Qt::Key_4, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 3, 1500);
        QTest::keyClick(window, Qt::Key_5, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 4, 1500);
        QTest::keyClick(window, Qt::Key_9, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 8, 1500);
        QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 8, 1500);
        QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 1, 1500);
        QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 5, 1500);
        QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 5, 1500);
        QTest::keyClick(window, Qt::Key_1, Qt::ControlModifier);
        QTRY_COMPARE_WITH_TIMEOUT(bridge->currentPage(), 0, 1500);
        QTRY_VERIFY_WITH_TIMEOUT(!pageHost->property("switching").toBool(), 2000);

        // Turning on group chat asks for confirmation and does not connect immediately.
        {
            bridge->navigateTo(8);
            QTRY_VERIFY_WITH_TIMEOUT(!pageHost->property("switching").toBool(), 2000);
            QQuickItem* settingsContent = pageSlotFor(pageHost, 8)->property("item").value<QQuickItem*>();
            QVERIFY(settingsContent);
            QQuickItem* torSwitch = findVisualItem(settingsContent, QStringLiteral("torChatEnableCheck"));
            QVERIFY(torSwitch);
            auto* settingsScroll = findVisualItem(settingsContent, QStringLiteral("moodboostPageScroll"));
            QVERIFY(settingsScroll);
            auto* settingsFlick = settingsScroll->property("contentItem").value<QQuickItem*>();
            QVERIFY(settingsFlick);
            const QPointF torCenterInFlick = torSwitch->mapToItem(
                settingsFlick, QPointF(torSwitch->width() / 2.0, torSwitch->height() / 2.0));
            const qreal maxScroll = qMax<qreal>(0.0, settingsFlick->property("contentHeight").toReal()
                                                        - settingsFlick->height());
            settingsFlick->setProperty("contentY",
                                       qBound<qreal>(0.0, torCenterInFlick.y() - settingsFlick->height() / 2.0,
                                                     maxScroll));
            QTest::qWait(150);
            const QPointF torClick = torSwitch->mapToScene(QPointF(torSwitch->width() / 2.0,
                                                                   torSwitch->height() / 2.0));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, torClick.toPoint());
            QTest::qWait(250);
            QVERIFY(torSwitch->property("checked").toBool());
            QVERIFY(!profile->torChatEnabled());
            QVERIFY(!bridge->torChatService()->isJoined());
            QQuickItem* consentBody = findVisualItem(window->contentItem(), QStringLiteral("torConsentBodyText"));
            QVERIFY(consentBody);
            const QString consentText = consentBody->property("text").toString();
            QVERIFY2(consentText.contains(QStringLiteral("isn't centrally moderated")),
                     qPrintable(consentText));
            QVERIFY2(consentText.contains(QStringLiteral("some messages may get through")),
                     qPrintable(consentText));
            QVERIFY2(consentText.contains(QStringLiteral("7 days")), qPrintable(consentText));
            QTest::keyClick(window, Qt::Key_Escape);
            QTest::qWait(250);
            QVERIFY(!torSwitch->property("checked").toBool());
            QVERIFY(!profile->torChatEnabled());
            bridge->navigateTo(0);
            QTRY_VERIFY_WITH_TIMEOUT(!pageHost->property("switching").toBool(), 2000);
        }

        // Local Mute/Block, the persistent 7-day moderation lock and its UI.
        {
            TorChatBridge* tor = bridge->torChatBridge();
            QVERIFY(tor);

            tor->muteSender(QStringLiteral("QuietWren811"));
            QVERIFY(tor->isSenderMuted(QStringLiteral("quietwren811")));
            QVERIFY(bridge->settingsRepository()->getString(QStringLiteral("tor_chat_muted_senders"))
                        .contains(QStringLiteral("QuietWren811")));
            tor->unmuteSender(QStringLiteral("QuietWren811"));
            QVERIFY(!tor->isSenderMuted(QStringLiteral("QuietWren811")));

            tor->blockSender(QStringLiteral("KindPine204"));
            QVERIFY(tor->isSenderBlocked(QStringLiteral("kindpine204")));
            QVERIFY(bridge->settingsRepository()->getString(QStringLiteral("tor_chat_blocked_senders"))
                        .contains(QStringLiteral("KindPine204")));
            tor->unblockSender(QStringLiteral("KindPine204"));
            QVERIFY(!tor->isSenderBlocked(QStringLiteral("KindPine204")));

            bridge->settingsRepository()->setTorChatEnabled(true);
            bridge->syncRuntimeSettings();
            QTRY_VERIFY_WITH_TIMEOUT(bridge->torChatAvailable(), 2000);

            const qint64 lockUntil = QDateTime::currentMSecsSinceEpoch()
                                     + 3LL * 24 * 60 * 60 * 1000;
            QVERIFY(moodboost::ChatModerationLockStore::write(lockUntil, QStringLiteral("abuse")));
            tor->onModelStateChanged();
            QVERIFY(tor->chatLocked());
            QCOMPARE(tor->chatLockedCategory(), QStringLiteral("abuse"));
            QCOMPARE(tor->chatLockedUntilMs(), lockUntil);
            QVERIFY(!tor->chatLockedUntilText().isEmpty());

            bridge->navigateTo(7);
            QTRY_VERIFY_WITH_TIMEOUT(!pageHost->property("switching").toBool(), 2000);
            QQuickItem* torContent = pageSlotFor(pageHost, 7)->property("item").value<QQuickItem*>();
            QVERIFY(torContent);
            QQuickItem* lockedCard = findVisualItem(torContent, QStringLiteral("torChatLockedCard"));
            QVERIFY(lockedCard);
            QVERIFY(lockedCard->isVisible());
            QQuickItem* lockedText = findVisualItem(torContent, QStringLiteral("torChatLockedText"));
            QVERIFY(lockedText);
            const QString lockedMessage = lockedText->property("text").toString();
            QVERIFY2(lockedMessage.contains(QStringLiteral("locked until")), qPrintable(lockedMessage));
            QVERIFY2(lockedMessage.contains(QStringLiteral("abuse or harassment")), qPrintable(lockedMessage));

            tor->toggleConnection();
            QVERIFY(!bridge->torChatService()->isJoined());

            moodboost::ChatModerationLockStore::clear();
            tor->onModelStateChanged();
            QVERIFY(!tor->chatLocked());
            bridge->navigateTo(0);
            QTRY_VERIFY_WITH_TIMEOUT(!pageHost->property("switching").toBool(), 2000);
        }

        // No report option is offered for group chat.
        {
            QFile torQml(QStringLiteral(":/qt/qml/Moodboost/social/TorChatPage.qml"));
            QVERIFY(torQml.open(QIODevice::ReadOnly));
            const QString source = QString::fromUtf8(torQml.readAll());
            QVERIFY(!source.contains(QStringLiteral("Report"), Qt::CaseInsensitive));
            QVERIFY(source.contains(QStringLiteral("Need help now?")));
            QVERIFY(source.contains(QStringLiteral("Never share personal details.")));
        }

        // Open shared dialogs against the real bridges before shutdown.
        bridge->openSupportDialog();
        QTest::qWait(150);
        bridge->showMessage(QStringLiteral("Moodboost"), QStringLiteral("Test message"));
        QTest::qWait(150);
        bridge->requestBackupExport();
        QTest::qWait(150);
        saveShot(QStringLiteral("11-dialogs.png"));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));

        // Deleting the only journal still keeps an active moderation lock, then routes to first launch.
        {
            const qint64 lockUntil = QDateTime::currentMSecsSinceEpoch()
                                     + 7LL * 24 * 60 * 60 * 1000;
            QVERIFY(moodboost::ChatModerationLockStore::write(lockUntil, QStringLiteral("spam")));
            QString passCopy = passphrase;
            moodboost::SecureByteBuffer secret = moodboost::secureFromQStringAndClear(passCopy);
            const moodboost::VaultResult wipeRes =
                bridge->vaultService()->secureWipe(secret, QStringLiteral("DELETE"));
            QVERIFY2(wipeRes.ok(), qPrintable(wipeRes.errorMessage));
            bridge->showAfterJournalDeletion();
            QCOMPARE(bridge->screen(), MainBridge::Welcome);
            QVERIFY(!bridge->unlocked());
            const moodboost::ChatModerationLockInfo afterDelete = moodboost::ChatModerationLockStore::read();
            QCOMPARE(afterDelete.untilUtcMs, lockUntil);
            QCOMPARE(afterDelete.categoryKey, QStringLiteral("spam"));
        }

        // After deletion, another existing journal routes to its unlock screen.
        {
            const QString secondPath = QDir(testDataDir).filePath(QStringLiteral("second-journal.jwe"));
            {
                moodboost::VaultService second(testDataDir);
                second.setVaultFilePath(secondPath);
                QString secondPass = QStringLiteral("second-journal-pass-2026");
                moodboost::SecureByteBuffer secondSecret =
                    moodboost::secureFromQStringAndClear(secondPass);
                const moodboost::VaultResult createRes =
                    second.createVault(secondSecret, QStringLiteral("Second"),
                                       moodboost::JweVault::kMinIterations);
                QVERIFY2(createRes.ok(), qPrintable(createRes.errorMessage));
                second.lockVault();
            }
            bridge->vaultService()->recordRecentVault(secondPath);
            bridge->showAfterJournalDeletion();
            QCOMPARE(bridge->screen(), MainBridge::Unlock);
            QCOMPARE(QDir::cleanPath(bridge->vaultService()->vaultFilePath()),
                     QDir::cleanPath(secondPath));
            QVERIFY(!bridge->unlocked());
        }

        window->requestActivate();
        QTest::qWait(800);
        QTest::keyClick(window, Qt::Key_Q, Qt::ControlModifier);
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 3000);
    }
}

QTEST_MAIN(TestQml)
#include "tst_qml.moc"


