// SPDX-License-Identifier: GPL-3.0-or-later
#include "games/GameAudio.h"

#include <QMap>
#include <QSoundEffect>
#include <QUrl>

namespace moodboost {

struct GameAudio::Impl {
    bool muted = false;
    QMap<QString, QSoundEffect*> effects;
};

GameAudio::GameAudio(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>()) {
}

GameAudio::~GameAudio() = default;

void GameAudio::setMuted(bool muted) noexcept {
    m_impl->muted = muted;
}

bool GameAudio::isMuted() const noexcept {
    return m_impl->muted;
}

void GameAudio::play(const QString& soundName) {
    if (m_impl->muted) {
        return;
    }
    auto it = m_impl->effects.constFind(soundName);
    if (it == m_impl->effects.constEnd()) {
        auto* effect = new QSoundEffect(this);
        effect->setSource(QUrl(QStringLiteral("qrc:/sounds/%1.wav").arg(soundName)));
        effect->setLoopCount(1);
        effect->setVolume(0.4f);
        it = m_impl->effects.insert(soundName, effect);
    }
    QSoundEffect* effect = it.value();
    if (effect && effect->status() != QSoundEffect::Error) {
        effect->play();
    }
}

} // namespace moodboost
