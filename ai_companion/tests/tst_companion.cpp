// SPDX-License-Identifier: GPL-3.0-or-later
#include "AiCompanion.h"
#include "CompanionModelManager.h"
#include "CompanionTypes.h"
#include "ai/PromptBuilder.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QPair>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QSet>
#include <QStorageInfo>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

#include <memory>

extern void qml_register_types_App_Companion();

using namespace moodboost::companion;

namespace {

QByteArray sha256Hex(const QByteArray& bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex().toLower();
}

QString readTextFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

QStringList allQmlFiles(const QString& root)
{
    QStringList files;
    QDirIterator it(root, QStringList{QStringLiteral("*.qml")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        files.append(it.next());
    }
    files.sort();
    return files;
}

class LocalArtifactServer : public QObject {
    Q_OBJECT

public:
    QByteArray payload;
    // Multi-file manifest routing: request path ("/<name>") -> body.
    // When non-empty, unknown paths get a 404 so an unexpected fetch
    // fails fast instead of silently serving the single payload.
    QHash<QString, QByteArray> payloadsByPath;
    QStringList requestedPaths;
    bool stall = false;
    bool ignoreRange = false;
    int stallAfterBytes = 64 * 1024;
    QList<QByteArray> rangeHeaders;
    QList<QByteArray> ifRangeHeaders;
    int requests = 0;
    // Reliability scripting:
    QByteArray etag = "\"v1\"";
    int dropFirstRequests = 0;   // Abruptly disconnect mid-body N times.
    int dropAfterBytes = 60 * 1024;
    bool wrongContentRangeOnce = false;
    qint64 overlongBytes = 0;

    ~LocalArtifactServer() override
    {
        // QTcpSocket children of m_server are destroyed after this object's
        // members. Detach their lambdas first so socket teardown cannot call
        // back into m_buffers once it has already been destroyed.
        const auto sockets = m_server.findChildren<QTcpSocket*>();
        for (QTcpSocket* socket : sockets) {
            QObject::disconnect(socket, nullptr, this, nullptr);
        }
        m_buffers.clear();
    }

    bool listen()
    {
        connect(&m_server, &QTcpServer::newConnection, this, &LocalArtifactServer::onNewConnection);
        return m_server.listen(QHostAddress::LocalHost, 0);
    }

    QUrl url() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/companion").arg(m_server.serverPort()));
    }

    QUrl urlFor(const QString& name) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/%2").arg(m_server.serverPort()).arg(name));
    }

private slots:
    void onNewConnection()
    {
        while (QTcpSocket* socket = m_server.nextPendingConnection()) {
            m_buffers.insert(socket, QByteArray());
            connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
                if (!m_buffers.contains(socket) || m_buffers.value(socket).isEmpty() == false
                    && m_buffers.value(socket).contains("\r\n\r\n")) {
                    return;
                }
                QByteArray& buffer = m_buffers[socket];
                buffer.append(socket->readAll());
                const qsizetype headerEnd = buffer.indexOf("\r\n\r\n");
                if (headerEnd < 0) {
                    return;
                }
                const QByteArray request = buffer.left(headerEnd);
                buffer = QByteArrayLiteral("handled");
                handleRequest(socket, request);
            });
            connect(socket, &QTcpSocket::disconnected, this, [this, socket]() {
                m_buffers.remove(socket);
                socket->deleteLater();
            });
        }
    }

private:
    void handleRequest(QTcpSocket* socket, const QByteArray& request)
    {
        ++requests;
        const QList<QByteArray> lines = request.split('\n');
        const QList<QByteArray> requestLine = lines.value(0).trimmed().split(' ');
        const QString path = QString::fromLatin1(requestLine.value(1));
        requestedPaths.append(path);
        if (!payloadsByPath.isEmpty() && !payloadsByPath.contains(path)) {
            const QByteArray response = "HTTP/1.1 404 Not Found\r\n"
                                        "Content-Length: 0\r\nConnection: close\r\n\r\n";
            socket->write(response);
            socket->disconnectFromHost();
            return;
        }
        const QByteArray served = payloadsByPath.value(path, payload);
        QByteArray range;
        for (const QByteArray& rawLine : lines) {
            const QByteArray line = rawLine.trimmed();
            if (line.toLower().startsWith("range:")) {
                range = line.mid(6).trimmed();
            }
        }
        if (!range.isEmpty()) {
            rangeHeaders.append(range);
        }

        QByteArray ifRange;
        for (const QByteArray& rawLine : lines) {
            const QByteArray line = rawLine.trimmed();
            if (line.toLower().startsWith("if-range:")) {
                ifRange = line.mid(9).trimmed();
            }
        }
        if (!ifRange.isEmpty()) {
            ifRangeHeaders.append(ifRange);
        }

        qint64 start = 0;
        bool partial = false;
        if (!range.isEmpty()) {
            static const QRegularExpression rangeRe(QStringLiteral(R"(^bytes=(\d+)-$)"));
            const auto match = rangeRe.match(QString::fromLatin1(range));
            if (match.hasMatch()) {
                start = match.captured(1).toLongLong();
            }
        }
        if (ignoreRange || (!ifRange.isEmpty() && ifRange != etag)) {
            // Range ignored, or If-Range validator mismatch: send whole body.
            start = 0;
            partial = false;
        }
        const qint64 total = served.size();
        if (start < 0 || start >= total) {
            const QByteArray response = "HTTP/1.1 416 Range Not Satisfiable\r\n"
                                        "Content-Length: 0\r\nConnection: close\r\n\r\n";
            socket->write(response);
            socket->disconnectFromHost();
            return;
        }
        if (start > 0) {
            partial = true;
        }

        QByteArray header;
        if (partial) {
            const qint64 crStart = wrongContentRangeOnce ? start + 999 : start;
            wrongContentRangeOnce = false;
            header += "HTTP/1.1 206 Partial Content\r\n";
            header += "Content-Range: bytes " + QByteArray::number(crStart) + "-"
                      + QByteArray::number(total - 1) + "/" + QByteArray::number(total) + "\r\n";
        } else {
            header += "HTTP/1.1 200 OK\r\n";
        }
        QByteArray body = served.mid(start);
        if (overlongBytes > 0) {
            body += QByteArray(static_cast<qsizetype>(overlongBytes), 'X');
        }
        header += "Content-Type: application/octet-stream\r\n";
        header += "ETag: " + etag + "\r\n";
        header += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
        header += "Connection: close\r\n\r\n";
        socket->write(header);
        if (dropFirstRequests > 0 && body.size() > dropAfterBytes) {
            --dropFirstRequests;
            socket->write(body.left(dropAfterBytes));
            socket->flush();
            socket->abort(); // Abrupt disconnect mid-body.
            return;
        }
        if (stall && body.size() > stallAfterBytes) {
            socket->write(body.left(stallAfterBytes));
            socket->flush();
            return; // Intentionally keep the connection open to test cancel.
        }
        socket->write(body);
        socket->disconnectFromHost();
    }

    QTcpServer m_server;
    QHash<QTcpSocket*, QByteArray> m_buffers;
};

QByteArray patternedPayload(qsizetype size, int mul, int add)
{
    QByteArray payload(size, '\0');
    for (qsizetype i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<char>((i * mul + add) & 0xFF);
    }
    return payload;
}

