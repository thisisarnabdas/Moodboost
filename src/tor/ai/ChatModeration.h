// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace moodboost {

enum class ModerationCategory {
    None = 0,
    Abuse = 1,
    Sexual = 2,
    Threat = 3,
    Spam = 4,
    SelfHarm = 5
};

/// Local policy helpers shared with the 7-day chat lock store. Classification
/// is handled by the unified lightweight ChatGuard classifier
/// (`moderation/`); this class only disambiguates self-harm method details
/// and validates lock categories.
class ChatModerationPolicy {
public:
    static bool looksLikeMethodDetail(const QString& text);
    static QString categoryKey(ModerationCategory category);
    static ModerationCategory categoryFromKey(const QString& key);
    static bool isValidLockCategoryKey(const QString& key);
};

struct ChatModerationLockInfo {
    qint64 untilUtcMs = 0;
    QString categoryKey;
};

class ChatModerationLockStore {
public:
    static constexpr qint64 kLockDurationMs = 7LL * 24 * 60 * 60 * 1000;

    /// Reads the device-level lock. No message content is ever stored here.
    static ChatModerationLockInfo read();
    static bool write(qint64 untilUtcMs, const QString& categoryKey);
    static void clear();
    static QString storageFilePath();
    static void setStorageDirectoryForTesting(const QString& directory);
};

} // namespace moodboost
