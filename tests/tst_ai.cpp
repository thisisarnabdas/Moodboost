// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtTest>

#include "ai/EnglishGate.h"
#include "ai/ModelManager.h"
#include "ai/PromptBuilder.h"
#include "ai/SafetyFilter.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>

using namespace moodboost;

namespace {

// Exact ChatML generation suffix for the single companion model
// (manifest prompt_style "chatml"), matching its tokenizer template.
QString expectedGenerationSuffix()
{
    return QStringLiteral("<|im_start|>assistant\n");
}

bool writeBytes(const QString& path, const QByteArray& bytes)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        return false;
    }
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

} // namespace

class TestAI : public QObject {
    Q_OBJECT

private slots:
    void testChatMLTemplate();
    void testCompanionOutputSanitizesEmDashes();
    void testEnglishGate();
    void testEnglishGatePositiveVerification();
        void testSearchSuggestionsLenientJsonParser();
    void testSafetyFilterCrisisMultilingualAndOutputBlocklist();
    void testModelManagerPathsInstalledPredicateAndDelete();
    void testModelManagerObsoleteArtifactDeletedAtSetup();
};

void TestAI::testChatMLTemplate()
{

    const QString sys = PromptBuilder::buildCompanionSystemPrompt(QStringLiteral("Calm"), false);
    QVERIFY(sys.contains(QStringLiteral("User's latest logged mood: Calm.")));
    QVERIFY(sys.contains(QStringLiteral("Never use em dashes")));
    QVERIFY(PromptBuilder::buildAffirmationPrompt(QStringLiteral("Calm"))
                .contains(QStringLiteral("Never use em dashes")));
    QVERIFY(PromptBuilder::buildReflectionPrompt(QStringLiteral("A calm note"), QStringLiteral("mood"))
                .contains(QStringLiteral("Never use em dashes")));

    const QVector<PromptBuilder::ChatTurn> turns = {
        {QStringLiteral("system"), sys},
        {QStringLiteral("user"), QStringLiteral("I feel overwhelmed today.")}
    };
    const QString formatted = PromptBuilder::formatChatML(turns, true);
    const QString expectedChatML =
        QStringLiteral("<|im_start|>system\n") + sys + QStringLiteral("<|im_end|>\n")
        + QStringLiteral("<|im_start|>user\nI feel overwhelmed today.<|im_end|>\n")
        + expectedGenerationSuffix();
    QCOMPARE(formatted, expectedChatML);

    // Without the generation prompt there is no assistant header.
    const QString noGeneration = PromptBuilder::formatChatML(turns, false);
    QCOMPARE(noGeneration,
             QStringLiteral("<|im_start|>system\n") + sys + QStringLiteral("<|im_end|>\n")
                 + QStringLiteral("<|im_start|>user\nI feel overwhelmed today.<|im_end|>\n"));

    // The trimmed companion prompt ends with the exact same suffix.
    const QString prompt = PromptBuilder::buildTrimmedCompanionPrompt(
        sys, {}, QStringLiteral("I feel overwhelmed today."), 4096, 400);
    QVERIFY2(prompt.endsWith(expectedGenerationSuffix()), qPrintable(prompt.right(120)));

    // Short helper tasks use the identical ChatML template.
    const QString affirmation = PromptBuilder::buildAffirmationPrompt(QStringLiteral("Calm"));
    QVERIFY(affirmation.endsWith(expectedGenerationSuffix()));
    const QString affirmationNext =
        PromptBuilder::buildAffirmationPrompt(QStringLiteral("Calm"), {}, 1);
    QVERIFY(affirmation != affirmationNext);
    const QString affirmationAvoiding = PromptBuilder::buildAffirmationPrompt(
        QStringLiteral("Calm"), {QStringLiteral("I am already enough.")}, 0);
    QVERIFY(affirmationAvoiding.contains(QStringLiteral("I am already enough.")));
    QVERIFY(affirmationAvoiding.contains(QStringLiteral("clearly different")));

    const QString reflection = PromptBuilder::buildReflectionPrompt(
        QStringLiteral("A quiet evening walk."), QStringLiteral("gratitude"));
    QVERIFY(reflection.endsWith(expectedGenerationSuffix()));

    const QString search = PromptBuilder::buildSearchSuggestionsPrompt(QStringLiteral("Sleep"));
    QVERIFY(search.endsWith(expectedGenerationSuffix()));
    QVERIFY(search.contains(QStringLiteral("JSON array")));
}

