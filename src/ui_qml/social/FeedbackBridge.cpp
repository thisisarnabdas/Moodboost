// SPDX-License-Identifier: GPL-3.0-or-later
#include "social/FeedbackBridge.h"

#include "core/Types.h"
#include "repositories/FeedbackRepository.h"
#include "core/MainBridge.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QIODevice>
#include <QSaveFile>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>

namespace moodboost::qml {

namespace {

QString trText(const char* text)
{
    return QCoreApplication::translate("FeedbackDialog", text);
}

} // namespace

FeedbackBridge::FeedbackBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
}

void FeedbackBridge::setStatus(const QString& message, bool isError)
{
    if (m_statusMessage == message && m_statusIsError == isError) {
        return;
    }
    m_statusMessage = message;
    m_statusIsError = isError;
    emit statusChanged();
}

void FeedbackBridge::reset()
{
    m_statusMessage.clear();
    m_statusIsError = false;
    emit statusChanged();
}

void FeedbackBridge::clearForLock()
{
    reset();
}

bool FeedbackBridge::saveFeedback(const QString& category, int rating, const QString& message)
{
    const QString msg = message.trimmed();
    if (msg.isEmpty()) {
        setStatus(trText("Empty Feedback") + QStringLiteral("\n") + trText("Please write a message before saving."), true);
        return false;
    }

    const int clampedRating = std::clamp(rating, 1, 5);
    if (m_app) {
        if (FeedbackRepository* repo = m_app->feedbackRepository()) {
            FeedbackEntry entry;
            entry.type = category;
            entry.rating = clampedRating;
            entry.message = msg;
            entry.createdAt = currentUtcMs();
            repo->insert(entry);
        }
    }

    setStatus(trText("Feedback Saved") + QStringLiteral("\n")
                  + trText("Thank you! Your feedback was saved to your encrypted vault."),
              false);
    return true;
}

void FeedbackBridge::exportPlaintext(const QString& filePath,
                                     const QString& category,
                                     int rating,
                                     const QString& draft)
{
    const QString path = filePath.trimmed();
    if (path.isEmpty()) {
        return;
    }

    QString content;
    if (m_app) {
        if (FeedbackRepository* repo = m_app->feedbackRepository()) {
            content = repo->formatAsPlainText();
        }
    }

    const QString draftText = draft.trimmed();
    const int clampedRating = std::clamp(rating, 1, 5);
    if (!draftText.isEmpty()) {
        if (!content.isEmpty()) {
            content += QStringLiteral("\n---\n");
        }
        content += QStringLiteral("[%1] Rating: %2/5\n%3\n")
                       .arg(category)
                       .arg(clampedRating)
                       .arg(draftText);
    }

    if (content.isEmpty()) {
        setStatus(trText("Nothing to Export") + QStringLiteral("\n")
                      + trText("There is no saved or drafted feedback to export."),
                  false);
        return;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        setStatus(trText("Export Failed") + QStringLiteral("\n")
                      + trText("Could not open the target file for writing."),
                  true);
        return;
    }
    file.write(content.toUtf8());
    if (!file.commit()) {
        setStatus(trText("Export Failed") + QStringLiteral("\n")
                      + trText("Failed to finalize the exported text file."),
                  true);
        return;
    }

    setStatus(trText("Export Complete") + QStringLiteral("\n") + trText("Feedback exported to plain text."), false);
}

void FeedbackBridge::sendByEmail(const QString& category, int rating, const QString& draft)
{
#ifdef MOODBOOST_FEEDBACK_EMAIL
    const QString recipient = QStringLiteral(MOODBOOST_FEEDBACK_EMAIL);
#else
    const QString recipient = QStringLiteral("feedback@moodboost.example.org");
#endif

    QString body = draft.trimmed();
    if (body.isEmpty() && m_app) {
        if (FeedbackRepository* repo = m_app->feedbackRepository()) {
            body = repo->formatAsPlainText();
        }
    }
    const int clampedRating = std::clamp(rating, 1, 5);
    const QString subject = QStringLiteral("Moodboost Feedback (%1, %2/5)")
                                .arg(category)
                                .arg(clampedRating);

    QUrl mailtoUrl(QStringLiteral("mailto:") + recipient);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("subject"), subject);
    query.addQueryItem(QStringLiteral("body"), body);
    mailtoUrl.setQuery(query);

    if (!QDesktopServices::openUrl(mailtoUrl)) {
        setStatus(trText("Email Client Unavailable") + QStringLiteral("\n")
                      + trText("Could not launch your default email application. You can export your feedback as text instead."),
                  true);
    } else {
        setStatus(QString(), false);
    }
}

} // namespace moodboost::qml
