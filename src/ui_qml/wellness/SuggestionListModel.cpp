// SPDX-License-Identifier: GPL-3.0-or-later
#include "wellness/SuggestionListModel.h"

namespace moodboost::qml {

SuggestionListModel::SuggestionListModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int SuggestionListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant SuggestionListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return {};
    }
    const SuggestionRow& row = m_rows.at(index.row());
    switch (role) {
    case IdentifierRole: return row.identifier;
    case TitleRole: return row.title;
    case DescriptionRole: return row.description;
    case MediaTypeRole: return row.mediaType;
    case MediaUrlRole: return row.mediaUrl;
    case CategoryRole: return row.category;
    case BadgeRole: return row.badge;
    case IconSourceRole: return row.iconSource;
    case ThumbEmojiRole: return row.thumbEmoji;
    case ThumbnailRole: return row.thumbnail;
    default: return {};
    }
}

QHash<int, QByteArray> SuggestionListModel::roleNames() const
{
    return {
        {IdentifierRole, "identifier"},
        {TitleRole, "title"},
        {DescriptionRole, "description"},
        {MediaTypeRole, "mediaType"},
        {MediaUrlRole, "mediaUrl"},
        {CategoryRole, "category"},
        {BadgeRole, "badge"},
        {IconSourceRole, "iconSource"},
        {ThumbEmojiRole, "thumbEmoji"},
        {ThumbnailRole, "thumbnail"},
    };
}

void SuggestionListModel::setRows(QVector<SuggestionRow> rows)
{
    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
}

void SuggestionListModel::clear()
{
    if (m_rows.isEmpty()) {
        return;
    }
    beginResetModel();
    m_rows.clear();
    endResetModel();
}

bool SuggestionListModel::setThumbnail(const QString& identifier, const QString& dataUrl)
{
    if (dataUrl.isEmpty()) {
        return false;
    }
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).identifier == identifier) {
            if (m_rows.at(i).thumbnail == dataUrl) {
                return false;
            }
            m_rows[i].thumbnail = dataUrl;
            const QModelIndex idx = index(i);
            emit dataChanged(idx, idx, {ThumbnailRole});
            return true;
        }
    }
    return false;
}

} // namespace moodboost::qml
