// SPDX-License-Identifier: GPL-3.0-or-later
#include "wellness/MoodJournalBridge.h"
#include "core/MainBridge.h"

#include "ai/AIService.h"
#include "core/Types.h"
#include "repositories/MoodRepository.h"
#include "repositories/SettingsRepository.h"

#include <QVariantMap>

namespace moodboost::qml {

namespace {

QVariantMap journalMoodMap(const moodboost::MoodDefinition& def)
{
    QVariantMap map;
    map.insert(QStringLiteral("key"), def.key);
    map.insert(QStringLiteral("label"), def.label);
    map.insert(QStringLiteral("emoji"), def.emoji);
    map.insert(QStringLiteral("valence"), def.valence);
    map.insert(QStringLiteral("primary"), def.primary);
    map.insert(QStringLiteral("display"), def.emoji + QStringLiteral("  ") + def.label);
    return map;
}

QVariantList buildJournalEntries(const QVector<moodboost::MoodEntry>& entries)
{
    QVariantList result;
    result.reserve(entries.size());
    for (const moodboost::MoodEntry& entry : entries) {
        const auto def = moodboost::findMoodDefinition(entry.moodKey);
        QVariantMap map;
        map.insert(QStringLiteral("id"), entry.id);
        map.insert(QStringLiteral("moodKey"), entry.moodKey);
        map.insert(QStringLiteral("label"), def ? def->label : entry.moodKey);
        map.insert(QStringLiteral("emoji"), def ? def->emoji : QStringLiteral("🙂"));
        map.insert(QStringLiteral("valence"), entry.valence);
        map.insert(QStringLiteral("note"), entry.note);
        map.insert(QStringLiteral("reflection"), entry.reflection);
        map.insert(QStringLiteral("createdAt"), entry.createdAt);
        map.insert(QStringLiteral("dateTimeText"),
                   entry.localDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
        result.append(map);
    }
    return result;
}

} // namespace

MoodJournalBridge::MoodJournalBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
    buildMoodLists();
    ensureConnections();
}

void MoodJournalBridge::buildMoodLists()
{
    for (const moodboost::MoodDefinition& def : moodboost::allMoodDefinitions()) {
        const QVariantMap map = journalMoodMap(def);
        m_allMoods.append(map);
        if (def.primary) {
            m_primaryMoods.append(map);
        } else {
            m_secondaryMoods.append(map);
        }
        m_moodChoices.append(map.value(QStringLiteral("display")).toString());
    }
}

void MoodJournalBridge::ensureConnections()
{
    if (!m_app) {
        return;
    }

    moodboost::MoodRepository* moodRepo = m_app->moodRepository();
    if (m_connectedMoodRepository.data() != moodRepo) {
        if (m_connectedMoodRepository) {
            QObject::disconnect(m_connectedMoodRepository.data(), nullptr, this, nullptr);
        }
        m_connectedMoodRepository = moodRepo;
        if (moodRepo) {
            connect(moodRepo, &moodboost::MoodRepository::moodsChanged, this,
                    [this]() { onMoodsChanged(); });
        }
    }

    moodboost::SettingsRepository* settingsRepo = m_app->settingsRepository();
    if (m_connectedSettingsRepository.data() != settingsRepo) {
        if (m_connectedSettingsRepository) {
            QObject::disconnect(m_connectedSettingsRepository.data(), nullptr, this, nullptr);
        }
        m_connectedSettingsRepository = settingsRepo;
        if (settingsRepo) {
            connect(settingsRepo, &moodboost::SettingsRepository::settingChanged, this,
                    [this](const QString& key) {
                        if (m_cleared || key != QStringLiteral("ai_enabled")) {
                            return;
                        }
                        if (updateCanReflect()) {
                            emit reflectionChanged();
                        }
                    });
        }
    }

    moodboost::AIService* aiService = m_app->aiService();
    if (m_connectedAiService.data() != aiService) {
        if (m_connectedAiService) {
            QObject::disconnect(m_connectedAiService.data(), nullptr, this, nullptr);
        }
        m_connectedAiService = aiService;
        if (aiService) {
            connect(aiService, &moodboost::AIService::reflectionFinished, this,
                    [this](quint64 requestId, const QString& text, bool crisisInReply) {
                        onReflectionFinished(requestId, text, crisisInReply);
                    });
            connect(aiService, &moodboost::AIService::requestFailed, this,
                    [this](quint64 requestId, const QString& errorMessage) {
                        onReflectionFailed(requestId, errorMessage);
                    });
        }
    }
}

void MoodJournalBridge::reloadEntries()
{
    if (!m_app) {
        m_entries.clear();
        return;
    }
    if (auto* repo = m_app->moodRepository()) {
        m_entries = buildJournalEntries(repo->fetchAll());
    } else {
        m_entries.clear();
    }
}

bool MoodJournalBridge::computeCanReflect() const
{
    if (m_cleared || !m_app || m_lastLoggedEntryId <= 0) {
        return false;
    }
    auto* repo = m_app->moodRepository();
    auto* settingsRepo = m_app->settingsRepository();
    auto* aiService = m_app->aiService();
    if (!repo || !settingsRepo || !settingsRepo->aiEnabled() || !aiService
        || !aiService->isModelReadyOnDisk()) {
        return false;
    }
    const auto entry = repo->findById(m_lastLoggedEntryId);
    return entry.has_value() && !entry->note.trimmed().isEmpty();
}

bool MoodJournalBridge::updateCanReflect()
{
    const bool next = computeCanReflect();
    if (next == m_canReflect) {
        return false;
    }
    m_canReflect = next;
    return true;
}

void MoodJournalBridge::onMoodsChanged()
{
    if (m_cleared) {
        return;
    }
    reloadEntries();
    emit entriesChanged();
    if (updateCanReflect()) {
        emit reflectionChanged();
    }
}

void MoodJournalBridge::refreshView()
{
    if (!m_app || !m_app->moodRepository()) {
        return;
    }
    m_cleared = false;
    ensureConnections();
    reloadEntries();
    updateCanReflect();
    emit entriesChanged();
    emit reflectionChanged();
}

void MoodJournalBridge::saveEntry(const QString& moodKey, const QString& note)
{
    if (!m_app) {
        return;
    }
    auto* repo = m_app->moodRepository();
    if (!repo) {
        return;
    }
    const auto def = moodboost::findMoodDefinition(moodKey);
    if (!def) {
        return;
    }

    m_cleared = false;
    ensureConnections();

    moodboost::MoodEntry entry;
    entry.moodKey = moodKey;
    entry.valence = def->valence;
    entry.note = note.trimmed();
    entry.createdAt = moodboost::currentUtcMs();
    entry.tzOffsetMin = moodboost::currentTzOffsetMinutes();

    const qint64 id = repo->insert(entry);
    if (id <= 0) {
        return;
    }

    m_lastLoggedEntryId = id;
    resetReflectionState();
    reloadEntries();
    updateCanReflect();
    emit entriesChanged();
    emit reflectionChanged();
    emit entrySaved();
}

void MoodJournalBridge::reflect()
{
    if (!m_app || m_reflectionLoading) {
        return;
    }
    auto* repo = m_app->moodRepository();
    auto* aiService = m_app->aiService();
    if (!repo || !aiService || m_lastLoggedEntryId <= 0) {
        return;
    }
    const auto entry = repo->findById(m_lastLoggedEntryId);
    if (!entry.has_value() || entry->note.trimmed().isEmpty()) {
        return;
    }

    m_crisisDetected = aiService->safetyFilter().detectCrisis(entry->note);
    m_pendingReflectionText.clear();
    m_reflectionText.clear();
    m_reflectionError.clear();
    m_reflectionSaved = false;
    m_reflectionLoading = true;
    m_reflectionVisible = true;
    emit reflectionChanged();

    m_pendingReflectionReqId = aiService->requestReflection(entry->note, QStringLiteral("mood"));
    if (m_pendingReflectionReqId == 0) {
        m_reflectionLoading = false;
        emit reflectionChanged();
    }
}

void MoodJournalBridge::onReflectionFinished(quint64 requestId,
                                             const QString& text,
                                             bool crisisInReply)
{
    if (m_cleared || m_pendingReflectionReqId == 0
        || requestId != m_pendingReflectionReqId) {
        return;
    }
    m_pendingReflectionReqId = 0;
    m_pendingReflectionText = text;
    m_reflectionText = text;
    m_reflectionError.clear();
    m_reflectionLoading = false;
    m_reflectionSaved = false;
    m_crisisDetected = crisisInReply;
    emit reflectionChanged();
}

void MoodJournalBridge::onReflectionFailed(quint64 requestId, const QString& errorMessage)
{
    if (m_cleared || m_pendingReflectionReqId == 0
        || requestId != m_pendingReflectionReqId) {
        return;
    }
    m_pendingReflectionReqId = 0;
    m_pendingReflectionText.clear();
    m_reflectionText.clear();
    m_reflectionError = errorMessage;
    m_reflectionLoading = false;
    m_reflectionSaved = false;
    emit reflectionChanged();
}

void MoodJournalBridge::resetReflectionState()
{
    m_pendingReflectionReqId = 0;
    m_pendingReflectionText.clear();
    m_reflectionText.clear();
    m_reflectionError.clear();
    m_reflectionVisible = false;
    m_reflectionLoading = false;
    m_reflectionSaved = false;
    m_crisisDetected = false;
}

void MoodJournalBridge::saveReflection()
{
    if (!m_app || m_reflectionSaved) {
        return;
    }
    auto* repo = m_app->moodRepository();
    if (!repo || m_lastLoggedEntryId <= 0 || m_pendingReflectionText.trimmed().isEmpty()) {
        return;
    }
    if (repo->saveReflection(m_lastLoggedEntryId, m_pendingReflectionText)) {
        m_reflectionSaved = true;
        emit reflectionChanged();
    }
}

void MoodJournalBridge::dismissReflection()
{
    m_reflectionVisible = false;
    m_pendingReflectionText.clear();
    // Ignore any in-flight reply for a dismissed reflection.
    m_pendingReflectionReqId = 0;
    m_reflectionLoading = false;
    emit reflectionChanged();
}

void MoodJournalBridge::editEntry(qint64 id, const QString& moodKey, const QString& note)
{
    if (!m_app) {
        return;
    }
    auto* repo = m_app->moodRepository();
    if (!repo) {
        return;
    }
    const auto def = moodboost::findMoodDefinition(moodKey);
    if (!def) {
        return;
    }

    m_cleared = false;
    ensureConnections();
    repo->update(id, moodKey, def->valence, note.trimmed());

    if (id == m_lastLoggedEntryId) {
        updateCanReflect();
        if (!m_canReflect && !m_reflectionLoading) {
            m_reflectionVisible = false;
            m_pendingReflectionText.clear();
            m_pendingReflectionReqId = 0;
            m_crisisDetected = false;
        }
        emit reflectionChanged();
    }
}

void MoodJournalBridge::deleteEntry(qint64 id)
{
    if (!m_app) {
        return;
    }
    auto* repo = m_app->moodRepository();
    if (!repo) {
        return;
    }

    m_cleared = false;
    ensureConnections();
    repo->remove(id);

    if (id == m_lastLoggedEntryId) {
        m_lastLoggedEntryId = 0;
        resetReflectionState();
        updateCanReflect();
        emit reflectionChanged();
    }
}

void MoodJournalBridge::clearForLock()
{
    m_cleared = true;
    m_lastLoggedEntryId = 0;
    resetReflectionState();
    m_canReflect = false;
    m_entries.clear();
    emit entriesChanged();
    emit reflectionChanged();
}

} // namespace moodboost::qml