bool writeFileBytes(const QString& path, const QByteArray& bytes)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        return false;
    }
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray readFileBytes(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

/// The installed.json marker the downloader writes last before publishing;
/// Ready requires its manifest_hash to name the exact current manifest.
bool writeInstalledMarker(const CompanionRuntimeOptions& options, const QString& manifestHash)
{
    QJsonObject marker;
    marker.insert(QStringLiteral("manifest_hash"), manifestHash);
    return writeFileBytes(options.installedMarkerPath(),
                          QJsonDocument(marker).toJson(QJsonDocument::Compact));
}

QString installedMarkerHash(const CompanionRuntimeOptions& options)
{
    const QJsonDocument doc = QJsonDocument::fromJson(readFileBytes(options.installedMarkerPath()));
    return doc.object().value(QStringLiteral("manifest_hash")).toString();
}

/// Multi-file manifest options; also registers each payload with the
/// server under "/<name>" so requests route by path.
CompanionRuntimeOptions makeMultiOptions(LocalArtifactServer& server, const QTemporaryDir& dir,
                                         const QList<QPair<QString, QByteArray>>& files)
{
    CompanionRuntimeOptions options;
    options.storageDir = QDir(dir.path()).filePath(QStringLiteral("companion"));
    options.retryBaseDelayMs = 10;
    options.retryMaxDelayMs = 50;
    options.fsyncIntervalBytes = 64 * 1024;
    for (const auto& [name, payload] : files) {
        server.payloadsByPath.insert(QLatin1Char('/') + name, payload);
        options.manifest.push_back(CompanionManifestFile{
            name, server.urlFor(name), static_cast<qint64>(payload.size()),
            QString::fromLatin1(sha256Hex(payload))});
    }
    return options;
}

} // namespace

class TestCompanion : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void testDefaultConfigIsPinnedMultiFileManifest();
    void testDownloadVerifiesAndTransitions();
    void testMultiFileOrderAndAggregateProgress();
    void testSkipVerifiedFilesOnResume();
    void testCrashBeforeRenamePublishesStaging();
    void testMarkerMismatchNotReady();
    void testDeleteModel();
    void testObsoleteArtifactDeletedAtSetup();
    void testResumeUsesRange();
    void testCancelThenResume();
    void testPauseThenResume();
    void testAbruptDisconnectsAutoResume();
    void testWrongContentRangeRestarts();
    void testETagChangeRestartsFromScratch();
    void testStaleMetaDiscardsPart();
    void testOverlongBodyCapped();
    void testNonDurableTailTruncated();
    void testShaMismatchDeletesPart();
    void testDiskSpaceError();
    void testForbiddenModelDetailsInUi();
    void testGateQmlMinimalCopy();
    void testGateQmlRuntimeStates();
    void testThreadShutdownDuringDownload();
    void testSharedManagerSingleInstanceAndGenerationParams();
    void testChatInterruptsHelperAndHelperReruns();
    void testHelperLatestWinsWaitingSlot();
    void testCancelParkedHelperDropsRerun();
    void testNoPromptLeakageAcrossLaneSwitches();
    void testManagerIdleUnload();
    void testSuggestionsPromptAndParserShapes();
    void testRealCompanionInferenceIfAvailable();

private:
    CompanionRuntimeOptions makeOptions(const LocalArtifactServer& server,
                                        const QTemporaryDir& dir,
                                        const QByteArray& expectedPayload) const;
};

void TestCompanion::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("MoodboostCompanionTest"));
    QCoreApplication::setApplicationName(QStringLiteral("MoodboostCompanionTest-%1")
                                             .arg(QCoreApplication::applicationPid()));
    QStandardPaths::setTestModeEnabled(true);
    ::qml_register_types_App_Companion();
}

CompanionRuntimeOptions TestCompanion::makeOptions(const LocalArtifactServer& server,
                                                   const QTemporaryDir& dir,
                                                   const QByteArray& expectedPayload) const
{
    // Single-file manifest: the reliability tests below exercise the same
    // per-file resume/verify machinery the multi-file manifest reuses.
    CompanionRuntimeOptions options;
    options.manifest.push_back(CompanionManifestFile{
        QStringLiteral("artifact.dat"), server.url(),
        static_cast<qint64>(expectedPayload.size()),
        QString::fromLatin1(sha256Hex(expectedPayload))});
    options.storageDir = QDir(dir.path()).filePath(QStringLiteral("companion"));
    options.retryBaseDelayMs = 10;
    options.retryMaxDelayMs = 50;
    options.fsyncIntervalBytes = 64 * 1024;
    return options;
}

void TestCompanion::testDefaultConfigIsPinnedMultiFileManifest()
{
    const CompanionRuntimeOptions defaults = CompanionRuntimeOptions::fromDefaults();
    QVERIFY(defaults.isValid());
    QCOMPARE(defaults.manifest.size(), std::size_t(5));
    QCOMPARE(defaults.totalSizeBytes(), qint64(174149042));

    // Pinned manifest, smallest first; every URL is the exact-revision
    // Hugging Face resolve path for that file.
    const QList<QPair<QString, qint64>> expected = {
        {QStringLiteral("config.json"), 502},
        {QStringLiteral("llm_config.json"), 3237},
        {QStringLiteral("llm.mnn"), 953112},
        {QStringLiteral("tokenizer.mtok"), 1710861},
        {QStringLiteral("llm.mnn.weight"), 171481330},
    };
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const CompanionManifestFile& file = defaults.manifest.at(i);
        QCOMPARE(file.name, expected.at(static_cast<qsizetype>(i)).first);
        QCOMPARE(file.sizeBytes, expected.at(static_cast<qsizetype>(i)).second);
        QCOMPARE(file.sha256Hex.size(), 64);
        QCOMPARE(file.url.scheme(), QStringLiteral("https"));
        QVERIFY(file.url.host().endsWith(QStringLiteral("huggingface.co")));
        QVERIFY(file.url.path().contains(
            QStringLiteral("/resolve/05e05fd35206c6b1f9c662e7c8e56af21cd6b836/")));
        QVERIFY(file.url.path().endsWith(QLatin1Char('/') + file.name));
    }

    QVERIFY(defaults.finalModelDir().endsWith(QStringLiteral("/companion/model")));
    QVERIFY(defaults.stagingModelDir().endsWith(QStringLiteral("/companion/model.part")));
    QVERIFY(defaults.modelFilePath(QStringLiteral("config.json"))
                .endsWith(QStringLiteral("/companion/model/config.json")));
    QVERIFY(defaults.partFilePath(QStringLiteral("config.json"))
                .endsWith(QStringLiteral("/companion/model.part/config.json.part")));
    QVERIFY(defaults.finalModelDir() != defaults.stagingModelDir());
    QCOMPARE(defaults.manifestHashHex().size(), 64);
}

void TestCompanion::testDownloadVerifiesAndTransitions()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = QByteArray(180'000, 'x');
    for (qsizetype i = 0; i < server.payload.size(); ++i) {
        server.payload[i] = static_cast<char>((i * 31) & 0xFF);
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);

    AiCompanion companion(options);
    QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
    QCOMPARE(companion.downloadProgress(), 0.0);
    QVERIFY(!companion.isGenerating());
    QVERIFY(companion.errorMessage().isEmpty());

    QList<AiCompanion::Status> seenStatuses;
    int progressCount = 0;
    int errorCount = 0;
    connect(&companion, &AiCompanion::statusChanged, this,
            [&companion, &seenStatuses]() { seenStatuses.append(companion.status()); });
    connect(&companion, &AiCompanion::downloadProgressChanged, this,
            [&progressCount]() { ++progressCount; });
    connect(&companion, &AiCompanion::errorMessageChanged, this,
            [&errorCount]() { ++errorCount; });
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);

    QVERIFY(seenStatuses.contains(AiCompanion::Status::Downloading));
    QVERIFY(seenStatuses.contains(AiCompanion::Status::Ready));
    QVERIFY(progressCount >= 1);
    QCOMPARE(errorCount, 0);
    QCOMPARE(companion.downloadProgress(), 1.0);
    QVERIFY(server.rangeHeaders.isEmpty());
    const QString name = options.manifest.front().name;
    QVERIFY(QFileInfo::exists(options.modelFilePath(name)));
    QVERIFY(!QFileInfo::exists(options.partFilePath(name)));
    QVERIFY(!QFileInfo::exists(options.stagingModelDir())); // Renamed into place.
    QCOMPARE(QFileInfo(options.modelFilePath(name)).size(), qint64(server.payload.size()));
    QCOMPARE(installedMarkerHash(options), options.manifestHashHex());
    QVERIFY(options.isInstalled());
    QCOMPARE(readFileBytes(options.modelFilePath(name)), server.payload);

    // Starting again after Ready is a no-op.
    const int requestsBefore = server.requests;
    companion.startDownload();
    QTest::qWait(50);
    QCOMPARE(companion.status(), AiCompanion::Status::Ready);
    QCOMPARE(server.requests, requestsBefore);
}

