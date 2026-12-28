// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/GratitudeBridge.h"

#include "ai/AIService.h"
#include "core/Types.h"
#include "games/logic/GratitudeLogic.h"
#include "repositories/GratitudeRepository.h"
#include "repositories/SettingsRepository.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QVariantMap>

namespace moodboost::qml {

GratitudeBridge::GratitudeBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app) {
    m_prompts = GratitudeLogic::loadPrompts();
    if (!m_prompts.isEmpty()) {
        m_promptIndex = GratitudeLogic::initialPromptIndex(m_prompts.size());
        m_promptText = m_prompts.at(m_promptIndex);
    }

    m_tickTimer.setInterval(1000);
    connect(&m_tickTimer, &QTimer::timeout, this, &GratitudeBridge::onTick);

    // Services are null until the vault is unlocked; refresh() starts the
    // session timer once repositories are available.
    reloadHistory();
}

void GratitudeBridge::setDraftText(const QString& text) {
    if (m_draftText == text) {
        return;
    }
    m_draftText = text;
    emit draftTextChanged();
}

void GratitudeBridge::unbindServices() {
    for (const QMetaObject::Connection& c : m_connections) {
        QObject::disconnect(c);
    }
    m_connections.clear();
}

void GratitudeBridge::bindServices() {
    unbindServices();
    if (!m_app) {
        m_aiEnabled = false;
        return;
    }

    if (auto* settings = m_app->settingsRepository()) {
        m_connections.push_back(connect(settings, &SettingsRepository::settingChanged,
                                        this, &GratitudeBridge::onSettingChanged));
        m_aiEnabled = settings->aiEnabled();
    } else {
        m_aiEnabled = false;
    }

    if (auto* ai = m_app->aiService()) {
        m_connections.push_back(connect(ai, &AIService::reflectionFinished,
                                        this, &GratitudeBridge::onReflectionFinished));
        m_connections.push_back(connect(ai, &AIService::requestFailed,
                                        this, &GratitudeBridge::onRequestFailed));
    }
}

void GratitudeBridge::refresh() {
    bindServices();
    if (!m_sessionActive && m_app && m_app->settingsRepository()) {
        m_sessionElapsed.start();
        m_sessionSeconds = 0;
        m_sessionActive = true;
        m_tickTimer.start();
        emit sessionChanged();
    }
    reloadHistory();
}

void GratitudeBridge::onSettingChanged(const QString& key) {
    if (key != QStringLiteral("ai_enabled")) {
        return;
    }
    bool enabled = false;
    if (m_app) {
        if (auto* settings = m_app->settingsRepository()) {
            enabled = settings->aiEnabled();
        }
    }
    if (m_aiEnabled != enabled) {
        m_aiEnabled = enabled;
        emit changed();
    }
}

void GratitudeBridge::onTick() {
    if (!m_sessionElapsed.isValid()) {
        return;
    }
    const int sec = static_cast<int>(m_sessionElapsed.elapsed() / 1000);
    if (sec != m_sessionSeconds) {
        m_sessionSeconds = sec;
        emit sessionChanged();
    }
}

void GratitudeBridge::reloadHistory() {
    if (m_app) {
        if (auto* settings = m_app->settingsRepository()) {
            m_aiEnabled = settings->aiEnabled();
        } else {
            m_aiEnabled = false;
        }
    } else {
        m_aiEnabled = false;
    }

    m_history.clear();
    if (m_app) {
        if (auto* repo = m_app->gratitudeRepository()) {
            const QVector<GratitudeEntry> entries = repo->fetchAll(100);
            m_history.reserve(entries.size());
            for (const GratitudeEntry& e : entries) {
                QVariantMap item;
                item.insert(QStringLiteral("id"), e.id);
                item.insert(QStringLiteral("dateText"),
                            utcMsToLocalDateTime(e.createdAt, e.tzOffsetMin).toString(QStringLiteral("yyyy-MM-dd HH:mm")));
                item.insert(QStringLiteral("prompt"), e.prompt);
                item.insert(QStringLiteral("response"), e.response);
                item.insert(QStringLiteral("reflection"), e.reflection.trimmed());
                item.insert(QStringLiteral("summary"), GratitudeLogic::formatHistorySummary(e));
                m_history.push_back(item);
            }
        }
    }
    emit changed();
}

void GratitudeBridge::nextPrompt() {
    if (m_prompts.isEmpty()) {
        return;
    }
    m_promptIndex = GratitudeLogic::nextPromptIndex(m_promptIndex, m_prompts.size());
    m_promptText = m_prompts.at(m_promptIndex);
    emit changed();
}

