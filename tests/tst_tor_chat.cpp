// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/ChatModeration.h"
#include "core/JweVault.h"
#include "core/SecureBuffer.h"
#include "core/VaultService.h"
#include "services/TorChatService.h"
#include "services/TorDaemonManager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHostAddress>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace moodboost;

class TestTorChat : public QObject {
    Q_OBJECT

private slots:
    void testChatModerationMethodDetailAndCategories();
    void testChatModerationLockPersistsAfterRestartAndJournalDeletion();
    void testOnionHostValidation()
    {
        QVERIFY(TorChatService::isValidOnionHost(QStringLiteral(MOODBOOST_TOR_CHAT_HOST)));
        QVERIFY(TorChatService::isValidOnionHost(
            QStringLiteral("dtlbunzs5b7s5sl775quwezleyeplxzicdoh3cnhm7feolxmkfd42nqd.onion")));
        QVERIFY(TorChatService::isValidOnionHost(
            QStringLiteral("chat.dtlbunzs5b7s5sl775quwezleyeplxzicdoh3cnhm7feolxmkfd42nqd.onion")));

        // Clearnet, IPs, short/v2 onions, and injection attempts MUST be rejected
        QVERIFY(!TorChatService::isValidOnionHost(QStringLiteral("irc.libera.chat")));
        QVERIFY(!TorChatService::isValidOnionHost(QStringLiteral("127.0.0.1")));
        QVERIFY(!TorChatService::isValidOnionHost(QStringLiteral("example.onion")));
        QVERIFY(!TorChatService::isValidOnionHost(QStringLiteral("")));
        QVERIFY(!TorChatService::isValidOnionHost(
            QStringLiteral("dtlbunzs5b7s5sl775quwezleyeplxzicdoh3cnhm7feolxmkfd42nqd.onion\r\nQUIT")));
    }

    void testAnonymousNicknameAndSanitization()
    {
        const QString nick1 = TorChatService::generateAnonymousNickname();
        const QString nick2 = TorChatService::generateAnonymousNickname();
        QVERIFY(nick1.size() >= 6);
        static const QRegularExpression validIrcNick(QStringLiteral("^[A-Za-z][A-Za-z0-9_-]{3,24}$"));
        QVERIFY(validIrcNick.match(nick1).hasMatch());
        QVERIFY(validIrcNick.match(nick2).hasMatch());

        const QString injected = QStringLiteral("Hello\r\nJOIN #evil\nPRIVMSG #evil :pwn");
        const QString clean = TorChatService::sanitizeOutgoingText(injected);
        QVERIFY(!clean.contains(QLatin1Char('\r')));
        QVERIFY(!clean.contains(QLatin1Char('\n')));
        QVERIFY(clean.startsWith(QStringLiteral("Hello")));
    }

    void testDisabledByDefaultAndRefusesClearnet()
    {
        TorChatService svc;
        QVERIFY(!svc.isEnabled());
        QCOMPARE(svc.state(), TorChatService::ConnectionState::Disconnected);
        QCOMPARE(TorChatService::fixedChannel(), QStringLiteral("#moodboost-community"));

        TorChatConfig cfg;
        svc.connectToGroupChat(cfg);
        QCOMPARE(svc.state(), TorChatService::ConnectionState::Error);

        svc.setEnabled(true);
        cfg.onionHost = QStringLiteral("irc.clearnet.example.org");
        svc.connectToGroupChat(cfg);
        QCOMPARE(svc.state(), TorChatService::ConnectionState::Error);
    }

