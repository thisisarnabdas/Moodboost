// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "CompanionTypes.h"
#include "ai/SafetyFilter.h"
#include "core/Types.h"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <vector>

#if defined(COMPANION_QML_MODULE_LIBRARY)
#define COMPANION_API Q_DECL_EXPORT
#else
#define COMPANION_API Q_DECL_IMPORT
#endif

class QQmlEngine;
class QJSEngine;

namespace moodboost::companion {

class CompanionDownloader;
class CompanionModelManager;

/// QML singleton for the on-device chat companion. The public surface exposes
/// ONLY status, progress, error text and chat actions; all artifact details
/// stay private in C++. Inference runs on the shared CompanionModelManager
/// (one engine/model instance for chat and helper tasks, chat in the high
/// priority lane); this class owns the download gate and chat session
/// history, which is re-fed inside every chat prompt.
class COMPANION_API AiCompanion : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(Status status READ status NOTIFY statusChanged FINAL)
    Q_PROPERTY(double downloadProgress READ downloadProgress NOTIFY downloadProgressChanged FINAL)
    Q_PROPERTY(bool generating READ isGenerating NOTIFY generatingChanged FINAL)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged FINAL)

public:
    enum class Status : std::uint8_t {
        NotDownloaded = 0,
        Downloading = 1,
        Verifying = 2,
        Ready = 3,
        Error = 4,
        Paused = 5,
        WaitingForNetwork = 6
    };
    Q_ENUM(Status)

    explicit AiCompanion(QObject* parent = nullptr);
    explicit AiCompanion(const CompanionRuntimeOptions& options, QObject* parent = nullptr);
    ~AiCompanion() override;

    // QML singleton factory: one process-wide instance, owned by C++.
    static AiCompanion* create(QQmlEngine* engine, QJSEngine* scriptEngine);
    static AiCompanion& instance();

    [[nodiscard]] Status status() const noexcept { return m_status; }
    [[nodiscard]] double downloadProgress() const noexcept { return m_downloadProgress; }
    [[nodiscard]] bool isGenerating() const noexcept { return m_generating; }
    [[nodiscard]] QString errorMessage() const { return m_errorMessage; }

    Q_INVOKABLE void startDownload();
    Q_INVOKABLE void cancelDownload();
    // Removes the installed model folder, any staged partial download,
    // and pre-MNN leftovers; status returns to NotDownloaded. No QML
    // surface binds this yet; it exists so a future settings control
    // needs no further C++ change.
    Q_INVOKABLE void deleteModel();
    Q_INVOKABLE void pauseDownload();
    Q_INVOKABLE void resumeDownload();
    Q_INVOKABLE void sendMessage(const QString& userText);
    Q_INVOKABLE void stopGeneration();
    Q_INVOKABLE void resetConversation();

    // C++-only helpers used by CompanionBridge (not exposed to QML).
    void loadHistory(const std::vector<AIMessage>& history);
    void setLatestMoodLabel(const QString& moodLabel);
    [[nodiscard]] QString lastResponseText() const { return m_lastResponseText; }
    // Shared installed predicate (marker + exact manifest sizes).
    [[nodiscard]] bool isModelInstalled() const { return m_options.isInstalled(); }
    [[nodiscard]] bool lastResponseCrisis() const noexcept { return m_lastResponseCrisis; }
    void unloadForLock();
    // C++ tests only: drive status/error transitions without network I/O.
    void setStateForTesting(Status status, const QString& errorMessage = {});

signals:
    void statusChanged();
    void downloadProgressChanged();
    void generatingChanged();
    void errorMessageChanged();
    void tokenReceived(const QString& chunk);
    void responseFinished();

private:
    void setup();
    void setStatus(Status status);
    void setDownloadProgress(double progress);
    void setErrorMessage(const QString& message);
    void setGenerating(bool generating);
    void onDownloadProgress(qint64 received, qint64 total);
    void onDownloadVerifying();
    void onDownloadSucceeded(const QString& finalPath);
    void onDownloadFailed(CompanionError error);
    void onDownloadCancelled();
    void onDownloadPaused();
    void onDownloadResumed();
    void onDownloadWaitingForNetwork();
    void onManagerPartial(quint64 jobId, const QString& rawGenerated);
    void onManagerCompleted(quint64 jobId, const QString& rawGenerated, bool cancelled);
    void onManagerFailed(quint64 jobId, const QString& genericMessage);
    void pruneHistory();
    [[nodiscard]] QString genericDownloadError(CompanionError error) const;

    CompanionRuntimeOptions m_options;
    CompanionDownloader* m_downloader = nullptr;
    CompanionModelManager* m_manager = nullptr;

    Status m_status = Status::NotDownloaded;
    double m_downloadProgress = 0.0;
    bool m_generating = false;
    QString m_errorMessage;

    std::vector<AIMessage> m_history;
    QString m_latestMoodLabel;
    QString m_emittedVisible;
    QString m_currentVisible;
    QString m_lastResponseText;
    bool m_lastResponseCrisis = false;
    bool m_pendingUserCrisis = false;
    quint64 m_activeManagerJobId = 0;
    SafetyFilter m_safetyFilter;
};

} // namespace moodboost::companion