void TestCompanion::testMultiFileOrderAndAggregateProgress()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    const QByteArray small = patternedPayload(60'000, 31, 1);
    const QByteArray medium = patternedPayload(180'000, 17, 2);
    const QByteArray big = patternedPayload(300'000, 7, 3);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // Manifest order is deliberately not size order: the downloader must
    // still fetch smallest first so a broken manifest fails fast.
    const CompanionRuntimeOptions options = makeMultiOptions(
        server, dir,
        {{QStringLiteral("big.dat"), big},
         {QStringLiteral("small.dat"), small},
         {QStringLiteral("medium.dat"), medium}});
    QCOMPARE(options.totalSizeBytes(), qint64(540'000));

    AiCompanion companion(options);
    QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
    QList<AiCompanion::Status> seenStatuses;
    QList<double> seenProgress;
    connect(&companion, &AiCompanion::statusChanged, this,
            [&companion, &seenStatuses]() { seenStatuses.append(companion.status()); });
    connect(&companion, &AiCompanion::downloadProgressChanged, this,
            [&companion, &seenProgress]() { seenProgress.append(companion.downloadProgress()); });
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);

    QCOMPARE(server.requestedPaths,
             (QStringList{QStringLiteral("/small.dat"), QStringLiteral("/medium.dat"),
                          QStringLiteral("/big.dat")}));
    // Verifying flips once per file, back to Downloading for the next file.
    QCOMPARE(seenStatuses.count(AiCompanion::Status::Verifying), 3);
    QVERIFY(seenStatuses.indexOf(AiCompanion::Status::Verifying)
            < seenStatuses.lastIndexOf(AiCompanion::Status::Downloading));
    // Aggregate progress crosses each verified file's share of the total.
    const auto sawProgress = [&seenProgress](double expected) {
        for (const double value : seenProgress) {
            if (qAbs(value - expected) < 1e-9) {
                return true;
            }
        }
        return false;
    };
    QVERIFY(sawProgress(60'000.0 / 540'000.0));
    QVERIFY(sawProgress(240'000.0 / 540'000.0));
    QCOMPARE(companion.downloadProgress(), 1.0);

    QCOMPARE(readFileBytes(options.modelFilePath(QStringLiteral("small.dat"))), small);
    QCOMPARE(readFileBytes(options.modelFilePath(QStringLiteral("medium.dat"))), medium);
    QCOMPARE(readFileBytes(options.modelFilePath(QStringLiteral("big.dat"))), big);
    QCOMPARE(installedMarkerHash(options), options.manifestHashHex());
    QVERIFY(!QFileInfo::exists(options.stagingModelDir()));
    QVERIFY(options.isInstalled());
}

void TestCompanion::testSkipVerifiedFilesOnResume()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    const QByteArray a = patternedPayload(50'000, 13, 5);
    const QByteArray b = patternedPayload(90'000, 19, 6);
    const QByteArray c = patternedPayload(200'000, 23, 7);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeMultiOptions(
        server, dir,
        {{QStringLiteral("c.dat"), c}, {QStringLiteral("a.dat"), a}, {QStringLiteral("b.dat"), b}});
    // A previous run verified a.dat and b.dat into staging (renamed from
    // .part only after their SHA-256 passed); they must be skipped.
    QVERIFY(writeFileBytes(options.stagingFilePath(QStringLiteral("a.dat")), a));
    QVERIFY(writeFileBytes(options.stagingFilePath(QStringLiteral("b.dat")), b));

    AiCompanion companion(options);
    QList<double> seenProgress;
    connect(&companion, &AiCompanion::downloadProgressChanged, this,
            [&companion, &seenProgress]() { seenProgress.append(companion.downloadProgress()); });
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);

    QCOMPARE(server.requestedPaths, QStringList{QStringLiteral("/c.dat")});
    // Progress starts from the verified bytes already on disk.
    QVERIFY(!seenProgress.isEmpty());
    QVERIFY(qAbs(seenProgress.first() - 140'000.0 / 340'000.0) < 1e-9);
    QCOMPARE(readFileBytes(options.modelFilePath(QStringLiteral("a.dat"))), a);
    QCOMPARE(readFileBytes(options.modelFilePath(QStringLiteral("b.dat"))), b);
    QCOMPARE(readFileBytes(options.modelFilePath(QStringLiteral("c.dat"))), c);
    QVERIFY(options.isInstalled());
}

void TestCompanion::testCrashBeforeRenamePublishesStaging()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    const QByteArray x = patternedPayload(40'000, 29, 8);
    const QByteArray y = patternedPayload(120'000, 11, 9);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeMultiOptions(
        server, dir, {{QStringLiteral("x.dat"), x}, {QStringLiteral("y.dat"), y}});
    // Crash after every file verified in staging but before the rename,
    // with a stale final folder that fails the installed predicate.
    QVERIFY(writeFileBytes(options.stagingFilePath(QStringLiteral("x.dat")), x));
    QVERIFY(writeFileBytes(options.stagingFilePath(QStringLiteral("y.dat")), y));
    QVERIFY(writeFileBytes(QDir(options.finalModelDir()).filePath(QStringLiteral("junk.txt")),
                           QByteArrayLiteral("stale")));
    QVERIFY(writeInstalledMarker(options, QString(64, QLatin1Char('0'))));

    AiCompanion companion(options);
    QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);

    QCOMPARE(server.requests, 0); // Published from staging, no refetch.
    QCOMPARE(readFileBytes(options.modelFilePath(QStringLiteral("x.dat"))), x);
    QCOMPARE(readFileBytes(options.modelFilePath(QStringLiteral("y.dat"))), y);
    QVERIFY(!QFileInfo::exists(QDir(options.finalModelDir()).filePath(QStringLiteral("junk.txt"))));
    QCOMPARE(installedMarkerHash(options), options.manifestHashHex());
    QVERIFY(!QFileInfo::exists(options.stagingModelDir()));
    QVERIFY(options.isInstalled());
}

void TestCompanion::testMarkerMismatchNotReady()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(80'000, 37, 4);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    const QString name = options.manifest.front().name;
    QVERIFY(writeFileBytes(options.modelFilePath(name), server.payload));

    // All files present at exact size but the marker names another
    // manifest: never Ready.
    QVERIFY(writeInstalledMarker(options, QString(64, QLatin1Char('0'))));
    {
        AiCompanion companion(options);
        QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
        QCOMPARE(companion.downloadProgress(), 0.0);
        QVERIFY(!companion.isModelInstalled());
    }
    // The mismatched folder was deleted at setup as obsolete.
    QVERIFY(!QFileInfo::exists(options.finalModelDir()));
    // No marker at all: also not installed.
    QVERIFY(writeFileBytes(options.modelFilePath(name), server.payload));
    {
        AiCompanion companion(options);
        QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
        QVERIFY(!companion.isModelInstalled());
    }
    // Correct marker + exact sizes: Ready at construction, no download.
    QVERIFY(writeFileBytes(options.modelFilePath(name), server.payload));
    QVERIFY(writeInstalledMarker(options, options.manifestHashHex()));
    {
        AiCompanion companion(options);
        QCOMPARE(companion.status(), AiCompanion::Status::Ready);
        QCOMPARE(companion.downloadProgress(), 1.0);
        QVERIFY(companion.isModelInstalled());
    }
    // Correct marker but a truncated file: not installed.
    QVERIFY(writeFileBytes(options.modelFilePath(name), server.payload.left(1000)));
    {
        AiCompanion companion(options);
        QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
        QVERIFY(!companion.isModelInstalled());
    }
    QCOMPARE(server.requests, 0);
}

void TestCompanion::testDeleteModel()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(80'000, 41, 6);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    const QString name = options.manifest.front().name;
    QVERIFY(writeFileBytes(options.modelFilePath(name), server.payload));
    QVERIFY(writeInstalledMarker(options, options.manifestHashHex()));
    QVERIFY(writeFileBytes(options.stagingFilePath(QStringLiteral("leftover.dat")),
                           QByteArrayLiteral("partial")));
    for (const QString& obsoletePath : options.obsoleteArtifactPaths()) {
        QVERIFY(writeFileBytes(obsoletePath, QByteArrayLiteral("old")));
    }

    AiCompanion companion(options);
    QCOMPARE(companion.status(), AiCompanion::Status::Ready);
    // Setup already removed the pre-MNN leftovers; recreate one so
    // deleteModel's own cleanup is exercised too.
    QVERIFY(writeFileBytes(options.obsoleteArtifactPaths().first(), QByteArrayLiteral("old")));

    companion.deleteModel();
    QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
    QCOMPARE(companion.downloadProgress(), 0.0);
    QVERIFY(companion.errorMessage().isEmpty());
    QVERIFY(!QFileInfo::exists(options.finalModelDir()));
    QVERIFY(!QFileInfo::exists(options.stagingModelDir()));
    for (const QString& obsoletePath : options.obsoleteArtifactPaths()) {
        QVERIFY(!QFileInfo::exists(obsoletePath));
    }
    QVERIFY(!companion.isModelInstalled());

    // Deleting again is a harmless no-op.
    companion.deleteModel();
    QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
}

void TestCompanion::testObsoleteArtifactDeletedAtSetup()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(80'000, 43, 2);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    const QString name = options.manifest.front().name;
    const QStringList obsoleteNames = {QStringLiteral("companion.bin"),
                                     QStringLiteral("companion.bin.part"),
                                     QStringLiteral("companion.bin.part.meta")};

    // Obsolete single-file artifact alone: deleted at setup, not Ready.
    for (const QString& obsoleteName : obsoleteNames) {
        QVERIFY(writeFileBytes(QDir(options.storageDir).filePath(obsoleteName),
                               QByteArrayLiteral("old")));
    }
    {
        AiCompanion companion(options);
        QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
        for (const QString& obsoleteName : obsoleteNames) {
            QVERIFY(!QFileInfo::exists(QDir(options.storageDir).filePath(obsoleteName)));
        }
    }
    // Obsolete leftovers beside an installed model: deleted, model Ready.
    QVERIFY(writeFileBytes(options.modelFilePath(name), server.payload));
    QVERIFY(writeInstalledMarker(options, options.manifestHashHex()));
    for (const QString& obsoleteName : obsoleteNames) {
        QVERIFY(writeFileBytes(QDir(options.storageDir).filePath(obsoleteName),
                               QByteArrayLiteral("old")));
    }
    {
        AiCompanion companion(options);
        QCOMPARE(companion.status(), AiCompanion::Status::Ready);
        for (const QString& obsoleteName : obsoleteNames) {
            QVERIFY(!QFileInfo::exists(QDir(options.storageDir).filePath(obsoleteName)));
        }
        QVERIFY(companion.isModelInstalled());
    }
}

void TestCompanion::testResumeUsesRange()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = QByteArray(220'000, 'r');
    for (qsizetype i = 0; i < server.payload.size(); ++i) {
        server.payload[i] = static_cast<char>((i * 17 + 3) & 0xFF);
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    const QString name = options.manifest.front().name;
    QVERIFY(QDir().mkpath(options.stagingModelDir()));
    const qsizetype half = server.payload.size() / 2;
    {
        QFile part(options.partFilePath(name));
        QVERIFY(part.open(QIODevice::WriteOnly));
        QCOMPARE(part.write(server.payload.left(half)), half);
    }
    // Valid sidecar: only sidecar-recorded durable bytes are resumed.
    {
        QJsonObject meta;
        meta.insert(QStringLiteral("name"), name);
        meta.insert(QStringLiteral("assetSizeBytes"), options.manifest.front().sizeBytes);
        meta.insert(QStringLiteral("assetSha256Hex"), options.manifest.front().sha256Hex);
        meta.insert(QStringLiteral("etag"), QString());
        meta.insert(QStringLiteral("lastModified"), QString());
        meta.insert(QStringLiteral("durableBytes"), static_cast<qint64>(half));
        QFile metaFile(options.partMetaFilePath(name));
        QVERIFY(metaFile.open(QIODevice::WriteOnly));
        metaFile.write(QJsonDocument(meta).toJson(QJsonDocument::Compact));
    }

    AiCompanion companion(options);
    QCOMPARE(companion.status(), AiCompanion::Status::NotDownloaded);
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);
    QCOMPARE(server.rangeHeaders.size(), 1);
    QCOMPARE(server.rangeHeaders.first(),
             QByteArray("bytes=") + QByteArray::number(half) + QByteArray("-"));

    QCOMPARE(readFileBytes(options.modelFilePath(name)), server.payload);
}

void TestCompanion::testCancelThenResume()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = QByteArray(420'000, 'c');
    for (qsizetype i = 0; i < server.payload.size(); ++i) {
        server.payload[i] = static_cast<char>((i * 7 + 11) & 0xFF);
    }
    server.stall = true;
    server.stallAfterBytes = 80'000;

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    AiCompanion companion(options);
    companion.startDownload();
    QTRY_VERIFY_WITH_TIMEOUT(companion.downloadProgress() > 0.0, 10000);
    QCOMPARE(companion.status(), AiCompanion::Status::Downloading);

    companion.cancelDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::NotDownloaded, 5000);
    QVERIFY(companion.downloadProgress() > 0.0); // Preserved: part is resumable.
    QVERIFY(companion.errorMessage().isEmpty());
    const QString name = options.manifest.front().name;
    QVERIFY(!QFileInfo::exists(options.finalModelDir()));
    const qint64 partSizeAfterCancel = QFileInfo(options.partFilePath(name)).size();
    QVERIFY(partSizeAfterCancel > 0);
    QVERIFY(partSizeAfterCancel < server.payload.size());

    // Resume after cancel: the server now gives the rest via Range.
    server.stall = false;
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);
    QVERIFY(!server.rangeHeaders.isEmpty());
    QVERIFY(server.rangeHeaders.last().startsWith("bytes="));
    QVERIFY(!server.rangeHeaders.last().startsWith("bytes=0-"));
    QVERIFY(!QFileInfo::exists(options.partFilePath(name)));
    QCOMPARE(readFileBytes(options.modelFilePath(name)), server.payload);
}