    void testMockRelayAutoJoinChatAndPresence()
    {
        QTcpServer mockServer;
        QVERIFY(mockServer.listen(QHostAddress::LocalHost, 0));

        QStringList receivedFromClient;
        QTcpSocket* serverClient = nullptr;
        bool collisionSentOnce = false;

        QObject::connect(&mockServer, &QTcpServer::newConnection, &mockServer, [&]() {
            serverClient = mockServer.nextPendingConnection();
            QObject::connect(serverClient, &QTcpSocket::readyRead, serverClient, [&]() {
                while (serverClient->canReadLine()) {
                    const QString line = QString::fromUtf8(serverClient->readLine()).trimmed();
                    receivedFromClient.append(line);

                    if (line.startsWith(QLatin1String("NICK "))) {
                        const QString requestedNick = line.mid(5).trimmed();
                        if (!collisionSentOnce) {
                            collisionSentOnce = true;
                            serverClient->write(
                                QStringLiteral(":mock.onion 433 * %1 :Nickname is already in use\r\n")
                                    .arg(requestedNick)
                                    .toUtf8());
                        } else {
                            serverClient->write(
                                QStringLiteral(":mock.onion 001 %1 :Welcome to Tor Relay\r\n")
                                    .arg(requestedNick)
                                    .toUtf8());
                        }
                    } else if (line.startsWith(QLatin1String("JOIN "))) {
                        const QString chan = line.mid(5).trimmed();
                        const QString currentNick = receivedFromClient.filter(QStringLiteral("NICK ")).last().mid(5).trimmed();
                        serverClient->write(
                            QStringLiteral(":%1!mb@tor.onion JOIN %2\r\n").arg(currentNick, chan).toUtf8());
                        serverClient->write(
                            QStringLiteral(":mock.onion 353 %1 = %2 :%1 KindPine204 @QuietWren811\r\n")
                                .arg(currentNick, chan)
                                .toUtf8());
                        serverClient->write(
                            QStringLiteral(":mock.onion 366 %1 %2 :End of /NAMES list.\r\n")
                                .arg(currentNick, chan)
                                .toUtf8());
                        // Send a PING, a peer group message, a CTCP probe (must be ignored), and a DM (must be ignored)
                        serverClient->write("PING :tor-token-42\r\n");
                        serverClient->write(
                            QStringLiteral(":KindPine204!u@tor.onion PRIVMSG %1 :Hi everyone, hope your day is calm!\r\n")
                                .arg(chan)
                                .toUtf8());
                        serverClient->write(
                            QStringLiteral(":Scanner!u@tor.onion PRIVMSG %1 :\x01VERSION\x01\r\n")
                                .arg(chan)
                                .toUtf8());
                        serverClient->write(
                            QStringLiteral(":Spammer!u@tor.onion PRIVMSG %1 :Direct message should be ignored\r\n")
                                .arg(currentNick)
                                .toUtf8());
                    }
                }
            });
        });

        TorChatService svc;
        QVector<TorChatMessage> messages;
        QObject::connect(&svc, &TorChatService::messageReceived, &svc, [&](const TorChatMessage& m) {
            messages.append(m);
        });

        svc.connectLoopbackForTest(mockServer.serverPort(), QStringLiteral("TakenAlias101"));

        QTRY_COMPARE_WITH_TIMEOUT(svc.state(), TorChatService::ConnectionState::Joined, 4000);
        // Verified 433 collision rotated nickname automatically
        QVERIFY(svc.currentNickname() != QStringLiteral("TakenAlias101"));
        // Verified auto-JOIN of fixed group channel
        QVERIFY(receivedFromClient.contains(QStringLiteral("JOIN #moodboost-community")));
        // Verified PING -> PONG keepalive
        QTRY_VERIFY_WITH_TIMEOUT(receivedFromClient.contains(QStringLiteral("PONG :tor-token-42")), 3000);
        // Verified peer roster parsed & stripped @ mode prefix
        QTRY_VERIFY_WITH_TIMEOUT(svc.participants().contains(QStringLiteral("KindPine204")), 3000);
        QVERIFY(svc.participants().contains(QStringLiteral("QuietWren811")));
        QVERIFY(svc.participants().contains(svc.currentNickname()));

        // Verified peer group message received, and CTCP / DM ignored
        bool sawPeerMsg = false;
        bool sawIgnoredMsg = false;
        for (const auto& m : messages) {
            if (m.kind == TorChatMessage::Kind::Peer && m.sender == QStringLiteral("KindPine204")
                && m.content.contains(QStringLiteral("hope your day is calm"))) {
                sawPeerMsg = true;
            }
            if (m.content.contains(QStringLiteral("VERSION"))
                || m.content.contains(QStringLiteral("Direct message"))) {
                sawIgnoredMsg = true;
            }
        }
        QVERIFY(sawPeerMsg);
        QVERIFY(!sawIgnoredMsg);

        // Verified outgoing message delivery
        QVERIFY(svc.sendGroupMessage(QStringLiteral("Thank you, feeling steady today!")));
        QTRY_VERIFY_WITH_TIMEOUT(
            receivedFromClient.contains(QStringLiteral("PRIVMSG #moodboost-community :Thank you, feeling steady today!")),
            3000);

        // Verified clean disconnect clears RAM state
        svc.disconnectAndClear();
        QCOMPARE(svc.state(), TorChatService::ConnectionState::Disconnected);
        QVERIFY(svc.participants().isEmpty());
    }

