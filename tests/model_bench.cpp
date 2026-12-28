// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/AIService.h"
#include "ai/ModelManager.h"
#include "core/ModerationEngine.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QTextStream>
#include <QTimer>

#include <algorithm>
#include <vector>

using namespace moodboost;

namespace {

int runModerationBenchmark(const QString& assetPath)
{
    QTextStream out(stdout);
    QFile file(assetPath);
    if (!file.open(QIODevice::ReadOnly)) {
        out << "MODERATION_ERROR cannot open " << assetPath << "\n";
        return 2;
    }
    const QByteArray bytes = file.readAll();
    const auto* raw = reinterpret_cast<const std::byte*>(bytes.constData());
    auto loaded = chatguard::ModerationEngine::loadFromBytes(
        std::span<const std::byte>(raw, static_cast<std::size_t>(bytes.size())));
    if (!loaded.has_value()) {
        out << "MODERATION_ERROR invalid asset\n";
        return 2;
    }
    const QStringList samples = {
        QStringLiteral("Hello, how are you today?"),
        QStringLiteral("You are an idiot, shut up."),
        QStringLiteral("tui ekta boka chup kor"),
        QStringLiteral("তুমি কেমন আছো? আজ অনেক ভালো লাগছে।"),
        QStringLiteral("bro ami aj onek tired, kintu bondhuder sathe kotha bole bhalo laglo"),
    };
    for (const QString& sample : samples) {
        (void)loaded->moderate(sample);
    }
    std::vector<double> timings;
    for (int i = 0; i < 300; ++i) {
        QElapsedTimer timer;
        timer.start();
        (void)loaded->moderate(samples.at(static_cast<qsizetype>(i % samples.size())));
        timings.push_back(static_cast<double>(timer.nsecsElapsed()) / 1'000'000.0);
    }
    std::ranges::sort(timings);
    out << "MODERATION_ASSET=" << assetPath << " BYTES=" << bytes.size()
        << " FEATURES=" << loaded->config().featureCount
        << " MEDIAN_MS=" << QString::number(timings[timings.size() / 2], 'f', 4)
        << " P95_MS=" << QString::number(timings[timings.size() * 95 / 100], 'f', 4) << "\n";
    for (const QString& sample : samples) {
        const chatguard::ModerationResult result = loaded->moderate(sample);
        out << "SAMPLE score=" << QString::number(result.score, 'f', 4)
            << " stage=" << static_cast<int>(result.stageUsed)
            << " action=" << static_cast<int>(result.action)
            << " reason=" << result.reason << "\n";
    }
    out.flush();
    return 0;
}

int runChatBenchmark(const QString& appDataDir, const QString& userPrompt)
{
    QTextStream out(stdout);
    ModelManager models(appDataDir);
    if (!models.isModelInstalled()) {
        out << "CHAT_ERROR companion model not installed in " << appDataDir << "\n";
        return 2;
    }
    AIService ai(&models);
    ai.setEnabled(true);

    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    timeout.setInterval(180000);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);

    QString finalReply;
    bool finished = false;
    bool failed = false;
    QElapsedTimer timer;
    timer.start();
    QObject::connect(&ai, &AIService::chatFinished, &loop,
                     [&](quint64, const QString& reply, bool, bool) {
                         finalReply = reply;
                         finished = true;
                         loop.quit();
                     });
    QObject::connect(&ai, &AIService::requestFailed, &loop,
                     [&](quint64, const QString& error) {
                         finalReply = error;
                         failed = true;
                         loop.quit();
                     });
    bool userCrisis = false;
    ai.sendChatMessage({}, userPrompt, QStringLiteral("Anxious"), &userCrisis);
    timeout.start();
    loop.exec();
    timeout.stop();
    out << "CHAT_FAILED=" << (failed ? 1 : 0) << " FINISHED=" << (finished ? 1 : 0)
        << " TOTAL_MS=" << timer.elapsed() << "\n";
    out << "CHAT_FINAL_REPLY_BEGIN\n" << finalReply << "\nCHAT_FINAL_REPLY_END\n";
    out.flush();
    ai.cancelAndClearMemory();
    return failed ? 1 : 0;
}

} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() < 3) {
        QTextStream(stderr) << "usage: model_bench moderation <chatguard_stage1.bin>\n"
                               "       model_bench chat <appDataDir> <prompt>\n";
        return 2;
    }
    if (args.at(1) == QLatin1String("moderation")) {
        return runModerationBenchmark(args.at(2));
    }
    if (args.at(1) == QLatin1String("chat") && args.size() >= 4) {
        return runChatBenchmark(args.at(2), args.mid(3).join(QLatin1Char(' ')));
    }
    QTextStream(stderr) << "unknown mode\n";
    return 2;
}
