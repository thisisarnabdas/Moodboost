// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/ChatModeration.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <mutex>

namespace moodboost {

namespace {

struct MethodListData {
    QStringList methodPhrases;
    QList<QRegularExpression> methodPatterns;
};

QString normalizeForMatch(const QString& input)
{
    const QString lower = input.normalized(QString::NormalizationForm_C).toLower();
    QString out;
    out.reserve(lower.size() + 2);
    bool pendingSpace = false;
    for (const QChar ch : lower) {
        const bool keep = ch.isLetterOrNumber()
                          || ch.category() == QChar::Mark_NonSpacing
                          || ch.category() == QChar::Mark_SpacingCombining
                          || ch.category() == QChar::Mark_Enclosing;
        if (keep) {
            if (pendingSpace && !out.isEmpty()) {
                out.append(QLatin1Char(' '));
            }
            pendingSpace = false;
            out.append(ch);
        } else {
            pendingSpace = true;
        }
    }
    return out.trimmed();
}

QString padded(const QString& normalized)
{
    if (normalized.isEmpty()) {
        return {};
    }
    return QStringLiteral(" ") + normalized + QLatin1Char(' ');
}

bool containsNormalizedPhrase(const QString& normalizedText, const QString& normalizedPhrase)
{
    if (normalizedPhrase.isEmpty()) {
        return false;
    }
    return padded(normalizedText).contains(padded(normalizedPhrase), Qt::CaseSensitive);
}

const MethodListData& methodList()
{
    static std::once_flag loadOnce;
    static MethodListData data;
    std::call_once(loadOnce, []() {
        QFile file(QStringLiteral(":/ai/chat_moderation.json"));
        if (!file.open(QIODevice::ReadOnly)) {
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        const QJsonObject categories = doc.object().value(QStringLiteral("categories")).toObject();
        const QJsonObject methods = categories.value(QStringLiteral("self_harm_methods")).toObject();
        for (const char* language : {"en", "bn", "bn_romanized"}) {
            const QJsonArray arr = methods.value(QLatin1String(language)).toArray();
            for (const QJsonValue& value : arr) {
                const QString phrase = normalizeForMatch(value.toString());
                if (!phrase.isEmpty() && !data.methodPhrases.contains(phrase)) {
                    data.methodPhrases.append(phrase);
                }
            }
        }
        const QJsonArray patterns = doc.object().value(QStringLiteral("method_patterns")).toArray();
        for (const QJsonValue& value : patterns) {
            const QString pattern = value.toString().trimmed();
            if (pattern.isEmpty()) {
                continue;
            }
            QRegularExpression re(pattern, QRegularExpression::CaseInsensitiveOption);
            if (re.isValid()) {
                data.methodPatterns.append(std::move(re));
            }
        }
    });
    return data;
}

bool hasMethodPatternMatch(const MethodListData& data, const QString& text, const QString& norm)
{
    for (const QRegularExpression& re : data.methodPatterns) {
        if (re.match(text).hasMatch() || re.match(norm).hasMatch()) {
            return true;
        }
    }
    return false;
}

QMutex& storageMutex()
{
    static QMutex mutex;
    return mutex;
}

QString& storageDirOverride()
{
    static QString overrideDir;
    return overrideDir;
}

} // namespace

QString ChatModerationPolicy::categoryKey(ModerationCategory category)
{
    switch (category) {
    case ModerationCategory::Abuse:
        return QStringLiteral("abuse");
    case ModerationCategory::Sexual:
        return QStringLiteral("sexual");
    case ModerationCategory::Threat:
        return QStringLiteral("threat");
    case ModerationCategory::Spam:
        return QStringLiteral("spam");
    case ModerationCategory::SelfHarm:
        return QStringLiteral("self_harm");
    case ModerationCategory::None:
    default:
        return {};
    }
}

ModerationCategory ChatModerationPolicy::categoryFromKey(const QString& key)
{
    const QString clean = key.trimmed().toLower();
    if (clean == QLatin1String("abuse")) {
        return ModerationCategory::Abuse;
    }
    if (clean == QLatin1String("sexual")) {
        return ModerationCategory::Sexual;
    }
    if (clean == QLatin1String("threat")) {
        return ModerationCategory::Threat;
    }
    if (clean == QLatin1String("spam")) {
        return ModerationCategory::Spam;
    }
    if (clean == QLatin1String("self_harm")) {
        return ModerationCategory::SelfHarm;
    }
    return ModerationCategory::None;
}

bool ChatModerationPolicy::isValidLockCategoryKey(const QString& key)
{
    const QString clean = key.trimmed().toLower();
    return clean == QLatin1String("abuse") || clean == QLatin1String("sexual")
           || clean == QLatin1String("threat") || clean == QLatin1String("spam")
           || clean == QLatin1String("harmful");
}

bool ChatModerationPolicy::looksLikeMethodDetail(const QString& text)
{
    const QString norm = normalizeForMatch(text);
    if (norm.isEmpty()) {
        return false;
    }
    const MethodListData& data = methodList();
    for (const QString& phrase : data.methodPhrases) {
        if (containsNormalizedPhrase(norm, phrase)) {
            return true;
        }
    }
    return hasMethodPatternMatch(data, text, norm);
}

QString ChatModerationLockStore::storageFilePath()
{
    QMutexLocker<QMutex> locker(&storageMutex());
    const QString dir = storageDirOverride().isEmpty()
                            ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                            : storageDirOverride();
    return QDir(dir).filePath(QStringLiteral("chat_moderation_lock.json"));
}

ChatModerationLockInfo ChatModerationLockStore::read()
{
    ChatModerationLockInfo out;
    const QString path = storageFilePath();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return out;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return out;
    }
    const QJsonObject obj = doc.object();
    out.untilUtcMs = obj.value(QStringLiteral("until_ms")).toInteger(0);
    const QString category = obj.value(QStringLiteral("category")).toString().trimmed().toLower();
    out.categoryKey = ChatModerationPolicy::isValidLockCategoryKey(category) ? category : QString();
    if (out.untilUtcMs <= 0 || out.categoryKey.isEmpty()) {
        out.untilUtcMs = 0;
        out.categoryKey.clear();
    }
    return out;
}

bool ChatModerationLockStore::write(qint64 untilUtcMs, const QString& categoryKey)
{
    const QString cleanCategory = categoryKey.trimmed().toLower();
    if (untilUtcMs <= 0 || !ChatModerationPolicy::isValidLockCategoryKey(cleanCategory)) {
        return false;
    }
    const QString path = storageFilePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QJsonObject obj;
    obj.insert(QStringLiteral("until_ms"), untilUtcMs);
    obj.insert(QStringLiteral("category"), cleanCategory);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    return file.commit();
}

void ChatModerationLockStore::clear()
{
    const QString path = storageFilePath();
    QFile::remove(path);
}

void ChatModerationLockStore::setStorageDirectoryForTesting(const QString& directory)
{
    QMutexLocker<QMutex> locker(&storageMutex());
    storageDirOverride() = directory;
}

} // namespace moodboost