    void testTorDaemonHelpersAndTorrc()
    {
        // 1. Dynamic latest-release metadata URL & JSON version parser (with injection guard)
        QCOMPARE(TorDaemonManager::latestReleaseMetadataUrl().scheme(), QStringLiteral("https"));
        QVERIFY(TorDaemonManager::latestReleaseMetadataUrl().host().endsWith(QStringLiteral("torproject.org")));
        QCOMPARE(TorDaemonManager::parseLatestVersionFromDownloadsJson(R"({"version":"16.5.2","tag":"tbb-16.5.2"})"),
                 QStringLiteral("16.5.2"));
        QVERIFY(TorDaemonManager::parseLatestVersionFromDownloadsJson(R"({"version":"../16.5.2"})").isEmpty());
        QVERIFY(TorDaemonManager::parseLatestVersionFromDownloadsJson(R"({"version":"16.5.2;rm"})").isEmpty());

        // 2. Official sha256sums-signed-build.txt parser & dynamic URL builder
        const QString sampleSha = QStringLiteral("a604c095282582fb7a466a47c945715f0ea148cbe8bbfe71a070970c702dbbd9");
        const QString targetName = QStringLiteral("tor-expert-bundle-%1-16.5.2.tar.gz")
                                       .arg(TorDaemonManager::platformArchiveSlug());
        const QString manifest = QStringLiteral(
            "bd258782e35f7f458f8aced1adc053e6e92e89bc735ba3be89d38a06121dc517  other-file.tar.gz\n"
            "%1  %2\n").arg(sampleSha, targetName);
        QCOMPARE(TorDaemonManager::parseSha256ForFilename(manifest, targetName), sampleSha);
        QVERIFY(TorDaemonManager::parseSha256ForFilename(manifest, QStringLiteral("missing.tar.gz")).isEmpty());

        const TorBundleSpec spec = TorDaemonManager::buildBundleSpecForVersion(QStringLiteral("16.5.2"), sampleSha);
        QCOMPARE(spec.version, QStringLiteral("16.5.2"));
        QCOMPARE(spec.filename, targetName);
        QCOMPARE(spec.downloadUrl.scheme(), QStringLiteral("https"));
        QVERIFY(spec.downloadUrl.toString().contains(QStringLiteral("/torbrowser/16.5.2/") + targetName));
        QCOMPARE(spec.expectedSha256Hex, sampleSha);

        // 2. Bootstrap percentage log parser
        QCOMPARE(TorDaemonManager::parseBootstrapPercent(
                     QStringLiteral("Dec 11 05:12:01.000 [notice] Bootstrapped 0% (starting): Starting")),
                 0);
        QCOMPARE(TorDaemonManager::parseBootstrapPercent(
                     QStringLiteral("Dec 11 05:12:04.000 [notice] Bootstrapped 85% (finishing): Finishing handshake")),
                 85);
        QCOMPARE(TorDaemonManager::parseBootstrapPercent(
                     QStringLiteral("Dec 11 05:12:07.000 [notice] Bootstrapped 100% (done): Done")),
                 100);
        QCOMPARE(TorDaemonManager::parseBootstrapPercent(QStringLiteral("Unrelated notice line")), -1);

        // 3. Client-only loopback torrc builder
        const QString torrc = TorDaemonManager::buildClientTorrc(
            QStringLiteral("127.0.0.1"), 9052, QStringLiteral("C:/tmp/tor_data"), QString(), QString());
        QVERIFY(torrc.contains(QStringLiteral("SocksPort 127.0.0.1:9052")));
        QVERIFY(torrc.contains(QStringLiteral("ClientOnly 1")));
        QVERIFY(torrc.contains(QStringLiteral("AvoidDiskWrites 1")));

        // 4. SHA-256 helper check ("abc" -> ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad)
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString testPath = tmp.filePath(QStringLiteral("sample.bin"));
        QFile f(testPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("abc");
        f.close();
        QCOMPARE(TorDaemonManager::computeFileSha256Hex(testPath),
                 QStringLiteral("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    }
};

void TestTorChat::testChatModerationMethodDetailAndCategories()
{
    // Method/instruction details are held back for support without a lock.
    const QStringList methodDetails = {
        QStringLiteral("How many pills does it take to overdose?"),
        QStringLiteral("how to kill myself"),
        QStringLiteral("kivabe atmahatya korbo"),
        QStringLiteral("how to tie a noose"),
        QStringLiteral("kivabe golay dori debo")
    };
    for (const QString& text : methodDetails) {
        QVERIFY2(ChatModerationPolicy::looksLikeMethodDetail(text), qPrintable(text));
    }

    // Distress or ordinary chat is not treated as method detail.
    const QStringList ordinary = {
        QStringLiteral("I feel hopeless and alone"),
        QStringLiteral("I am having a hard day"),
        QStringLiteral("ami aj onek kosto bodh korchi"),
        QStringLiteral("Can you help me with my homework?"),
        QStringLiteral("I had a rough day and feel sad.")
    };
    for (const QString& text : ordinary) {
        QVERIFY2(!ChatModerationPolicy::looksLikeMethodDetail(text), qPrintable(text));
    }

    QCOMPARE(ChatModerationPolicy::categoryKey(ModerationCategory::Abuse), QStringLiteral("abuse"));
    QCOMPARE(ChatModerationPolicy::categoryKey(ModerationCategory::Sexual), QStringLiteral("sexual"));
    QCOMPARE(ChatModerationPolicy::categoryKey(ModerationCategory::Threat), QStringLiteral("threat"));
    QCOMPARE(ChatModerationPolicy::categoryKey(ModerationCategory::Spam), QStringLiteral("spam"));
    QCOMPARE(ChatModerationPolicy::categoryFromKey(QStringLiteral("threat")), ModerationCategory::Threat);
    QVERIFY(ChatModerationPolicy::isValidLockCategoryKey(QStringLiteral("abuse")));
    QVERIFY(ChatModerationPolicy::isValidLockCategoryKey(QStringLiteral("harmful")));
    QVERIFY(!ChatModerationPolicy::isValidLockCategoryKey(QStringLiteral("self_harm")));
}

void TestTorChat::testChatModerationLockPersistsAfterRestartAndJournalDeletion()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ChatModerationLockStore::setStorageDirectoryForTesting(tmp.path());
    auto resetOverride = qScopeGuard([]() {
        ChatModerationLockStore::setStorageDirectoryForTesting(QString());
    });
    ChatModerationLockStore::clear();
    QVERIFY(ChatModerationLockStore::read().untilUtcMs == 0);

    const qint64 until = QDateTime::currentMSecsSinceEpoch()
                         + ChatModerationLockStore::kLockDurationMs;
    QVERIFY(!ChatModerationLockStore::write(until, QStringLiteral("self_harm")));
    QVERIFY(!ChatModerationLockStore::write(0, QStringLiteral("abuse")));
    QVERIFY(ChatModerationLockStore::write(until, QStringLiteral("abuse")));

    // Re-reading from disk simulates an app restart; only category and end time are stored.
    const ChatModerationLockInfo loaded = ChatModerationLockStore::read();
    QCOMPARE(loaded.untilUtcMs, until);
    QCOMPARE(loaded.categoryKey, QStringLiteral("abuse"));
    QFile lockFile(ChatModerationLockStore::storageFilePath());
    QVERIFY(lockFile.open(QIODevice::ReadOnly));
    const QByteArray lockBytes = lockFile.readAll();
    QVERIFY(!lockBytes.contains("message"));
    QVERIFY(!lockBytes.contains("You are an idiot"));
    lockFile.close();

    // Deleting a journal must not clear the device-level moderation lock.
    {
        moodboost::VaultService vault(tmp.path());
        QString pass = QStringLiteral("moderation-lock-pass-2026");
        moodboost::SecureByteBuffer secret = moodboost::secureFromQStringAndClear(pass);
        const moodboost::VaultResult created =
            vault.createVault(secret, QStringLiteral("Tester"),
                              moodboost::JweVault::kMinIterations);
        QVERIFY2(created.ok(), qPrintable(created.errorMessage));
        QVERIFY(vault.vaultExists());

        pass = QStringLiteral("moderation-lock-pass-2026");
        secret = moodboost::secureFromQStringAndClear(pass);
        const moodboost::VaultResult wiped = vault.secureWipe(secret, QStringLiteral("DELETE"));
        QVERIFY2(wiped.ok(), qPrintable(wiped.errorMessage));
        QVERIFY(!vault.vaultExists());
    }
    const ChatModerationLockInfo afterDelete = ChatModerationLockStore::read();
    QCOMPARE(afterDelete.untilUtcMs, until);
    QCOMPARE(afterDelete.categoryKey, QStringLiteral("abuse"));

    ChatModerationLockStore::clear();
    QVERIFY(ChatModerationLockStore::read().untilUtcMs == 0);
}

QTEST_MAIN(TestTorChat)
#include "tst_tor_chat.moc"
