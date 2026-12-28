// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

namespace moodboost::qml {

/// Paints a bundled SVG icon, replacing `currentColor` with the supplied theme
/// color. Keeps icon tinting consistent in Light and Dark mode without needing
/// Qt5Compat effect modules.
class AppIcon : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)

public:
    explicit AppIcon(QQuickItem* parent = nullptr);

    QUrl source() const { return m_source; }
    void setSource(const QUrl& source);
    QColor color() const { return m_color; }
    void setColor(const QColor& color);

    void paint(QPainter* painter) override;

signals:
    void sourceChanged();
    void colorChanged();

private:
    QPixmap renderedPixmap() const;

    QUrl m_source;
    QColor m_color;
};

} // namespace moodboost::qml