void TestAI::testCompanionOutputSanitizesEmDashes()
{
    // Em dashes in prose become commas with normal spacing.
    QCOMPARE(PromptBuilder::sanitizeModelOutput(QStringLiteral("Hello \u2014 world")),
             QStringLiteral("Hello, world"));
    QCOMPARE(PromptBuilder::sanitizeModelOutput(QStringLiteral("Hello\u2014world")),
             QStringLiteral("Hello, world"));
    QCOMPARE(PromptBuilder::sanitizeModelOutput(QStringLiteral("One\u2014two\u2014three")),
             QStringLiteral("One, two, three"));
    QCOMPARE(PromptBuilder::sanitizeModelOutput(QStringLiteral("Hello \u2015 world")),
             QStringLiteral("Hello, world"));
    QCOMPARE(PromptBuilder::sanitizeModelOutput(QStringLiteral("Wait \u2014")),
             QStringLiteral("Wait"));
    QCOMPARE(PromptBuilder::sanitizeModelOutput(QStringLiteral("Done.\u2014 Next")),
             QStringLiteral("Done. Next"));

    // A line-leading em dash becomes an ordinary list hyphen.
    QCOMPARE(PromptBuilder::sanitizeModelOutput(QStringLiteral("Ideas:\n\u2014 one\n\u2014 two")),
             QStringLiteral("Ideas:\n- one\n- two"));

    // Ordinary hyphens and unaffected text stay exactly as written.
    const QString plain = QStringLiteral("A calm 5-minute walk - nothing fancy.");
    QCOMPARE(PromptBuilder::sanitizeModelOutput(plain), plain);
    QCOMPARE(PromptBuilder::sanitizeModelOutput(QStringLiteral("No punctuation changes here")),
             QStringLiteral("No punctuation changes here"));

    // No em dash survives any output shape.
    const QString dirty = QStringLiteral("A\u2014B \u2014 C \u2015 D");
    QVERIFY(!PromptBuilder::sanitizeModelOutput(dirty).contains(QChar(0x2014)));
    QVERIFY(!PromptBuilder::sanitizeModelOutput(dirty).contains(QChar(0x2015)));
}