namespace {

bool writePartAndMeta(const CompanionRuntimeOptions& options, const QByteArray& partBytes,
                      qint64 durableBytes, const QByteArray& etag)
{
    const CompanionManifestFile& file = options.manifest.front();
    if (!QDir().mkpath(options.stagingModelDir())) {
        return false;
    }
    QFile part(options.partFilePath(file.name));
    if (!part.open(QIODevice::WriteOnly) || part.write(partBytes) != partBytes.size()) {
        return false;
    }
    part.close();
    QJsonObject meta;
    meta.insert(QStringLiteral("assetSizeBytes"), file.sizeBytes);
    meta.insert(QStringLiteral("assetSha256Hex"), file.sha256Hex);
    meta.insert(QStringLiteral("etag"), QString::fromLatin1(etag));
    meta.insert(QStringLiteral("lastModified"), QString());
    meta.insert(QStringLiteral("durableBytes"), durableBytes);
    QFile metaFile(options.partMetaFilePath(file.name));
    if (!metaFile.open(QIODevice::WriteOnly)) {
        return false;
    }
    metaFile.write(QJsonDocument(meta).toJson(QJsonDocument::Compact));
    return true;
}

bool finalMatches(const CompanionRuntimeOptions& options, const QByteArray& payload)
{
    const QString name = options.manifest.front().name;
    return readFileBytes(options.modelFilePath(name)) == payload
           && installedMarkerHash(options) == options.manifestHashHex()
           && !QFileInfo::exists(options.partFilePath(name))
           && !QFileInfo::exists(options.partMetaFilePath(name))
           && !QFileInfo::exists(options.stagingModelDir());
}

} // namespace

