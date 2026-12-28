// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>

#include <memory>

namespace moodboost {

/// Lightweight audio-sink interface owned by games logic. The QML UI module
/// injects the Qt Multimedia implementation; game logic and its tests do not
/// link Qt Multimedia.
class GameAudio : public QObject {
    Q_OBJECT

public:
    explicit GameAudio(QObject* parent = nullptr);
    ~GameAudio() override;

    void setMuted(bool muted) noexcept;
    [[nodiscard]] bool isMuted() const noexcept;

    /// Plays a bundled WAV sound by logical name (`:/sounds/<name>.wav`).
    void play(const QString& soundName);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace moodboost