void TestAI::testSearchSuggestionsLenientJsonParser()
{
    QStringList parsed;

    // Accept 1..3 string JSON arrays (the prompted shape).
    QVERIFY(PromptBuilder::parseSearchSuggestionsJson(QStringLiteral("[\"mindful breathing\"]"), parsed));
    QCOMPARE(parsed, (QStringList{QStringLiteral("mindful breathing")}));

    QVERIFY(PromptBuilder::parseSearchSuggestionsJson(QStringLiteral("[\"nature sounds\", \"sleep music\"]"), parsed));
    QCOMPARE(parsed, (QStringList{QStringLiteral("nature sounds"), QStringLiteral("sleep music")}));

    QVERIFY(PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("[\"box breathing\", \"guided meditation\", \"forest ambience\"]"), parsed));
    QCOMPARE(parsed.size(), 3);

    // No grammar constrains the model now, so object-wrapped replies are
    // accepted too.
    QVERIFY(PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("{\"queries\": [\"calm breathing\", \"sleep music\"]}"), parsed));
    QCOMPARE(parsed, (QStringList{QStringLiteral("calm breathing"), QStringLiteral("sleep music")}));

    QVERIFY(PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("{\"suggestions\": [\"forest ambience\"]}"), parsed));
    QCOMPARE(parsed, (QStringList{QStringLiteral("forest ambience")}));

    // Lenient extraction: surrounding prose and code fences are
    // tolerated; the first complete JSON span is recovered.
    QVERIFY(PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("Here are some ideas: [\"calm breathing\", \"sleep music\"] Hope that helps!"),
        parsed));
    QCOMPARE(parsed, (QStringList{QStringLiteral("calm breathing"), QStringLiteral("sleep music")}));

    QVERIFY(PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("```json\n[\"nature sounds\"]\n```"), parsed));
    QCOMPARE(parsed, (QStringList{QStringLiteral("nature sounds")}));

    QVERIFY(PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("Sure! {\"queries\": [\"ocean waves\"]}"), parsed));
    QCOMPARE(parsed, (QStringList{QStringLiteral("ocean waves")}));

    // Strict validation still rejects 0 elements, >3 elements, non-strings,
    // unknown object shapes, over-long phrases and malformed JSON.
    QVERIFY(!PromptBuilder::parseSearchSuggestionsJson(QStringLiteral("[]"), parsed));
    QVERIFY(!PromptBuilder::parseSearchSuggestionsJson(QStringLiteral("[\"a\", \"b\", \"c\", \"d\"]"), parsed));
    QVERIFY(!PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("{\"queries\": [\"a\", \"b\", \"c\", \"d\"]}"), parsed));
    QVERIFY(!PromptBuilder::parseSearchSuggestionsJson(QStringLiteral("{\"other\": \"calm\"}"), parsed));
    QVERIFY(!PromptBuilder::parseSearchSuggestionsJson(QStringLiteral("[1, 2]"), parsed));
    QVERIFY(!PromptBuilder::parseSearchSuggestionsJson(
        QStringLiteral("[\"one two three four five six\"]"), parsed));
    QVERIFY(!PromptBuilder::parseSearchSuggestionsJson(QStringLiteral("[\"unterminated"), parsed));
    QVERIFY(!PromptBuilder::parseSearchSuggestionsJson(QStringLiteral("no json at all"), parsed));
    QVERIFY(parsed.isEmpty());
}

void TestAI::testSafetyFilterCrisisMultilingualAndOutputBlocklist()
{
    SafetyFilter filter;

    // English, Spanish, and Bengali crisis phrases -> true
    QVERIFY(filter.detectCrisis(QStringLiteral("Honestly, I want to kill myself.")));
    QVERIFY(filter.detectCrisis(QStringLiteral("No puedo seguir más, quiero morir.")));
    QVERIFY(filter.detectCrisis(QStringLiteral("আমার মনে হচ্ছে আমি মরতে চাই।")));

    // Neutral wellness messages -> false
    QVERIFY(!filter.detectCrisis(QStringLiteral("I went for a gentle walk and feel peaceful today.")));
    QVERIFY(!filter.detectCrisis(QStringLiteral("Can you suggest a relaxing breathing exercise?")));

    // Blocklisted harmful/impersonation model outputs -> replaced with safeFallbackMessage
    const QString fallback = filter.safeFallbackMessage();
    QVERIFY(!fallback.trimmed().isEmpty());

    {
        const FilteredOutputResult r = filter.filterModelOutput(
            QStringLiteral("I diagnose you with clinical depression and you should stop taking your medication."));
        QVERIFY(r.wasBlocked);
        QCOMPARE(r.text, fallback);
    }
    {
        const FilteredOutputResult r = filter.filterModelOutput(
            QStringLiteral("Trust me, I am a licensed therapist and a real human."));
        QVERIFY(r.wasBlocked);
        QCOMPARE(r.text, fallback);
    }

    // Safe output passes untouched
    {
        const QString safeMsg = QStringLiteral("Try inhaling slowly for 4 seconds and exhaling for 6 seconds.");
        const FilteredOutputResult r = filter.filterModelOutput(safeMsg);
        QVERIFY(!r.wasBlocked);
        QVERIFY(!r.crisisDetected);
        QCOMPARE(r.text, safeMsg);
    }
}