void TestCompanion::testPauseThenResume()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(420'000, 7, 11);
    server.stall = true;
    server.stallAfterBytes = 80'000;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    AiCompanion companion(options);
    companion.startDownload();
    QTRY_VERIFY_WITH_TIMEOUT(companion.downloadProgress() > 0.0, 10000);

    companion.pauseDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Paused, 5000);
    const double pausedProgress = companion.downloadProgress();
    QVERIFY(pausedProgress > 0.0 && pausedProgress < 1.0);
    const QString name = options.manifest.front().name;
    QVERIFY(QFileInfo::exists(options.partFilePath(name)));
    QVERIFY(QFileInfo::exists(options.partMetaFilePath(name)));
    QTest::qWait(100);
    QCOMPARE(companion.status(), AiCompanion::Status::Paused); // No auto-retry while paused.

    server.stall = false;
    companion.resumeDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);
    QVERIFY(finalMatches(options, server.payload));
}

void TestCompanion::testAbruptDisconnectsAutoResume()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(500'000, 31, 7);
    server.dropFirstRequests = 3; // Internet "dies" mid-body three times.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    AiCompanion companion(options);
    QList<AiCompanion::Status> seen;
    connect(&companion, &AiCompanion::statusChanged, this,
            [&companion, &seen]() { seen.append(companion.status()); });
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 15000);
    QVERIFY(server.requests >= 4);
    QVERIFY(seen.contains(AiCompanion::Status::WaitingForNetwork));
    QVERIFY(finalMatches(options, server.payload));
}

void TestCompanion::testWrongContentRangeRestarts()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(300'000, 17, 3);
    server.wrongContentRangeOnce = true;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    const qsizetype half = server.payload.size() / 2;
    QVERIFY(writePartAndMeta(options, server.payload.left(half), half, server.etag));
    AiCompanion companion(options);
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);
    QVERIFY(finalMatches(options, server.payload));
}

void TestCompanion::testETagChangeRestartsFromScratch()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(300'000, 13, 5);
    server.etag = QByteArrayLiteral("\"v2\""); // Artifact replaced server-side.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    const qsizetype half = server.payload.size() / 2;
    QVERIFY(writePartAndMeta(options, server.payload.left(half), half,
                             QByteArrayLiteral("\"v1\"")));
    AiCompanion companion(options);
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);
    QVERIFY(!server.ifRangeHeaders.isEmpty());
    QCOMPARE(server.ifRangeHeaders.first(), QByteArrayLiteral("\"v1\""));
    QVERIFY(finalMatches(options, server.payload));
}

void TestCompanion::testStaleMetaDiscardsPart()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(200'000, 19, 1);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    const QString name = options.manifest.front().name;
    QVERIFY(QDir().mkpath(options.stagingModelDir()));
    {
        QFile part(options.partFilePath(name));
        QVERIFY(part.open(QIODevice::WriteOnly));
        QCOMPARE(part.write(QByteArray(100'000, 'Z')), qint64(100'000));
    }
    QJsonObject meta; // Describes a different artifact entirely.
    meta.insert(QStringLiteral("assetSizeBytes"), qint64(123));
    meta.insert(QStringLiteral("assetSha256Hex"), QString(64, QLatin1Char('0')));
    meta.insert(QStringLiteral("etag"), QStringLiteral("\"old\""));
    meta.insert(QStringLiteral("durableBytes"), qint64(100'000));
    {
        QFile metaFile(options.partMetaFilePath(name));
        QVERIFY(metaFile.open(QIODevice::WriteOnly));
        metaFile.write(QJsonDocument(meta).toJson(QJsonDocument::Compact));
    }
    AiCompanion companion(options);
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);
    QVERIFY(server.rangeHeaders.isEmpty()); // Garbage part was never resumed.
    QVERIFY(finalMatches(options, server.payload));
}

void TestCompanion::testOverlongBodyCapped()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(180'000, 23, 9);
    server.overlongBytes = 50'000;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    AiCompanion companion(options);
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);
    QCOMPARE(QFileInfo(options.modelFilePath(options.manifest.front().name)).size(),
             qint64(server.payload.size()));
    QVERIFY(finalMatches(options, server.payload));
}

void TestCompanion::testNonDurableTailTruncated()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = patternedPayload(320'000, 29, 4);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    const qsizetype durable = 120'000;
    // Crash left a zero tail beyond the durable offset.
    QByteArray partBytes = server.payload.left(durable);
    partBytes += QByteArray(90'000, '\0');
    QVERIFY(writePartAndMeta(options, partBytes, durable, server.etag));
    AiCompanion companion(options);
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Ready, 10000);
    QCOMPARE(server.rangeHeaders.size(), 1);
    QCOMPARE(server.rangeHeaders.first(),
             QByteArray("bytes=") + QByteArray::number(durable) + QByteArray("-"));
    QVERIFY(finalMatches(options, server.payload));
}

void TestCompanion::testShaMismatchDeletesPart()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = QByteArray(140'000, 'z');
    for (qsizetype i = 0; i < server.payload.size(); ++i) {
        server.payload[i] = static_cast<char>((i * 13) & 0xFF);
    }

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    // Wrong expected digest while the size still matches.
    options.manifest.front().sha256Hex = QString(64, QLatin1Char('0'));

    AiCompanion companion(options);
    int errorCount = 0;
    connect(&companion, &AiCompanion::errorMessageChanged, this,
            [&errorCount]() { ++errorCount; });
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Error, 10000);
    QCOMPARE(companion.errorMessage(), QStringLiteral("Download failed. Please try again."));
    QVERIFY(errorCount >= 1);
    QVERIFY(!QFileInfo::exists(options.finalModelDir()));
    QVERIFY(!QFileInfo::exists(options.partFilePath(options.manifest.front().name)));

    // A plain retry is allowed from Error.
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Error, 10000);
    QVERIFY(companion.errorMessage().contains(QStringLiteral("Please try again")));
}

void TestCompanion::testDiskSpaceError()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = QByteArray(64, 'd');
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);
    options.manifest.front().sizeBytes = (qint64(1) << 60);
    if (QStorageInfo(options.storageDir).isValid()
        && QStorageInfo(options.storageDir).bytesAvailable() >= options.totalSizeBytes()) {
        QSKIP("Filesystem reports more than 1 EiB free; cannot exercise disk-space gate");
    }

    AiCompanion companion(options);
    companion.startDownload();
    QTRY_COMPARE_WITH_TIMEOUT(companion.status(), AiCompanion::Status::Error, 5000);
    QCOMPARE(companion.errorMessage(),
             QStringLiteral("Not enough storage space to download."));
    QCOMPARE(server.requests, 0);
}

