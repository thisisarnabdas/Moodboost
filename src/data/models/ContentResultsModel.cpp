// SPDX-License-Identifier: GPL-3.0-or-later
#include "models/ContentResultsModel.h"
#include <QBuffer>
#include <QPixmap>


#include <QFont>
#include <QPainter>
#include <QPixmapCache>
#include <QPolygonF>

namespace moodboost {

namespace {

QPixmap placeholderThumbnail(const QString& mediaType, int size) {
    const QString mt = mediaType.trimmed().toLower();
    const QString cacheKey = QStringLiteral("mb_placeholder_%1_%2").arg(mt, QString::number(size));
    QPixmap cached;
    if (QPixmapCache::find(cacheKey, &cached)) {
        return cached;
    }

    QColor bg(0x2D, 0x3A, 0x32);
    QColor fg(0x6C, 0xC6, 0x44);
    QString glyph = QStringLiteral("♪");
    if (mt == QLatin1String("texts")) {
        bg = QColor(0x2E, 0x37, 0x44);
        fg = QColor(0x7D, 0xB8, 0xFF);
        glyph = QStringLiteral("B");
    } else if (mt == QLatin1String("movies")) {
        bg = QColor(0x3D, 0x2F, 0x3B);
        fg = QColor(0xF0, 0x93, 0xB0);
        glyph = QStringLiteral("▶");
    }

    QPixmap out(size, size);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(bg);
    p.setPen(QPen(QColor(255, 255, 255, 32), 1.0));
    p.drawRoundedRect(QRectF(0.5, 0.5, size - 1.0, size - 1.0), 6.0, 6.0);

    if (mt == QLatin1String("texts")) {
        // Crisp vector open-book icon
        p.setPen(QPen(fg, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        const qreal cx = size * 0.5;
        const qreal cy = size * 0.5;
        const qreal w = size * 0.28;
        const qreal h = size * 0.22;
        p.drawRect(QRectF(cx - w, cy - h, w, h * 2.0));
        p.drawRect(QRectF(cx, cy - h, w, h * 2.0));
    } else if (mt == QLatin1String("movies")) {
        // Crisp vector play triangle
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        QPolygonF tri;
        tri << QPointF(size * 0.39, size * 0.30)
            << QPointF(size * 0.39, size * 0.70)
            << QPointF(size * 0.71, size * 0.50);
        p.drawPolygon(tri);
    } else {
        // Crisp vector music note / audio glyph
        QFont f = p.font();
        f.setPixelSize(qMax(14, size / 2));
        f.setBold(true);
        p.setFont(f);
        p.setPen(fg);
        p.drawText(QRect(0, 0, size, size), Qt::AlignCenter, glyph);
    }

    QPixmapCache::insert(cacheKey, out);
    return out;
}

} // namespace

ContentResultsModel::ContentResultsModel(QObject* parent)
    : QAbstractListModel(parent) {}

void ContentResultsModel::setItems(const QVector<UnifiedContentItem>& items) {
    beginResetModel();
    m_items = items;
    endResetModel();
}

void ContentResultsModel::clearForLock() {
    beginResetModel();
    m_items.clear();
    endResetModel();
}

void ContentResultsModel::notifyThumbnailUpdated(const QString& identifier) {
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).idOrIdentifier == identifier) {
            const QModelIndex idx = index(i, 0);
            emit dataChanged(idx, idx, {ThumbnailRole, Qt::DecorationRole});
        }
    }
}

void ContentResultsModel::updateFavoriteState(const QString& idOrIdentifier, bool isFavorite) {
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).idOrIdentifier == idOrIdentifier) {
            m_items[i].isFavorite = isFavorite;
            const QModelIndex idx = index(i, 0);
            emit dataChanged(idx, idx, {Qt::DisplayRole, IsFavoriteRole, FullItemRole});
        }
    }
}

int ContentResultsModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return m_items.size();
}

QVariant ContentResultsModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }

    const UnifiedContentItem& item = m_items.at(index.row());
    switch (role) {
    case Qt::DisplayRole: {
        const QString star = item.isFavorite ? QStringLiteral("★ ") : QString();
        if (!item.type.isEmpty()) {
            return QStringLiteral("%1[%2] %3").arg(star, item.type, item.title);
        }
        return QStringLiteral("%1%2").arg(star, item.title);
    }
    case TitleRole:
        return item.title;
    case Qt::ToolTipRole:
    case SummaryRole:
        return item.summaryOrDescription;
    case IdRole:
        return item.idOrIdentifier;
    case CategoryRole:
        return item.category;
    case TypeRole:
        return item.type;
    case IsOnlineRole:
        return item.isOnline;
    case IsSavedOfflineStubRole:
        return item.isSavedOfflineStub;
    case IsFavoriteRole:
        return item.isFavorite;
    case DurationSecRole:
        return item.durationOrReadingSec;
    case ThumbnailRole: {
        QPixmap px;
        if (QPixmapCache::find(pixmapCacheKey(item.idOrIdentifier), &px)) {
            return px;
        }
        return {};
    }
    case Qt::DecorationRole: {
        QPixmap px;
        if (QPixmapCache::find(pixmapCacheKey(item.idOrIdentifier), &px)) {
            return px;
        }
        return placeholderThumbnail(item.mediaType, 56);
    }
    case FullItemRole:
        return QVariant::fromValue(item);
    default:
        return {};
    }
}

std::optional<UnifiedContentItem> ContentResultsModel::itemAt(int row) const {
    if (row < 0 || row >= m_items.size()) {
        return std::nullopt;
    }
    return m_items.at(row);
}

QString ContentResultsModel::pixmapCacheKey(const QString& identifier) {
    return QStringLiteral("ia_thumb_%1").arg(identifier);
}

QString ContentResultsModel::thumbnailDataUrl(const QString& identifier) {
    QPixmap pixmap;
    if (!QPixmapCache::find(pixmapCacheKey(identifier), &pixmap) || pixmap.isNull()) {
        return {};
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !pixmap.save(&buffer, "PNG")) {
        return {};
    }
    return QStringLiteral("data:image/png;base64,")
           + QString::fromLatin1(bytes.toBase64());
}

} // namespace moodboost