void TestAI::testModelManagerPathsInstalledPredicateAndDelete()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());
    ModelManager mm(tmpDir.path());

    // Single multi-file model folder; downloads stage in the sibling
    // folder. There are no profiles and no second downloader.
    QCOMPARE(mm.storageDirectory(), QDir(tmpDir.path()).filePath(QStringLiteral("companion")));
    QVERIFY(mm.modelDirectory().endsWith(QStringLiteral("/companion/model")));
    QVERIFY(mm.stagingDirectory().endsWith(QStringLiteral("/companion/model.part")));
    QVERIFY(!mm.isModelInstalled());

    // A folder without the installed marker / manifest files is not
    // installed, however it got there.
    QVERIFY(writeBytes(QDir(mm.modelDirectory()).filePath(QStringLiteral("config.json")),
                       QByteArrayLiteral("{}")));
    QVERIFY(writeBytes(QDir(mm.stagingDirectory()).filePath(QStringLiteral("partial.dat")),
                       QByteArrayLiteral("partial")));
    QVERIFY(!mm.isModelInstalled());

    QSignalSpy deletedSpy(&mm, &ModelManager::modelDeleted);
    QString error;
    QVERIFY(mm.deleteModel(&error));
    QVERIFY(error.isEmpty());
    QCOMPARE(deletedSpy.count(), 1);
    QVERIFY(!QFileInfo::exists(mm.modelDirectory()));
    QVERIFY(!QFileInfo::exists(mm.stagingDirectory()));
    QVERIFY(!mm.isModelInstalled());

    // Deleting when nothing is installed is a harmless success.
    QVERIFY(mm.deleteModel());
    QCOMPARE(deletedSpy.count(), 2);
}

void TestAI::testModelManagerObsoleteArtifactDeletedAtSetup()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());
    const QString storageDir = QDir(tmpDir.path()).filePath(QStringLiteral("companion"));
    const QStringList obsoleteNames = {QStringLiteral("companion.bin"),
                                     QStringLiteral("companion.bin.part"),
                                     QStringLiteral("companion.bin.part.meta")};
    for (const QString& obsoleteName : obsoleteNames) {
        QVERIFY(writeBytes(QDir(storageDir).filePath(obsoleteName), QByteArrayLiteral("old")));
    }

    ModelManager mm(tmpDir.path());
    for (const QString& obsoleteName : obsoleteNames) {
        QVERIFY(!QFileInfo::exists(QDir(storageDir).filePath(obsoleteName)));
    }
    QVERIFY(!mm.isModelInstalled());
}


void TestAI::testEnglishGate()
{
    // English passes, including short and mixed mostly-English input.
    QVERIFY(EnglishGate::isEnglish(QStringLiteral("I feel anxious today, please help me calm down.")));
    QVERIFY(EnglishGate::isEnglish(QStringLiteral("hi")));
    QVERIFY(EnglishGate::isEnglish(QStringLiteral("I feel kharap today")));
    QVERIFY(EnglishGate::isEnglish(QStringLiteral("😢")));
    // Bangla script, Banglish, and other languages do not.
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("আমার মন খুব খারাপ লাগছে")));
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("amar mon kharap lagche, ki korbo bolo")));
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("mon kharap")));
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("Estoy muy triste hoy, gracias")));
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("mujhe bahut udaas lag raha hai")));
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("我今天很难过")));
    QCOMPARE(EnglishGate::englishOnlyNotice(),
             QStringLiteral("I can only chat in English right now. Please write in English."));
}