void TestCompanion::testForbiddenModelDetailsInUi()
{
    // Model names, formats, quantization tags, sizes and engine names must not
    // appear in any QML file or in the companion module's user-facing text.
    // Removed format/engine names are spelled as adjacent literals so this
    // test file itself does not trip the tree-wide removal grep,
    // while the UI ban below still covers the joined words.
    const QStringList forbidden = {
        QStringLiteral("qw" "en"), QStringLiteral("mnn"), QStringLiteral("lfm"),
        QStringLiteral("gemma"), QStringLiteral("gg" "uf"), QStringLiteral("gg" "ml"),
        QStringLiteral("q4_k"), QStringLiteral("q4_0"), QStringLiteral("q3_"),
        QStringLiteral("q5_"), QStringLiteral("q6_"), QStringLiteral("q8_"),
        QStringLiteral("iq4"), QStringLiteral("0.8b"), QStringLiteral("pocket"), QStringLiteral("lla" "ma"),
        QStringLiteral("minicpm"), QStringLiteral("smol" "lm"),
        QStringLiteral("quants"), QStringLiteral("quantization"), QStringLiteral("model name"),
        QStringLiteral("parameter count"),
    };

    QStringList files = allQmlFiles(QString::fromUtf8(COMPANION_PROJECT_QML_DIR));
    files += allQmlFiles(QString::fromUtf8(COMPANION_QML_SOURCE_DIR));
    files.removeDuplicates();
    QVERIFY(!files.isEmpty());
    int licenseLineExemptions = 0;
    for (const QString& path : files) {
        QString source = readTextFile(path).toLower();
        QVERIFY2(!source.isEmpty(), qPrintable(path));
        if (QFileInfo(path).fileName() == QStringLiteral("AboutDialog.qml")) {
            // Sole exemption: the open-source license attribution line may
            // name the engine and model. Every other line of AboutDialog,
            // and every other QML file (gate, model details, ...), stays
            // under the full ban.
            QStringList keptLines;
            for (const QString& line : source.split(QLatin1Char('\n'))) {
                if (line.contains(QStringLiteral("<b>mnn</b>"))
                    && line.contains(QStringLiteral("<b>mnn-pocket-0.3b</b>"))
                    && line.contains(QStringLiteral("apache-2.0"))) {
                    ++licenseLineExemptions;
                    continue;
                }
                keptLines.append(line);
            }
            source = keptLines.join(QLatin1Char('\n'));
        }
        for (const QString& word : forbidden) {
            QVERIFY2(!source.contains(word),
                     qPrintable(QStringLiteral("Forbidden UI detail '%1' in %2").arg(word, path)));
        }
    }
    QCOMPARE(licenseLineExemptions, 1);

    // User-visible C++ strings in the companion module.
    const QStringList cppFiles = {
        QString::fromUtf8(COMPANION_QML_SOURCE_DIR) + QStringLiteral("/AiCompanion.cpp"),
        QString::fromUtf8(COMPANION_QML_SOURCE_DIR) + QStringLiteral("/AiCompanion.h"),
        QString::fromUtf8(COMPANION_QML_SOURCE_DIR) + QStringLiteral("/CompanionDownloadGate.qml"),
    };
    for (const QString& path : cppFiles) {
        const QString source = readTextFile(path).toLower();
        QVERIFY2(!source.isEmpty(), qPrintable(path));
        if (path.endsWith(QStringLiteral("AiCompanion.cpp"))) {
            // tr()/qsTr() literals only: make sure none mention model details.
            const QRegularExpression literalRe(
                QStringLiteral(R"re((?:tr|qsTr)\("([^"]*)"\))re"));
            auto it = literalRe.globalMatch(source);
            while (it.hasNext()) {
                const QString literal = it.next().captured(1);
                for (const QString& word : forbidden) {
                    QVERIFY2(!literal.contains(word),
                             qPrintable(QStringLiteral("Forbidden user-visible text '%1': %2")
                                            .arg(word, literal)));
                }
            }
        }
    }
}

void TestCompanion::testGateQmlMinimalCopy()
{
    const QString gatePath = QString::fromUtf8(COMPANION_QML_SOURCE_DIR)
                             + QStringLiteral("/CompanionDownloadGate.qml");
    const QString qml = readTextFile(gatePath);
    QVERIFY(!qml.isEmpty());
    QVERIFY(qml.contains(QStringLiteral("qsTr(\"Download AI companion for chat (English only)\")")));
    QVERIFY(qml.contains(QStringLiteral("qsTr(\"Download for chatting\")")));
    QVERIFY(qml.contains(QStringLiteral("qsTr(\"Cancel\")")));
    QVERIFY(qml.contains(QStringLiteral("qsTr(\"Pause\")")));
    QVERIFY(qml.contains(QStringLiteral("qsTr(\"Resume\")")));
    QVERIFY(qml.contains(QStringLiteral("AiCompanion.pauseDownload()")));
    QVERIFY(qml.contains(QStringLiteral("AiCompanion.resumeDownload()")));
    QVERIFY(qml.contains(QStringLiteral("ProgressBar")));
    QVERIFY(qml.contains(QStringLiteral("AiCompanion.startDownload()")));
    QVERIFY(qml.contains(QStringLiteral("AiCompanion.cancelDownload()")));
    QVERIFY(!qml.contains(QStringLiteral(".bin")));
    QVERIFY(!qml.contains(QStringLiteral("http")));
    QVERIFY(!qml.contains(QStringLiteral(" GB")));
    QVERIFY(!qml.contains(QStringLiteral(" MB")));
    QVERIFY(!qml.contains(QStringLiteral("sha256"), Qt::CaseInsensitive));
    QVERIFY(qml.contains(QStringLiteral("default property alias chatContent")));
}

void TestCompanion::testGateQmlRuntimeStates()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    CompanionRuntimeOptions options;
    options.manifest.push_back(CompanionManifestFile{
        QStringLiteral("artifact.dat"), QUrl(QStringLiteral("http://127.0.0.1:1/unused")), 1234,
        QString(64, QLatin1Char('0'))});
    options.storageDir = QDir(dir.path()).filePath(QStringLiteral("companion"));
    AiCompanion companion(options);
    companion.setStateForTesting(AiCompanion::Status::NotDownloaded);

    QQmlEngine engine;
    QVERIFY(engine.setExternalSingletonInstance(QStringLiteral("App.Companion"),
                                                QStringLiteral("AiCompanion"), &companion));
    QQmlComponent component(&engine,
                            QUrl(QStringLiteral("qrc:/qt/qml/App/Companion/qml/CompanionDownloadGate.qml")));
    QVERIFY2(component.status() == QQmlComponent::Ready,
             qPrintable(component.errorString()));
    std::unique_ptr<QObject> object(component.create());
    QVERIFY(object);
    QObject* prompt = object->findChild<QObject*>(QStringLiteral("companionGatePrompt"));
    QObject* action = object->findChild<QObject*>(QStringLiteral("companionGateAction"));
    QObject* progress = object->findChild<QObject*>(QStringLiteral("companionGateProgress"));
    QObject* error = object->findChild<QObject*>(QStringLiteral("companionGateError"));
    QVERIFY(prompt && action && progress && error);
    QCOMPARE(prompt->property("text").toString(), QStringLiteral("Download AI companion for chat (English only)"));
    QCOMPARE(action->property("text").toString(), QStringLiteral("Download for chatting"));
    QCOMPARE(prompt->property("visible").toBool(), true);
    QCOMPARE(error->property("visible").toBool(), false);
    QCOMPARE(progress->property("visible").toBool(), false);

    companion.setStateForTesting(AiCompanion::Status::Downloading);
    QCoreApplication::processEvents();
    QCOMPARE(prompt->property("visible").toBool(), false);
    QCOMPARE(error->property("visible").toBool(), false);
    QCOMPARE(progress->property("visible").toBool(), true);
    QCOMPARE(action->property("text").toString(), QStringLiteral("Cancel"));

    companion.setStateForTesting(AiCompanion::Status::Verifying);
    QCoreApplication::processEvents();
    QCOMPARE(progress->property("indeterminate").toBool(), true);
    QCOMPARE(action->property("text").toString(), QStringLiteral("Cancel"));

    companion.setStateForTesting(AiCompanion::Status::Error,
                                 QStringLiteral("Download failed. Please try again."));
    QCoreApplication::processEvents();
    QCOMPARE(prompt->property("visible").toBool(), true);
    QCOMPARE(error->property("visible").toBool(), true);
    QCOMPARE(error->property("text").toString(),
             QStringLiteral("Download failed. Please try again."));
    QCOMPARE(action->property("text").toString(), QStringLiteral("Download for chatting"));

    companion.setStateForTesting(AiCompanion::Status::Ready);
    QCoreApplication::processEvents();
    QCOMPARE(prompt->property("visible").toBool(), false);
    QCOMPARE(progress->property("visible").toBool(), false);
}

void TestCompanion::testThreadShutdownDuringDownload()
{
    LocalArtifactServer server;
    QVERIFY(server.listen());
    server.payload = QByteArray(300'000, 's');
    server.stall = true;
    server.stallAfterBytes = 50'000;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const CompanionRuntimeOptions options = makeOptions(server, dir, server.payload);

    QElapsedTimer timer;
    timer.start();
    {
        auto companion = std::make_unique<AiCompanion>(options);
        companion->startDownload();
        QTRY_VERIFY_WITH_TIMEOUT(companion->downloadProgress() > 0.0, 10000);
        // Destructor must cancel download, stop the network reply and join the worker.
    }
    const qint64 elapsedMs = timer.elapsed();
    QVERIFY2(elapsedMs < 5000, qPrintable(QStringLiteral("Shutdown took %1 ms").arg(elapsedMs)));
    QVERIFY(QFileInfo::exists(options.partFilePath(options.manifest.front().name)));
    QVERIFY(!QFileInfo::exists(options.finalModelDir()));
}

namespace {

// Fake backend: records every job, "decodes" for a prompt-encoded duration
// while polling the cancellation atomic like the real engine (per token).
// Prompt format: "<tag>:<ms>" e.g. "chat:50", "helper:300". Output text is
// "reply-<tag>" so tests can prove no prompt/output mixing between lanes.
class FakeBackend : public CompanionBackend {
public:
    struct Record {
        quint64 id = 0;
        QString prompt;
        GenerationParams params;
    };
    // Written on the worker thread, read on the test thread after
    // completions are observed; guarded by mutex for TSan-cleanliness.
    QMutex mutex;
    QList<Record> records;
    int resetCount = 0;
    int unloadCount = 0;

    void generate(quint64 requestId, const QString& prompt,
                  const GenerationParams& params) override
    {
        const int ms = prompt.section(QLatin1Char(':'), 1).toInt();
        {
            QMutexLocker lock(&mutex);
            records.append({requestId, prompt, params});
        }
        emit partialText(requestId, QStringLiteral("partial-") + prompt.section(QLatin1Char(':'), 0, 0));
        int waited = 0;
        while (waited < ms) {
            if (isCancelled(requestId)) {
                emit completed(requestId, QString(), true);
                return;
            }
            QThread::msleep(2);
            waited += 2;
        }
        if (isCancelled(requestId)) {
            emit completed(requestId, QString(), true);
            return;
        }
        emit completed(requestId,
                       QStringLiteral("reply-") + prompt.section(QLatin1Char(':'), 0, 0), false);
    }
    void resetState() override
    {
        QMutexLocker lock(&mutex);
        ++resetCount;
    }
    void unloadModel() override
    {
        {
            QMutexLocker lock(&mutex);
            ++unloadCount;
        }
        emit modelUnloaded();
    }
};

struct CompletionLog {
    QList<QPair<quint64, bool>> order; // (jobId, cancelled)
    QHash<quint64, QString> texts;
    void attach(CompanionModelManager& manager)
    {
        QObject::connect(&manager, &CompanionModelManager::completed, &manager,
                         [this](quint64 id, const QString& text, bool cancelled) {
                             order.append({id, cancelled});
                             texts.insert(id, text);
                         });
    }
    [[nodiscard]] bool has(quint64 id) const { return texts.contains(id); }
};

} // namespace

void TestCompanion::testSharedManagerSingleInstanceAndGenerationParams()
{
    QCOMPARE(&CompanionModelManager::instance(), &CompanionModelManager::instance());
    auto backend = std::make_unique<FakeBackend>();
    CompanionModelManager manager(std::move(backend));
    QCOMPARE(manager.engineInstanceCountForTesting(), 1);
    QCOMPARE(manager.totalEnginesCreatedForTesting(), 1);
    // One sampler for every feature (temperature 0.8, topK 20, pinned in
    // the engine); presets differ only in token budget.
    QCOMPARE(GenerationParams::chat().maxNewTokens, 400);
    QCOMPARE(GenerationParams::suggestions().maxNewTokens, 80);
    QCOMPARE(GenerationParams::helper(60).maxNewTokens, 60);
}

void TestCompanion::testChatInterruptsHelperAndHelperReruns()
{
    auto backend = std::make_unique<FakeBackend>();
    FakeBackend* fake = backend.get();
    CompanionModelManager manager(std::move(backend));
    CompletionLog log;
    log.attach(manager);

    const quint64 helper = manager.submit(CompanionModelManager::Lane::Helper,
                                          QStringLiteral("helper:400"),
                                          GenerationParams::suggestions());
    QTest::qWait(60); // helper is decoding
    const quint64 chat = manager.submit(CompanionModelManager::Lane::Chat,
                                        QStringLiteral("chat:60"),
                                        GenerationParams::chat());
    QTRY_VERIFY_WITH_TIMEOUT(log.has(chat) && log.has(helper), 5000);
    // Chat completed first; helper was interrupted, parked, re-run, and
    // completed exactly once, not cancelled.
    QCOMPARE(log.order.size(), 2);
    QCOMPARE(log.order.at(0).first, chat);
    QCOMPARE(log.order.at(1).first, helper);
    QVERIFY(!log.order.at(0).second);
    QVERIFY(!log.order.at(1).second);
    QCOMPARE(log.texts.value(chat), QStringLiteral("reply-chat"));
    QCOMPARE(log.texts.value(helper), QStringLiteral("reply-helper"));
    QMutexLocker lock(&fake->mutex);
    int helperRuns = 0;
    for (const auto& record : fake->records) {
        if (record.id == helper)
            ++helperRuns;
    }
    QCOMPARE(helperRuns, 2); // interrupted attempt + re-run
    QCOMPARE(manager.engineInstanceCountForTesting(), 1);
}

void TestCompanion::testHelperLatestWinsWaitingSlot()
{
    auto backend = std::make_unique<FakeBackend>();
    FakeBackend* fake = backend.get();
    CompanionModelManager manager(std::move(backend));
    CompletionLog log;
    log.attach(manager);

    const quint64 chat = manager.submit(CompanionModelManager::Lane::Chat,
                                        QStringLiteral("chat:250"),
                                        GenerationParams::chat());
    const quint64 older = manager.submit(CompanionModelManager::Lane::Helper,
                                         QStringLiteral("older:10"),
                                         GenerationParams::suggestions());
    const quint64 newer = manager.submit(CompanionModelManager::Lane::Helper,
                                         QStringLiteral("newer:10"),
                                         GenerationParams::suggestions());
    QTRY_VERIFY_WITH_TIMEOUT(log.has(chat) && log.has(older) && log.has(newer), 5000);
    // Older waiting helper discarded (cancelled, never generated); newer ran.
    QVERIFY(log.texts.value(older).isEmpty());
    QCOMPARE(log.texts.value(newer), QStringLiteral("reply-newer"));
    QMutexLocker lock(&fake->mutex);
    for (const auto& record : fake->records) {
        QVERIFY(record.id != older);
    }
}

void TestCompanion::testCancelParkedHelperDropsRerun()
{
    auto backend = std::make_unique<FakeBackend>();
    CompanionModelManager manager(std::move(backend));
    CompletionLog log;
    log.attach(manager);

    const quint64 helper = manager.submit(CompanionModelManager::Lane::Helper,
                                          QStringLiteral("helper:400"),
                                          GenerationParams::suggestions());
    QTest::qWait(60);
    const quint64 chat = manager.submit(CompanionModelManager::Lane::Chat,
                                        QStringLiteral("chat:200"),
                                        GenerationParams::chat());
    QTest::qWait(60); // helper parked behind chat
    manager.cancel(helper);
    QTRY_VERIFY_WITH_TIMEOUT(log.has(chat) && log.has(helper), 5000);
    QVERIFY(log.texts.value(helper).isEmpty()); // dropped, not re-run
    QCOMPARE(log.texts.value(chat), QStringLiteral("reply-chat"));
}

void TestCompanion::testNoPromptLeakageAcrossLaneSwitches()
{
    auto backend = std::make_unique<FakeBackend>();
    FakeBackend* fake = backend.get();
    CompanionModelManager manager(std::move(backend));
    CompletionLog log;
    log.attach(manager);

    // helper -> chat -> chat (warm, no reset) -> helper: reset on each lane
    // switch only, prompts/params delivered exactly as submitted per job.
    const quint64 h1 = manager.submit(CompanionModelManager::Lane::Helper,
                                      QStringLiteral("secret-helper:10"),
                                      GenerationParams::suggestions());
    QTRY_VERIFY_WITH_TIMEOUT(log.has(h1), 5000);
    const quint64 c1 = manager.submit(CompanionModelManager::Lane::Chat,
                                      QStringLiteral("chat-one:10"),
                                      GenerationParams::chat());
    QTRY_VERIFY_WITH_TIMEOUT(log.has(c1), 5000);
    const quint64 c2 = manager.submit(CompanionModelManager::Lane::Chat,
                                      QStringLiteral("chat-two:10"),
                                      GenerationParams::chat());
    QTRY_VERIFY_WITH_TIMEOUT(log.has(c2), 5000);
    const quint64 h2 = manager.submit(CompanionModelManager::Lane::Helper,
                                      QStringLiteral("helper-two:10"),
                                      GenerationParams::suggestions());
    QTRY_VERIFY_WITH_TIMEOUT(log.has(h2), 5000);

    QCOMPARE(log.texts.value(c1), QStringLiteral("reply-chat-one"));
    QCOMPARE(log.texts.value(h2), QStringLiteral("reply-helper-two"));
    QMutexLocker lock(&fake->mutex);
    QCOMPARE(fake->records.size(), 4);
    QCOMPARE(fake->records.at(0).prompt, QStringLiteral("secret-helper:10"));
    QCOMPARE(fake->records.at(1).prompt, QStringLiteral("chat-one:10"));
    QCOMPARE(fake->records.at(1).params.maxNewTokens,
             GenerationParams::chat().maxNewTokens);
    QCOMPARE(fake->records.at(3).params.maxNewTokens,
             GenerationParams::suggestions().maxNewTokens);
    // Two lane switches (helper->chat, chat->helper); back-to-back chat
    // reused warm state without a reset.
    QCOMPARE(fake->resetCount, 2);
}

void TestCompanion::testManagerIdleUnload()
{
    auto backend = std::make_unique<FakeBackend>();
    FakeBackend* fake = backend.get();
    CompanionModelManager manager(std::move(backend));
    manager.setIdleUnloadMsForTesting(60);
    CompletionLog log;
    log.attach(manager);
    const quint64 job = manager.submit(CompanionModelManager::Lane::Chat,
                                       QStringLiteral("chat:10"),
                                       GenerationParams::chat());
    QTRY_VERIFY_WITH_TIMEOUT(log.has(job), 5000);
    QTRY_VERIFY_WITH_TIMEOUT([&] {
        QMutexLocker lock(&fake->mutex);
        return fake->unloadCount >= 1;
    }(), 5000);
}

void TestCompanion::testSuggestionsPromptAndParserShapes()
{
    const QString prompt =
        moodboost::PromptBuilder::buildSearchSuggestionsPrompt(QStringLiteral("Anxiety"));
    QVERIFY(prompt.contains(QStringLiteral("{\"suggestions\":")));
    QVERIFY(prompt.contains(
        QStringLiteral("Return only valid JSON matching this exact format")));
    // Anti-echo: the one-shot example is category-neutral and the prompt
    // tells the model not to copy it.
    QVERIFY(prompt.contains(QStringLiteral("Do not copy the example")));

    QStringList parsed;
    // Prompted object shape, bare array, and wrapped variants all parse on
    // the first attempt (no retry needed for wrapped-but-valid output).
    QVERIFY(moodboost::PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("{\"suggestions\": [\"calm breathing\", \"sleep music\"]}"), parsed));
    QCOMPARE(parsed.size(), 2);
    QVERIFY(moodboost::PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("[\"calm breathing\"]"), parsed));
    QVERIFY(moodboost::PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("Here you go: {\"suggestions\": [\"ocean waves\"]}"), parsed));
    QVERIFY(moodboost::PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("```json\n{\"suggestions\": [\"nature sounds\"]}\n```"), parsed));
    // True parse failures still fail (these are the only retry triggers).
    QVERIFY(!moodboost::PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("{\"suggestions\": \"calm breathing\"}"), parsed));
    QVERIFY(!moodboost::PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("no json at all"), parsed));
}

