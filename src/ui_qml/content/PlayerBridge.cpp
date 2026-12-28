// SPDX-License-Identifier: GPL-3.0-or-later
#include "content/PlayerBridge.h"

#include "core/MainBridge.h"

#include <QAudioOutput>
#include <QCoreApplication>

namespace moodboost::qml {

namespace {

QString trPlayer(const char* sourceText)
{
    return QCoreApplication::translate("PlayerWidget", sourceText);
}

} // namespace

PlayerBridge::PlayerBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
{
    Q_UNUSED(app);

    m_player = new QMediaPlayer(this);
    m_audioOutput = new QAudioOutput(this);
    m_audioOutput->setVolume(static_cast<float>(m_volume));
    m_player->setAudioOutput(m_audioOutput);
    m_title = trPlayer("Nothing playing");

    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
        const qint64 next = qMax<qint64>(0, duration);
        if (m_durationMs != next) {
            m_durationMs = next;
            emit durationMsChanged();
        }
        emit timeChanged();
    });

    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 position) {
        const qint64 next = qMax<qint64>(0, position);
        if (m_positionMs != next) {
            m_positionMs = next;
            emit positionMsChanged();
        }
        emit timeChanged();
    });

    connect(m_player, &QMediaPlayer::playbackStateChanged, this,
            [this](QMediaPlayer::PlaybackState) {
                emit playingChanged();
            });

    connect(m_player, &QMediaPlayer::mediaStatusChanged, this,
            [this](QMediaPlayer::MediaStatus status) {
                const QString bufferingSuffix = trPlayer(" (Buffering…)");
                if (status == QMediaPlayer::LoadingMedia || status == QMediaPlayer::BufferingMedia) {
                    if (!m_title.endsWith(bufferingSuffix)) {
                        setTitle(m_title + bufferingSuffix);
                    }
                } else if (status == QMediaPlayer::BufferedMedia || status == QMediaPlayer::LoadedMedia) {
                    QString cleaned = m_title;
                    cleaned.remove(bufferingSuffix);
                    if (cleaned != m_title) {
                        setTitle(cleaned);
                    }
                }
            });

    connect(m_player, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error, const QString& errorString) {
                if (!errorString.isEmpty()) {
                    setTitle(trPlayer("Playback error: %1").arg(errorString));
                }
            });
}

PlayerBridge::~PlayerBridge()
{
    if (m_player) {
        m_player->stop();
        m_player->setSource(QUrl());
        m_player->setVideoOutput(nullptr);
    }
}

bool PlayerBridge::playing() const
{
    return m_player && m_player->playbackState() == QMediaPlayer::PlayingState;
}

QString PlayerBridge::timeText() const
{
    return trPlayer("%1 / %2").arg(positionText(), durationText());
}

QString PlayerBridge::positionText() const
{
    return formatMs(m_positionMs);
}

QString PlayerBridge::durationText() const
{
    return formatMs(m_durationMs);
}

void PlayerBridge::setTitle(const QString& title)
{
    if (m_title == title) {
        return;
    }
    m_title = title;
    emit titleChanged();
}

void PlayerBridge::setVolume(qreal volume)
{
    const qreal clamped = qBound<qreal>(0.0, volume, 1.0);
    if (qFuzzyCompare(m_volume + 1.0, clamped + 1.0)) {
        return;
    }
    m_volume = clamped;
    if (m_audioOutput) {
        m_audioOutput->setVolume(static_cast<float>(m_volume));
    }
    emit volumeChanged();
}

void PlayerBridge::playStream(const QUrl& url, const QString& title, bool isVideo)
{
    if (!m_player || !url.isValid() || url.scheme() != QLatin1String("https")) {
        setTitle(trPlayer("Invalid media stream URL"));
        return;
    }

    m_player->stop();

    if (!m_hasMedia) {
        m_hasMedia = true;
        emit hasMediaChanged();
    }
    if (m_isVideo != isVideo) {
        m_isVideo = isVideo;
        emit isVideoChanged();
    }

    setTitle(title.isEmpty() ? trPlayer("Streaming media") : title);

    if (m_positionMs != 0) {
        m_positionMs = 0;
        emit positionMsChanged();
    }
    if (m_durationMs != 0) {
        m_durationMs = 0;
        emit durationMsChanged();
    }
    emit timeChanged();

    m_player->setSource(url);
    m_player->play();
}

void PlayerBridge::togglePlayPause()
{
    if (!m_player) {
        return;
    }
    if (m_player->playbackState() == QMediaPlayer::PlayingState) {
        m_player->pause();
    } else {
        m_player->play();
    }
}

void PlayerBridge::seek(qint64 positionMs)
{
    if (!m_player) {
        return;
    }
    const qint64 target = qMax<qint64>(0, positionMs);
    if (m_hasMedia && !m_player->isSeekable()) {
        return;
    }
    m_player->setPosition(target);
    if (m_positionMs != target) {
        m_positionMs = target;
        emit positionMsChanged();
        emit timeChanged();
    }
}

void PlayerBridge::stopAndClear()
{
    if (m_player) {
        m_player->stop();
        m_player->setSource(QUrl());
    }

    if (m_isVideo) {
        m_isVideo = false;
        emit isVideoChanged();
    }
    if (m_hasMedia) {
        m_hasMedia = false;
        emit hasMediaChanged();
    }
    setTitle(trPlayer("Nothing playing"));

    if (m_positionMs != 0) {
        m_positionMs = 0;
        emit positionMsChanged();
    }
    if (m_durationMs != 0) {
        m_durationMs = 0;
        emit durationMsChanged();
    }
    emit timeChanged();
    emit playingChanged();
}

void PlayerBridge::attachVideoOutput(QObject* videoOutput)
{
    if (m_player && videoOutput) {
        m_player->setVideoOutput(videoOutput);
    }
}

void PlayerBridge::detachVideoOutput(QObject* videoOutput)
{
    if (m_player && videoOutput && m_player->videoOutput() == videoOutput) {
        m_player->setVideoOutput(nullptr);
    }
}

QString PlayerBridge::formatMs(qint64 ms)
{
    if (ms < 0) {
        ms = 0;
    }
    const qint64 totalSec = ms / 1000;
    const qint64 hours = totalSec / 3600;
    const qint64 mins = (totalSec % 3600) / 60;
    const qint64 secs = totalSec % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(mins, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(mins, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

} // namespace moodboost::qml
