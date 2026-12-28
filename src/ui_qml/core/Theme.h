// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include <QColor>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QStyleHints;

namespace moodboost::qml {

/// Application-wide Android Moodboost palette (warm cream/teal light, near-black teal dark),
/// type scale, spacing and motion tokens. All visual values in QML come from
/// this singleton; no QML file hard-codes colors or font sizes.
class MOODBOOST_QML_API Theme : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY changed)
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(int textScale READ textScale WRITE setTextScale NOTIFY changed)
    Q_PROPERTY(bool reduceMotion READ reduceMotion WRITE setReduceMotion NOTIFY motionChanged)

    // Desktop token names; values copied from Android Theme.qml.
    Q_PROPERTY(QColor base READ base NOTIFY changed)
    Q_PROPERTY(QColor mantle READ mantle NOTIFY changed)
    Q_PROPERTY(QColor surface0 READ surface0 NOTIFY changed)
    Q_PROPERTY(QColor surface1 READ surface1 NOTIFY changed)
    Q_PROPERTY(QColor text READ text NOTIFY changed)
    Q_PROPERTY(QColor subtext READ subtext NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor onAccent READ onAccent NOTIFY changed)
    Q_PROPERTY(QColor green READ green NOTIFY changed)
    Q_PROPERTY(QColor peach READ peach NOTIFY changed)
    Q_PROPERTY(QColor red READ red NOTIFY changed)

    // Supporting roles kept in one place so QML never needs hex values.
    Q_PROPERTY(QColor crust READ crust NOTIFY changed)
    Q_PROPERTY(QColor surface2 READ surface2 NOTIFY changed)
    Q_PROPERTY(QColor overlay READ overlay NOTIFY changed)
    Q_PROPERTY(QColor accentHover READ accentHover NOTIFY changed)
    Q_PROPERTY(QColor accentSoft READ accentSoft NOTIFY changed)
    Q_PROPERTY(QColor greenSoft READ greenSoft NOTIFY changed)
    Q_PROPERTY(QColor peachSoft READ peachSoft NOTIFY changed)
    Q_PROPERTY(QColor redSoft READ redSoft NOTIFY changed)
    Q_PROPERTY(QColor selection READ selection NOTIFY changed)
    Q_PROPERTY(QColor scrim READ scrim NOTIFY changed)
    Q_PROPERTY(QColor shadow READ shadow NOTIFY changed)
    Q_PROPERTY(QColor yellow READ yellow NOTIFY changed)
    Q_PROPERTY(QColor blue READ blue NOTIFY changed)
    Q_PROPERTY(QColor lavender READ lavender NOTIFY changed)
    Q_PROPERTY(QColor mauve READ mauve NOTIFY changed)
    Q_PROPERTY(QColor pink READ pink NOTIFY changed)
    Q_PROPERTY(QColor teal READ teal NOTIFY changed)
    Q_PROPERTY(QColor sky READ sky NOTIFY changed)
    Q_PROPERTY(QColor maroon READ maroon NOTIFY changed)
    Q_PROPERTY(QColor rosewater READ rosewater NOTIFY changed)
    Q_PROPERTY(QColor flamingo READ flamingo NOTIFY changed)
    Q_PROPERTY(QColor sapphire READ sapphire NOTIFY changed)

    // Layout and typography tokens.
    Q_PROPERTY(QString fontFamily READ fontFamily CONSTANT)
    Q_PROPERTY(int displaySize READ displaySize NOTIFY scaleChanged)
    Q_PROPERTY(int titleSize READ titleSize NOTIFY scaleChanged)
    Q_PROPERTY(int dialogTitleSize READ dialogTitleSize NOTIFY scaleChanged)
    Q_PROPERTY(int metricSize READ metricSize NOTIFY scaleChanged)
    Q_PROPERTY(int headingSize READ headingSize NOTIFY scaleChanged)
    Q_PROPERTY(int bodySize READ bodySize NOTIFY scaleChanged)
    Q_PROPERTY(int smallSize READ smallSize NOTIFY scaleChanged)
    Q_PROPERTY(int spaceS READ spaceS CONSTANT)
    Q_PROPERTY(int spaceM READ spaceM CONSTANT)
    Q_PROPERTY(int spaceL READ spaceL CONSTANT)
    Q_PROPERTY(int pageMargin READ pageMargin CONSTANT)
    Q_PROPERTY(int cardPadding READ cardPadding CONSTANT)
    Q_PROPERTY(int cardRadius READ cardRadius CONSTANT)
    Q_PROPERTY(int buttonRadius READ buttonRadius CONSTANT)
    Q_PROPERTY(int inputRadius READ inputRadius CONSTANT)
    Q_PROPERTY(int contentMaxWidth READ contentMaxWidth CONSTANT)
    Q_PROPERTY(int buttonMinHeight READ buttonMinHeight CONSTANT)
    Q_PROPERTY(int inputMinHeight READ inputMinHeight CONSTANT)
    Q_PROPERTY(int focusRingWidth READ focusRingWidth CONSTANT)
    Q_PROPERTY(int durationFast READ durationFast CONSTANT)
    Q_PROPERTY(int durationPage READ pageDuration NOTIFY motionChanged)
    Q_PROPERTY(int pageSlide READ pageSlide NOTIFY motionChanged)
    Q_PROPERTY(double pressedScale READ pressedScale NOTIFY motionChanged)
    Q_PROPERTY(int sidebarMinWidth READ sidebarMinWidth CONSTANT)
    Q_PROPERTY(int sidebarMaxWidth READ sidebarMaxWidth CONSTANT)
    Q_PROPERTY(int sidebarDefaultWidth READ sidebarDefaultWidth CONSTANT)

