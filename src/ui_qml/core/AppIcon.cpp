// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/AppIcon.h"

#include <QFile>
#include <QHash>
#include <QPainter>
#include <QQuickWindow>
#include <QSvgRenderer>
#include <QUrl>

namespace moodboost::qml {

namespace {

QString resourcePathFor(const QUrl& url)
{
    if (url.scheme() == QLatin1String("qrc")) {
        return QStringLiteral(":") + url.path();
    }
    if (url.isLocalFile()) {
        return url.toLocalFile();
    }
    if (url.scheme().isEmpty()) {
        const QString path = url.toString();
        if (path.startsWith(QLatin1String(":/"))) {
            return path;
        }
    }
    return {};
}

QString cacheKeyFor(const QUrl& source, const QColor& color, int px)
{
    return source.toString() + QLatin1Char('|') + color.name(QColor::HexArgb) + QLatin1Char('|') + QString::number(px);
}

} // namespace

AppIcon::AppIcon(QQuickItem* parent)
    : QQuickPaintedItem(parent)
{
    setImplicitWidth(24);
    setImplicitHeight(24);
    setAntialiasing(true);
    setOpaquePainting(false);
}

void AppIcon::setSource(const QUrl& source)
{
    if (m_source == source) {
        return;
    }
    m_source = source;
    emit sourceChanged();
    update();
}

void AppIcon::setColor(const QColor& color)
{
    if (m_color == color) {
        return;
    }
    m_color = color;
    emit colorChanged();
    update();
}

QPixmap AppIcon::renderedPixmap() const
{
    static QHash<QString, QPixmap> cache;

    const QString path = resourcePathFor(m_source);
    if (path.isEmpty()) {
        return {};
    }

    const int logical = qMax(1, qRound(qMin(width(), height())));
    const qreal dpr = qMax<qreal>(1.0, window() ? window()->devicePixelRatio() : 1.0);
    const int px = qMax(1, qRound(logical * dpr));
    const QString key = cacheKeyFor(m_source, m_color, px);
    if (cache.contains(key)) {
        return cache.value(key);
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QByteArray data = file.readAll();

    if (path.endsWith(QLatin1String(".svg"), Qt::CaseInsensitive)) {
        if (m_color.isValid() && data.contains("currentColor")) {
            data.replace("currentColor", m_color.name(QColor::HexRgb).toUtf8());
        }
        QSvgRenderer renderer(data);
        if (!renderer.isValid()) {
            return {};
        }
        QPixmap pixmap(px, px);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        renderer.render(&painter, QRectF(0.0, 0.0, px, px));
        painter.end();
        cache.insert(key, pixmap);
        return pixmap;
    }

    QPixmap pixmap = QPixmap::fromImage(QImage(path).scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    if (!pixmap.isNull()) {
        cache.insert(key, pixmap);
    }
    return pixmap;
}

void AppIcon::paint(QPainter* painter)
{
    const QPixmap pixmap = renderedPixmap();
    if (pixmap.isNull()) {
        return;
    }
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter->drawPixmap(boundingRect(), pixmap, QRectF(pixmap.rect()));
}

} // namespace moodboost::qml