void GratitudeBridge::saveEntry() {
    const QString text = m_draftText.trimmed();
    if (text.isEmpty() || !m_app) {
        return;
    }
    auto* repo = m_app->gratitudeRepository();
    if (!repo) {
        return;
    }

    GratitudeEntry entry;
    entry.prompt = m_promptText;
    entry.response = text;
    entry.durationSec = m_sessionElapsed.isValid() ? static_cast<int>(m_sessionElapsed.elapsed() / 1000) : 0;
    entry.createdAt = currentUtcMs();
    entry.tzOffsetMin = currentTzOffsetMinutes();

    m_lastSavedEntryId = repo->insert(entry);
    m_draftText.clear();
    emit draftTextChanged();
    m_sessionElapsed.restart();
    m_sessionSeconds = 0;
    emit sessionChanged();

    if (m_reflectionVisible && !m_latestReflectionText.isEmpty() && m_lastSavedEntryId > 0) {
        m_reflectionSaveVisible = true;
    }

    reloadHistory();
}

void GratitudeBridge::requestReflection() {
    if (!m_app) {
        return;
    }
    auto* ai = m_app->aiService();
    auto* settings = m_app->settingsRepository();
    if (!ai || !(settings && settings->aiEnabled())) {
        return;
    }

    QString noteText = m_draftText.trimmed();
    if (noteText.isEmpty() && m_lastSavedEntryId > 0) {
        if (auto* repo = m_app->gratitudeRepository()) {
            if (auto saved = repo->findById(m_lastSavedEntryId)) {
                noteText = saved->response.trimmed();
            }
        }
    }
    if (noteText.isEmpty()) {
        m_reflectionText = QCoreApplication::translate(
            "GratitudeJournalWidget", "Write or save a gratitude note first so I can reflect on it.");
        m_reflectionSaveVisible = false;
        m_reflectionVisible = true;
        m_crisisDetected = false;
        emit changed();
        return;
    }

    if (!ai->isModelReadyOnDisk()) {
        m_reflectionText = QCoreApplication::translate(
            "GratitudeJournalWidget", "Download an AI model in Settings to use local reflections.");
        m_reflectionSaveVisible = false;
        m_reflectionVisible = true;
        m_crisisDetected = false;
        emit changed();
        return;
    }

    m_reflecting = true;
    m_crisisDetected = false;
    emit changed();
    m_pendingAiReqId = ai->requestReflection(noteText, QStringLiteral("gratitude"));
    if (m_pendingAiReqId == 0) {
        m_reflecting = false;
        emit changed();
    }
}

void GratitudeBridge::onReflectionFinished(quint64 requestId, const QString& reflectionText, bool crisisDetected) {
    if (requestId != m_pendingAiReqId) {
        return;
    }
    m_pendingAiReqId = 0;
    m_reflecting = false;
    m_crisisDetected = crisisDetected;

    m_latestReflectionText = reflectionText.trimmed();
    m_reflectionText = m_latestReflectionText.isEmpty()
                           ? QCoreApplication::translate("GratitudeJournalWidget", "No reflection generated.")
                           : m_latestReflectionText;
    m_reflectionSaveVisible = (m_lastSavedEntryId > 0 && !m_latestReflectionText.isEmpty());
    m_reflectionSaveEnabled = true;
    m_reflectionSaved = false;
    m_reflectionVisible = true;
    emit changed();

    if (crisisDetected) {
        emit supportRequested();
    }
}

void GratitudeBridge::onRequestFailed(quint64 requestId, const QString& errorMessage) {
    if (requestId != m_pendingAiReqId) {
        return;
    }
    m_pendingAiReqId = 0;
    m_reflecting = false;
    m_latestReflectionText.clear();
    m_reflectionText = QCoreApplication::translate("GratitudeJournalWidget", "Unable to reflect right now: %1")
                           .arg(errorMessage);
    m_reflectionSaveVisible = false;
    m_reflectionVisible = true;
    m_crisisDetected = false;
    emit changed();
}

void GratitudeBridge::saveReflection() {
    if (!m_app) {
        return;
    }
    auto* repo = m_app->gratitudeRepository();
    if (!repo || m_lastSavedEntryId <= 0 || m_latestReflectionText.isEmpty()) {
        return;
    }
    if (repo->saveReflection(m_lastSavedEntryId, m_latestReflectionText)) {
        m_reflectionSaveEnabled = false;
        m_reflectionSaved = true;
        reloadHistory();
    }
}

void GratitudeBridge::dismissReflection() {
    if (!m_reflectionVisible && !m_crisisDetected) {
        return;
    }
    m_reflectionVisible = false;
    m_crisisDetected = false;
    emit changed();
}

void GratitudeBridge::clearForLock() {
    unbindServices();
    m_tickTimer.stop();
    m_sessionActive = false;
    m_sessionElapsed.invalidate();
    m_sessionSeconds = 0;
    m_pendingAiReqId = 0;
    m_lastSavedEntryId = 0;
    m_latestReflectionText.clear();
    m_draftText.clear();
    m_reflectionText.clear();
    m_reflectionVisible = false;
    m_reflectionSaveVisible = false;
    m_reflectionSaveEnabled = false;
    m_reflectionSaved = false;
    m_reflecting = false;
    m_crisisDetected = false;
    m_aiEnabled = false;
    m_history.clear();
    emit draftTextChanged();
    emit sessionChanged();
    emit changed();
}

} // namespace moodboost::qml