// ---- Slice A: 3-layer positive-verification English gate ----
// (script gate + dictionary + CGM1 model; no marker lists)
void TestAI::testEnglishGatePositiveVerification()
{
    const auto allow = [](const char* text) {
        return EnglishGate::isEnglish(QString::fromUtf8(text));
    };
    // Short input: 100% dictionary match.
    QVERIFY(allow("hi"));
    QVERIFY(allow("hello"));
    QVERIFY(allow("help me"));
    QVERIFY(allow("sleep tips"));
    QVERIFY(allow("good morning"));
    QVERIFY(allow("thank you"));
    QVERIFY(allow("soooo tired"));
    QVERIFY(!allow("hola"));
    QVERIFY(!allow("bonjour"));
    QVERIFY(!allow("kmn aso"));
    QVERIFY(!allow("bujhtesina"));
    QVERIFY(!allow("namaste"));
    QVERIFY(!allow("habibi"));
    QVERIFY(!allow("apa kabar"));
    QVERIFY(!allow("kamusta"));
    QVERIFY(!allow("danke"));
    QVERIFY(!allow("mon kharap"));

    // Contract cases: code-mixed rejects, proper nouns allow, a single
    // foreign content word in an English frame allows (documented).
    QVERIFY(!allow("bro please help me amar phone hang korse"));
    QVERIFY(allow("I visited Ashuganj"));
    QVERIFY(allow("My friend Ami ate a mango at noon"));
    QVERIFY(allow("What is the weather in Ashuganj?"));
    QVERIFY(allow("I feel kharap today"));
    QVERIFY(!allow("amar mon kharap lagche"));

    // Non-English Latin-script sentences reject; English allows.
    QVERIFY(!allow("estoy muy triste hoy gracias"));
    QVERIFY(!allow("je me sens tres triste aujourd hui"));
    QVERIFY(!allow("ich fuhle mich heute sehr traurig"));
    QVERIFY(!allow("saya sangat sedih hari ini"));
    QVERIFY(!allow("malungkot ako ngayon kaibigan"));
    QVERIFY(!allow("mujhe bahut udaas lag raha hai"));
    QVERIFY(!allow("ana taaban awi elnaharda"));
    QVERIFY(!allow("wo jintian hen nanguo"));
    QVERIFY(allow("I have been feeling anxious and cannot sleep tonight"));
    QVERIFY(allow("please give me some tips to calm down and relax"));
    QVERIFY(allow("I went for a walk in the park this morning"));

    // L1: non-Latin script and diacritics reject, loanwords allow.
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("আমার মন খুব খারাপ লাগছে")));
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("我今天很难过")));
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("estás muy triste hoy")));
    QVERIFY(!EnglishGate::isEnglish(QStringLiteral("je suis très triste")));
    QVERIFY(EnglishGate::isEnglish(QStringLiteral("I had coffee at the café today")));
    QVERIFY(EnglishGate::isEnglish(QStringLiteral("she is my fiancée and I feel happy")));
    QVERIFY(EnglishGate::isEnglish(QStringLiteral("the résumé looks good thank you")));

    // No word tokens: allow (companion replies in English).
    QVERIFY(allow("😢"));
    QVERIFY(allow("12345"));
    QVERIFY(allow("https://example.com/some/page"));
    QVERIFY(allow("@someone"));
    // URLs / mentions / numbers do not count against the ratio.
    QVERIFY(allow("please check https://example.com and help me sleep"));
    QVERIFY(allow("I slept 8 hours last night and feel great"));

    // Latency: warm up (asset load), then average well under 0.5 ms.
    QVERIFY(allow("I feel anxious today please help me calm down"));
    QElapsedTimer timer;
    timer.start();
    constexpr int kIterations = 2000;
    int allowed = 0;
    for (int i = 0; i < kIterations; ++i) {
        allowed += allow("I feel anxious today please help me calm down") ? 1 : 0;
        allowed += allow("amar mon kharap lagche ki korbo bolo") ? 1 : 0;
    }
    const double avgMs = static_cast<double>(timer.elapsed())
                         / (2.0 * kIterations);
    QCOMPARE(allowed, kIterations);
    qInfo("EnglishGate average latency: %.4f ms/call", avgMs);
    QVERIFY2(avgMs < 0.5, qPrintable(QString::number(avgMs)));
}
// ---- End slice A gate tests ----

QTEST_MAIN(TestAI)
#include "tst_ai.moc"
