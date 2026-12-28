// SPDX-License-Identifier: GPL-3.0-or-later
#include "AiCompanion.h"

#include "CompanionDownloader.h"
#include "CompanionModelManager.h"
#include "ai/EnglishGate.h"
#include "ai/EnglishGate.h"
#include "ai/PromptBuilder.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlEngine>

#include <algorithm>

namespace moodboost::companion {

namespace {

constexpr int kMaxReplyTokens = 400;
constexpr int kMaxStoredMessages = 100;

AIMessage makeMessage(const QString& role, const QString& content)
{
    AIMessage message;
    message.role = role;
    message.content = content;
    message.createdAt = QDateTime::currentMSecsSinceEpoch();
    return message;
}

} // namespace

AiCompanion::AiCompanion(QObject* parent)
    : AiCompanion(CompanionRuntimeOptions::fromDefaults(), parent)
{
}

AiCompanion::AiCompanion(const CompanionRuntimeOptions& options, QObject* parent)
    : QObject(parent)
    , m_options(options)
{
    setup();
}

void AiCompanion::setup()
{
    // Obsolete artifacts and any model folder that does not match the
    // current manifest can never be used again, so they are deleted
    // whenever found (also reclaims disk space up front).
    for (const QString& obsoletePath : m_options.obsoleteArtifactPaths()) {
        QFile::remove(obsoletePath);
    }
    if (m_options.isInstalled()) {
        m_status = Status::Ready;
        m_downloadProgress = 1.0;
    } else {
        // A final model folder that fails the current-manifest predicate
        // is an obsolete model: delete it instead of leaving it on disk.
        QDir(m_options.finalModelDir()).removeRecursively();
    }

    m_downloader = new CompanionDownloader(m_options, this);
    connect(m_downloader, &CompanionDownloader::progressChanged, this,
            &AiCompanion::onDownloadProgress);
    connect(m_downloader, &CompanionDownloader::verifying, this, &AiCompanion::onDownloadVerifying);
    connect(m_downloader, &CompanionDownloader::succeeded, this,
            &AiCompanion::onDownloadSucceeded);
    connect(m_downloader, &CompanionDownloader::failed, this, &AiCompanion::onDownloadFailed);
    connect(m_downloader, &CompanionDownloader::cancelled, this, &AiCompanion::onDownloadCancelled);
    connect(m_downloader, &CompanionDownloader::paused, this, &AiCompanion::onDownloadPaused);
    connect(m_downloader, &CompanionDownloader::resumed, this, &AiCompanion::onDownloadResumed);
    connect(m_downloader, &CompanionDownloader::waitingForNetwork, this,
            &AiCompanion::onDownloadWaitingForNetwork);

    // Shared single engine/model with the helper tasks. This class reports
    // download-state transitions to the manager; the manager owns the
    // worker thread, priority lanes and idle unload.
    m_manager = &CompanionModelManager::instance();
    m_manager->configure(m_options.finalModelDir(), m_options.isInstalled());
    connect(m_manager, &CompanionModelManager::partialText, this,
            &AiCompanion::onManagerPartial);
    connect(m_manager, &CompanionModelManager::completed, this,
            &AiCompanion::onManagerCompleted);
    connect(m_manager, &CompanionModelManager::failed, this,
            &AiCompanion::onManagerFailed);

    if (auto* guiApp = qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
        connect(guiApp, &QGuiApplication::applicationStateChanged, this,
                [this](Qt::ApplicationState state) {
                    if (state == Qt::ApplicationSuspended) {
                        if (m_generating) {
                            stopGeneration();
                        }
                        m_manager->unload();
                    }
                });
    }
}

AiCompanion::~AiCompanion()
{
    // Cancel only this chat job; the shared manager/model outlives us and
    // stays available to helper tasks (idle unload handles the rest).
    if (m_manager != nullptr && m_activeManagerJobId != 0) {
        m_manager->cancel(m_activeManagerJobId);
        m_activeManagerJobId = 0;
    }
}

AiCompanion* AiCompanion::create(QQmlEngine* engine, QJSEngine* scriptEngine)
{
    Q_UNUSED(engine);
    Q_UNUSED(scriptEngine);
    AiCompanion& singleton = instance();
    QQmlEngine::setObjectOwnership(&singleton, QQmlEngine::CppOwnership);
    return &singleton;
}

AiCompanion& AiCompanion::instance()
{
    static AiCompanion singleton;
    return singleton;
}

void AiCompanion::setStatus(Status status)
{
    if (m_status == status) {
        return;
    }
    m_status = status;
    // Keep the shared manager's download-state tracking in sync so helper
    // tasks and chat agree on whether the one model can run.
    if (m_manager != nullptr) {
        switch (status) {
        case Status::Ready:
            m_manager->setDownloadState(CompanionModelManager::DownloadState::Installed);
            break;
        case Status::Downloading:
        case Status::Verifying:
        case Status::Paused:
        case Status::WaitingForNetwork:
            m_manager->setDownloadState(CompanionModelManager::DownloadState::Downloading);
            break;
        case Status::NotDownloaded:
        case Status::Error:
            m_manager->setDownloadState(CompanionModelManager::DownloadState::NotInstalled);
            break;
        }
    }
    emit statusChanged();
}

void AiCompanion::setDownloadProgress(double progress)
{
    progress = std::clamp(progress, 0.0, 1.0);
    if (m_downloadProgress == progress) {
        return;
    }
    m_downloadProgress = progress;
    emit downloadProgressChanged();
}

void AiCompanion::setErrorMessage(const QString& message)
{
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    emit errorMessageChanged();
}

void AiCompanion::setGenerating(bool generating)
{
    if (m_generating == generating) {
        return;
    }
    m_generating = generating;
    emit generatingChanged();
}

QString AiCompanion::genericDownloadError(CompanionError error) const
{
    if (error == CompanionError::DiskSpace) {
        return tr("Not enough storage space to download.");
    }
    if (error == CompanionError::Network) {
        return tr("Download interrupted. Check your connection and try again; "
                  "it will continue where it left off.");
    }
    return tr("Download failed. Please try again.");
}

void AiCompanion::startDownload()
{
    if (m_status == Status::Downloading || m_status == Status::Verifying
        || m_status == Status::Ready) {
        return;
    }
    if (m_downloader == nullptr || !m_options.isValid()) {
        setErrorMessage(genericDownloadError(CompanionError::Storage));
        setStatus(Status::Error);
        return;
    }
    setErrorMessage(QString());
    // Progress is preserved: a resumable partial download continues from
    // where it left off instead of visually restarting at zero.
    setStatus(Status::Downloading);
    m_downloader->start();
}

void AiCompanion::cancelDownload()
{
    if (m_status != Status::Downloading && m_status != Status::Verifying
        && m_status != Status::Paused && m_status != Status::WaitingForNetwork) {
        return;
    }
    if (m_downloader != nullptr && m_downloader->isActive()) {
        m_downloader->cancel();
        return;
    }
    onDownloadCancelled();
}

void AiCompanion::deleteModel()
{
    if (m_generating) {
        stopGeneration();
    }
    if (m_downloader != nullptr && m_downloader->isActive()) {
        m_downloader->cancel(); // Emits cancelled; final state set below.
    }
    // Unload the shared model before deleting so no mapped model file
    // blocks removal (notably on Windows). Blocking is safe here: the
    // engine lives on the manager's worker thread and stopGeneration()
    // already cancelled any in-flight chat.
    if (m_manager != nullptr) {
        m_manager->unloadBlocking();
        m_manager->setDownloadState(CompanionModelManager::DownloadState::NotInstalled);
    }
    QDir(m_options.finalModelDir()).removeRecursively();
    QDir(m_options.stagingModelDir()).removeRecursively();
    for (const QString& obsoletePath : m_options.obsoleteArtifactPaths()) {
        QFile::remove(obsoletePath);
    }
    setErrorMessage(QString());
    setDownloadProgress(0.0);
    setStatus(Status::NotDownloaded);
}

void AiCompanion::pauseDownload()
{
    if (m_status != Status::Downloading && m_status != Status::WaitingForNetwork) {
        return;
    }
    if (m_downloader != nullptr) {
        m_downloader->pause();
    }
}

void AiCompanion::resumeDownload()
{
    if (m_status != Status::Paused && m_status != Status::WaitingForNetwork) {
        return;
    }
    setErrorMessage(QString());
    setStatus(Status::Downloading);
    if (m_downloader != nullptr) {
        m_downloader->resume();
    }
}

void AiCompanion::onDownloadProgress(qint64 received, qint64 total)
{
    if (m_status == Status::Error) {
        return;
    }
    // Per-file verification flips status to Verifying mid-download; the
    // next file's progress flips it back until the manifest completes.
    if (m_status == Status::Verifying && received < total) {
        setStatus(Status::Downloading);
    }
    setDownloadProgress(total > 0 ? static_cast<double>(received) / static_cast<double>(total)
                                  : 0.0);
}

void AiCompanion::onDownloadVerifying()
{
    setDownloadProgress(1.0);
    setStatus(Status::Verifying);
}

void AiCompanion::onDownloadSucceeded(const QString& finalPath)
{
    Q_UNUSED(finalPath);
    setDownloadProgress(1.0);
    setErrorMessage(QString());
    setStatus(Status::Ready);
}

void AiCompanion::onDownloadFailed(CompanionError error)
{
    // Keep progress: the partial download is resumable on the next attempt.
    setErrorMessage(genericDownloadError(error));
    setStatus(Status::Error);
}

void AiCompanion::onDownloadCancelled()
{
    // Keep progress: cancel keeps the partial file for a later resume.
    setErrorMessage(QString());
    setStatus(Status::NotDownloaded);
}

void AiCompanion::onDownloadPaused()
{
    setStatus(Status::Paused);
}

void AiCompanion::onDownloadResumed()
{
    if (m_status == Status::Paused || m_status == Status::WaitingForNetwork) {
        setStatus(Status::Downloading);
    }
}

void AiCompanion::onDownloadWaitingForNetwork()
{
    if (m_status == Status::Downloading) {
        setStatus(Status::WaitingForNetwork);
    }
}

void AiCompanion::pruneHistory()
{
    while (m_history.size() > static_cast<std::size_t>(kMaxStoredMessages)) {
        m_history.erase(m_history.begin());
    }
}

void AiCompanion::sendMessage(const QString& userText)
{
    if (m_status != Status::Ready || m_generating || m_manager == nullptr) {
        return;
    }
    const QString clean = userText.trimmed();
    if (clean.isEmpty()) {
        return;
    }

    // Crisis detection runs first, in every language, before the
    // English-only companion gate below.
    const bool userCrisis = m_safetyFilter.detectCrisis(clean);
    if (!EnglishGate::isEnglish(clean)) {
        // English-only companion: the model does not run for non-English
        // input. Crisis input still gets the safety response and flag.
        const QString notice = PromptBuilder::sanitizeModelOutput(
                                   userCrisis ? m_safetyFilter.safeFallbackMessage()
                                              : EnglishGate::englishOnlyNotice())
                                   .trimmed();
        m_history.push_back(makeMessage(QStringLiteral("user"), clean));
        pruneHistory();
        m_history.push_back(makeMessage(QStringLiteral("assistant"), notice));
        pruneHistory();
        m_pendingUserCrisis = userCrisis;
        m_lastResponseText = notice;
        m_lastResponseCrisis = userCrisis;
        m_emittedVisible = notice;
        m_currentVisible.clear();
        emit tokenReceived(notice);
        emit responseFinished();
        return;
    }
    const QString systemPrompt = PromptBuilder::buildCompanionSystemPrompt(m_latestMoodLabel, userCrisis);
    const QString prompt = PromptBuilder::buildTrimmedCompanionPromptFromVector(
        systemPrompt, m_history, clean, m_manager->contextSize(), kMaxReplyTokens);

    m_history.push_back(makeMessage(QStringLiteral("user"), clean));
    pruneHistory();
    m_pendingUserCrisis = userCrisis;
    m_lastResponseCrisis = false;
    m_lastResponseText.clear();
    m_emittedVisible.clear();
    m_currentVisible.clear();
    setGenerating(true);
    // High lane: interrupts any in-flight helper task; the manager parks
    // and re-runs it after this chat. History is inside the prompt, so a
    // lane switch never needs (or leaks) engine-side chat state.
    m_activeManagerJobId = m_manager->submit(CompanionModelManager::Lane::Chat, prompt,
                                             GenerationParams::chat());
}

void AiCompanion::onManagerPartial(quint64 jobId, const QString& rawGenerated)
{
    if (jobId != m_activeManagerJobId || !m_generating) {
        return;
    }
    const QString visible = PromptBuilder::sanitizeModelOutput(rawGenerated).trimmed();
    if (visible.isEmpty()) {
        return;
    }
    QString delta;
    if (visible.startsWith(m_emittedVisible)) {
        delta = visible.mid(m_emittedVisible.size());
    } else {
        qsizetype common = 0;
        while (common < visible.size() && common < m_emittedVisible.size()
               && visible.at(common) == m_emittedVisible.at(common)) {
            ++common;
        }
        delta = visible.mid(common);
    }
    m_currentVisible = visible;
    if (!delta.isEmpty()) {
        m_emittedVisible += delta;
        emit tokenReceived(delta);
    }
}

void AiCompanion::onManagerCompleted(quint64 jobId, const QString& rawGenerated, bool cancelled)
{
    if (jobId != m_activeManagerJobId || !m_generating) {
        return;
    }
    const FilteredOutputResult filtered = m_safetyFilter.filterModelOutput(rawGenerated);
    QString finalText = filtered.text;
    if (finalText.trimmed().isEmpty()) {
        finalText = cancelled ? m_currentVisible : m_safetyFilter.safeFallbackMessage();
    }
    finalText = PromptBuilder::sanitizeModelOutput(finalText).trimmed();
    m_lastResponseText = finalText;
    m_lastResponseCrisis = m_pendingUserCrisis || filtered.crisisDetected;

    if (!finalText.isEmpty()) {
        m_history.push_back(makeMessage(QStringLiteral("assistant"), finalText));
        pruneHistory();
        if (finalText.startsWith(m_emittedVisible) && finalText.size() > m_emittedVisible.size()) {
            const QString suffix = finalText.mid(m_emittedVisible.size());
            m_emittedVisible = finalText;
            emit tokenReceived(suffix);
        } else {
            m_emittedVisible = finalText;
        }
    }

    m_activeManagerJobId = 0;
    m_currentVisible.clear();
    setGenerating(false);
    emit responseFinished();
}

void AiCompanion::onManagerFailed(quint64 jobId, const QString& genericMessage)
{
    if (jobId != m_activeManagerJobId || !m_generating) {
        return;
    }
    const QString fallback = PromptBuilder::sanitizeModelOutput(
                                 genericMessage.isEmpty()
                                     ? tr("Unable to respond right now. Please try again.")
                                     : genericMessage)
                                 .trimmed();
    m_lastResponseText = fallback;
    m_lastResponseCrisis = m_pendingUserCrisis;
    m_emittedVisible = fallback;
    emit tokenReceived(fallback);
    m_activeManagerJobId = 0;
    m_currentVisible.clear();
    setGenerating(false);
    emit responseFinished();
}

void AiCompanion::stopGeneration()
{
    if (!m_generating) {
        return;
    }
    if (m_manager != nullptr && m_activeManagerJobId != 0) {
        m_manager->cancel(m_activeManagerJobId);
    }
    const QString partial = PromptBuilder::sanitizeModelOutput(m_currentVisible).trimmed();
    if (!partial.isEmpty()) {
        m_history.push_back(makeMessage(QStringLiteral("assistant"), partial));
        pruneHistory();
    }
    m_lastResponseText = partial;
    m_lastResponseCrisis = m_pendingUserCrisis || m_safetyFilter.detectCrisis(partial);
    m_activeManagerJobId = 0;
    m_emittedVisible = partial;
    m_currentVisible.clear();
    setGenerating(false);
    emit responseFinished();
}

void AiCompanion::resetConversation()
{
    if (m_generating) {
        stopGeneration();
    }
    m_history.clear();
    m_lastResponseText.clear();
    m_lastResponseCrisis = false;
    m_emittedVisible.clear();
    m_currentVisible.clear();
}

void AiCompanion::loadHistory(const std::vector<AIMessage>& history)
{
    if (m_generating) {
        stopGeneration();
    }
    m_history = history;
    pruneHistory();
    m_lastResponseText.clear();
    m_lastResponseCrisis = false;
    m_emittedVisible.clear();
    m_currentVisible.clear();
}

void AiCompanion::setLatestMoodLabel(const QString& moodLabel)
{
    m_latestMoodLabel = moodLabel.trimmed();
}

void AiCompanion::unloadForLock()
{
    resetConversation();
    if (m_manager != nullptr) {
        m_manager->unload();
    }
}

void AiCompanion::setStateForTesting(Status status, const QString& errorMessage)
{
    setErrorMessage(errorMessage);
    setDownloadProgress(status == Status::Ready ? 1.0 : 0.0);
    setStatus(status);
}


} // namespace moodboost::companion