public:
    explicit Theme(QObject* parent = nullptr);

    static Theme* instance();

    QString mode() const { return m_mode; }
    void setMode(const QString& mode);
    bool dark() const;
    int textScale() const { return m_textScale; }
    void setTextScale(int percent);
    bool reduceMotion() const { return m_reduceMotion; }
    void setReduceMotion(bool enabled);

    QColor base() const;
    QColor mantle() const;
    QColor surface0() const;
    QColor surface1() const;
    QColor surface2() const;
    QColor crust() const;
    QColor overlay() const;
    QColor text() const;
    QColor subtext() const;
    QColor accent() const;
    QColor accentHover() const;
    QColor accentSoft() const;
    QColor onAccent() const;
    QColor green() const;
    QColor greenSoft() const;
    QColor peach() const;
    QColor peachSoft() const;
    QColor red() const;
    QColor redSoft() const;
    QColor selection() const;
    QColor scrim() const;
    QColor shadow() const;
    QColor yellow() const;
    QColor blue() const;
    QColor lavender() const;
    QColor mauve() const;
    QColor pink() const;
    QColor teal() const;
    QColor sky() const;
    QColor maroon() const;
    QColor rosewater() const;
    QColor flamingo() const;
    QColor sapphire() const;

    QString fontFamily() const { return QStringLiteral("Inter"); }
    int displaySize() const { return scaled(32); }
    int titleSize() const { return scaled(24); }
    int dialogTitleSize() const { return scaled(20); }
    int metricSize() const { return scaled(22); }
    int headingSize() const { return scaled(18); }
    int bodySize() const { return scaled(14); }
    int smallSize() const { return qMax(10, scaled(12)); }

    int spaceS() const { return 8; }
    int spaceM() const { return 16; }
    int spaceL() const { return 24; }
    int pageMargin() const { return 24; }
    int cardPadding() const { return 16; }
    int cardRadius() const { return 16; }
    int buttonRadius() const { return 12; }
    int inputRadius() const { return 12; }
    int contentMaxWidth() const { return 760; }
    int buttonMinHeight() const { return 40; }
    int inputMinHeight() const { return 40; }
    int focusRingWidth() const { return 2; }
    int durationFast() const { return 150; }
    int pageDuration() const { return m_reduceMotion ? 150 : 250; }
    int pageSlide() const { return m_reduceMotion ? 0 : 8; }
    qreal pressedScale() const { return m_reduceMotion ? 1.0 : 0.985; }
    int sidebarMinWidth() const { return 180; }
    int sidebarMaxWidth() const { return 280; }
    int sidebarDefaultWidth() const { return 216; }

    /// Mood palette copied from Android InsightsPage.
    Q_INVOKABLE QColor moodColor(const QString& moodKey) const;

    /// Returns a translucent copy of a theme color.
    Q_INVOKABLE QColor alpha(const QColor& color, qreal opacity) const;

signals:
    void changed();
    void scaleChanged();
    void motionChanged();

private slots:
    void onSystemColorSchemeChanged();

private:
    bool systemDark() const;
    bool effectiveDark(const QString& mode) const;
    int scaled(int base) const;
    void onModeChanged();

    QString m_mode = QStringLiteral("system");
    int m_textScale = 100;
    bool m_reduceMotion = false;
};

} // namespace moodboost::qml
