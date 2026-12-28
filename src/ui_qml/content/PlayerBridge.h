// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include <QMediaPlayer>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

class QAudioOutput;

namespace moodboost::qml {

class MainBridge;

/// Owns the single QMediaPlayer and QAudioOutput used by the Library player.
/// Only https streams are accepted; stopAndClear() wipes all playback state.
class MOODBOOST_QML_API PlayerBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QMediaPlayer* mediaPlayer READ mediaPlayer CONSTANT)
    Q_PROPERTY(bool isVideo READ isVideo NOTIFY isVideoChanged)
    Q_PROPERTY(bool hasMedia READ hasMedia NOTIFY hasMediaChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(QString timeText READ timeText NOTIFY timeChanged)
    Q_PROPERTY(QString positionText READ positionText NOTIFY timeChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY timeChanged)
    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionMsChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationMsChanged)
    Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged)

public:
    explicit PlayerBridge(MainBridge* app, QObject* parent = nullptr);
    ~PlayerBridge() override;

    QMediaPlayer* mediaPlayer() const { return m_player; }
    bool isVideo() const { return m_isVideo; }
    bool hasMedia() const { return m_hasMedia; }
    bool playing() const;
    QString title() const { return m_title; }
    QString timeText() const;
    QString positionText() const;
    QString durationText() const;
    qint64 positionMs() const { return m_positionMs; }
    qint64 durationMs() const { return m_durationMs; }
    qreal volume() const { return m_volume; }

    Q_INVOKABLE void setVolume(qreal volume);
    Q_INVOKABLE void playStream(const QUrl& url, const QString& title, bool isVideo);
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void seek(qint64 positionMs);
    Q_INVOKABLE void stopAndClear();
    Q_INVOKABLE void attachVideoOutput(QObject* videoOutput);
    Q_INVOKABLE void detachVideoOutput(QObject* videoOutput);

signals:
    void isVideoChanged();
    void hasMediaChanged();
    void playingChanged();
    void titleChanged();
    void timeChanged();
    void positionMsChanged();
    void durationMsChanged();
    void volumeChanged();

private:
    static QString formatMs(qint64 ms);
    void setTitle(const QString& title);

    QMediaPlayer* m_player = nullptr;
    QAudioOutput* m_audioOutput = nullptr;
    bool m_isVideo = false;
    bool m_hasMedia = false;
    QString m_title;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = 0;
    qreal m_volume = 0.75;
};

} // namespace moodboost::qml