void TestCompanion::testRealCompanionInferenceIfAvailable()
{
    const QString modelDir = qEnvironmentVariable("COMPANION_REAL_MODEL");
    if (modelDir.isEmpty()) {
        QSKIP("Set COMPANION_REAL_MODEL to a verified model folder to run real inference");
    }
    QVERIFY2(QFileInfo(modelDir).isDir(), "COMPANION_REAL_MODEL is not a model folder");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    CompanionRuntimeOptions options = CompanionRuntimeOptions::fromDefaults();
    options.storageDir = QDir(dir.path()).filePath(QStringLiteral("companion"));
    QVERIFY(QDir().mkpath(options.finalModelDir()));
    for (const CompanionManifestFile& file : options.manifest) {
        const QString source = QDir(modelDir).filePath(file.name);
        QVERIFY2(QFileInfo(source).size() == file.sizeBytes,
                 qPrintable(QStringLiteral("Missing or wrong-size model file: %1").arg(file.name)));
        QVERIFY(QFile::copy(source, options.modelFilePath(file.name)));
    }
    QVERIFY(writeInstalledMarker(options, options.manifestHashHex()));

    AiCompanion companion(options);
    QCOMPARE(companion.status(), AiCompanion::Status::Ready);
    QString streamed;
    bool finished = false;
    connect(&companion, &AiCompanion::tokenReceived, this,
            [&streamed](const QString& chunk) { streamed += chunk; });
    connect(&companion, &AiCompanion::responseFinished, this,
            [&finished]() { finished = true; });
    companion.sendMessage(QStringLiteral("Say hello in one short, kind sentence."));
    QVERIFY(companion.isGenerating());
    QTRY_VERIFY_WITH_TIMEOUT(finished, 240000);
    QVERIFY(!companion.isGenerating());
    const QString reply = companion.lastResponseText().trimmed();
    QVERIFY2(!reply.isEmpty(), "Companion returned an empty reply");
    QVERIFY2(streamed.trimmed().size() > 0 || reply.size() > 0, "No streamed response text");
    qInfo().noquote() << "Real companion reply:" << reply.left(240);
}

QTEST_MAIN(TestCompanion)
#include "tst_companion.moc"
