// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QVector>

namespace moodboost::qml {

/// One Home suggestion row. Thumbnail arrives after the row exists and is
/// updated in place (dataChanged for that row only), so QML delegates are
/// created once per suggestion instead of being rebuilt on every thumbnail.
struct SuggestionRow {
    QString identifier;
    QString title;
    QString description;
    QString mediaType;
    QString mediaUrl;
    QString category;
    QString badge;
    QString iconSource;
    QString thumbEmoji;
    QString thumbnail;
};

class SuggestionListModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Roles {
        IdentifierRole = Qt::UserRole + 1,
        TitleRole,
        DescriptionRole,
        MediaTypeRole,
        MediaUrlRole,
        CategoryRole,
        BadgeRole,
        IconSourceRole,
        ThumbEmojiRole,
        ThumbnailRole,
    };

    explicit SuggestionListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setRows(QVector<SuggestionRow> rows);
    void clear();
    /// Updates one row's thumbnail in place; returns false if unknown/unchanged.
    bool setThumbnail(const QString& identifier, const QString& dataUrl);

private:
    QVector<SuggestionRow> m_rows;
};

} // namespace moodboost::qml
