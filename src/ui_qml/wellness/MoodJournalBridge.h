// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace moodboost {
class AIService;
class MoodRepository;
class SettingsRepository;
} // namespace moodboost

namespace moodboost::qml {

class MainBridge;

/// QML bridge for the Mood Journal page (MoodJournalPage.qml).
class MOODBOOST_QML_API MoodJournalBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QVariantList primaryMoods READ primaryMoods CONSTANT)
    Q_PROPERTY(QVariantList secondaryMoods READ secondaryMoods CONSTANT)
    Q_PROPERTY(QVariantList allMoods READ allMoods CONSTANT)
    Q_PROPERTY(QStringList moodChoices READ moodChoices CONSTANT)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(bool canReflect READ canReflect NOTIFY reflectionChanged)
    Q_PROPERTY(bool reflectionVisible READ reflectionVisible NOTIFY reflectionChanged)
    Q_PROPERTY(bool reflectionLoading READ reflectionLoading NOTIFY reflectionChanged)
    Q_PROPERTY(QString reflectionText READ reflectionText NOTIFY reflectionChanged)
    Q_PROPERTY(QString reflectionError READ reflectionError NOTIFY reflectionChanged)
    Q_PROPERTY(bool canSaveReflection READ canSaveReflection NOTIFY reflectionChanged)
    Q_PROPERTY(bool reflectionSaved READ reflectionSaved NOTIFY reflectionChanged)
    Q_PROPERTY(bool crisisDetected READ crisisDetected NOTIFY reflectionChanged)

public:
    explicit MoodJournalBridge(MainBridge* app, QObject* parent = nullptr);

    QVariantList primaryMoods() const { return m_primaryMoods; }
    QVariantList secondaryMoods() const { return m_secondaryMoods; }
    QVariantList allMoods() const { return m_allMoods; }
    QStringList moodChoices() const { return m_moodChoices; }
    QVariantList entries() const { return m_entries; }
    bool canReflect() const { return m_canReflect; }
    bool reflectionVisible() const { return m_reflectionVisible; }
    bool reflectionLoading() const { return m_reflectionLoading; }
    QString reflectionText() const { return m_reflectionText; }
    QString reflectionError() const { return m_reflectionError; }
    bool canSaveReflection() const
    {
        return !m_cleared && !m_reflectionLoading && !m_reflectionSaved
               && !m_pendingReflectionText.trimmed().isEmpty();
    }
    bool reflectionSaved() const { return m_reflectionSaved; }
    bool crisisDetected() const { return m_crisisDetected; }

    Q_INVOKABLE void refreshView();
    Q_INVOKABLE void saveEntry(const QString& moodKey, const QString& note);
    Q_INVOKABLE void reflect();
    Q_INVOKABLE void saveReflection();
    Q_INVOKABLE void dismissReflection();
    Q_INVOKABLE void editEntry(qint64 id, const QString& moodKey, const QString& note);
    Q_INVOKABLE void deleteEntry(qint64 id);
    Q_INVOKABLE void clearForLock();

signals:
    void entriesChanged();
    void reflectionChanged();
    void entrySaved();

private:
    void buildMoodLists();
    void ensureConnections();
    void reloadEntries();
    bool computeCanReflect() const;
    bool updateCanReflect();
    void onMoodsChanged();
    void onReflectionFinished(quint64 requestId, const QString& text, bool crisisInReply);
    void onReflectionFailed(quint64 requestId, const QString& errorMessage);
    void resetReflectionState();

    MainBridge* m_app = nullptr;

    QPointer<moodboost::MoodRepository> m_connectedMoodRepository;
    QPointer<moodboost::SettingsRepository> m_connectedSettingsRepository;
    QPointer<moodboost::AIService> m_connectedAiService;

    QVariantList m_primaryMoods;
    QVariantList m_secondaryMoods;
    QVariantList m_allMoods;
    QStringList m_moodChoices;
    QVariantList m_entries;

    qint64 m_lastLoggedEntryId = 0;
    quint64 m_pendingReflectionReqId = 0;
    QString m_pendingReflectionText;
    QString m_reflectionText;
    QString m_reflectionError;
    bool m_reflectionVisible = false;
    bool m_reflectionLoading = false;
    bool m_reflectionSaved = false;
    bool m_crisisDetected = false;
    bool m_canReflect = false;
    bool m_cleared = false;
};

} // namespace moodboost::qml
