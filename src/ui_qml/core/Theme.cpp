// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/Theme.h"

#include <QChar>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QStyleHints>
#include <QStringList>
#include <algorithm>

namespace moodboost::qml {

namespace {

constexpr auto kBengaliFontFamily = "Noto Sans Bengali";

constexpr auto kLightBase = "#F7F4EF";
constexpr auto kLightMantle = "#FFFFFF";
constexpr auto kLightCrust = "#E4DDD0";
constexpr auto kLightSurface0 = "#FFFFFF";
constexpr auto kLightSurface1 = "#E4DDD0";
constexpr auto kLightSurface2 = "#EFE9DE";
constexpr auto kLightOverlay = "#B8AFA0";
constexpr auto kLightText = "#1D2521";
constexpr auto kLightSubtext = "#6B756F";
constexpr auto kLightAccent = "#0F766E";
constexpr auto kLightGreen = "#10B981";
constexpr auto kLightPeach = "#D97706";
constexpr auto kLightRed = "#DC2626";
constexpr auto kLightYellow = "#F59E0B";
constexpr auto kLightBlue = "#3B82F6";
constexpr auto kLightLavender = "#6366F1";
constexpr auto kLightMauve = "#8B5CF6";
constexpr auto kLightPink = "#EC4899";
constexpr auto kLightTeal = "#14B8A6";
constexpr auto kLightSky = "#06B6D4";
constexpr auto kLightMaroon = "#991B1B";
constexpr auto kLightRosewater = "#FDBA74";
constexpr auto kLightFlamingo = "#FCA5A5";
constexpr auto kLightSapphire = "#2563EB";

constexpr auto kDarkBase = "#101315";
constexpr auto kDarkMantle = "#1B2026";
constexpr auto kDarkCrust = "#0A0D0F";
constexpr auto kDarkSurface0 = "#1B2026";
constexpr auto kDarkSurface1 = "#2A323B";
constexpr auto kDarkSurface2 = "#232B33";
constexpr auto kDarkOverlay = "#475569";
constexpr auto kDarkText = "#EFEBE3";
constexpr auto kDarkSubtext = "#9AA5B1";
constexpr auto kDarkAccent = "#0F766E";
constexpr auto kDarkGreen = "#10B981";
constexpr auto kDarkPeach = "#D97706";
constexpr auto kDarkRed = "#DC2626";
constexpr auto kDarkYellow = "#F59E0B";
constexpr auto kDarkBlue = "#3B82F6";
constexpr auto kDarkLavender = "#6366F1";
constexpr auto kDarkMauve = "#8B5CF6";
constexpr auto kDarkPink = "#EC4899";
constexpr auto kDarkTeal = "#14B8A6";
constexpr auto kDarkSky = "#06B6D4";
constexpr auto kDarkMaroon = "#991B1B";
constexpr auto kDarkRosewater = "#FDBA74";
constexpr auto kDarkFlamingo = "#FCA5A5";
constexpr auto kDarkSapphire = "#2563EB";

Theme* g_themeInstance = nullptr;

void ensureBundledFontsLoaded()
{
    static const bool loaded = [] {
        for (const QString& font : {QStringLiteral(":/fonts/Inter-Regular.ttf"),
                                    QStringLiteral(":/fonts/Inter-Medium.ttf"),
                                    QStringLiteral(":/fonts/Inter-SemiBold.ttf"),
                                    QStringLiteral(":/fonts/Inter-Bold.ttf")}) {
            QFontDatabase::addApplicationFont(font);
        }
        bool bengaliLoaded = true;
        for (const QString& font : {QStringLiteral(":/fonts/NotoSansBengali-Regular.ttf"),
                                    QStringLiteral(":/fonts/NotoSansBengali-Medium.ttf"),
                                    QStringLiteral(":/fonts/NotoSansBengali-SemiBold.ttf"),
                                    QStringLiteral(":/fonts/NotoSansBengali-Bold.ttf")}) {
            if (QFontDatabase::addApplicationFont(font) < 0) {
                bengaliLoaded = false;
            }
        }
        if (bengaliLoaded) {
            QFontDatabase::addApplicationFallbackFontFamily(
                QChar::Script_Bengali, QString::fromLatin1(kBengaliFontFamily));
        }
        return true;
    }();
    Q_UNUSED(loaded)
}

} // namespace

Theme::Theme(QObject* parent)
    : QObject(parent)
{
    g_themeInstance = this;
    ensureBundledFontsLoaded();

    if (QStyleHints* hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this, &Theme::onSystemColorSchemeChanged);
    }
}

Theme* Theme::instance()
{
    return g_themeInstance;
}

bool Theme::systemDark() const
{
    if (const QStyleHints* hints = QGuiApplication::styleHints()) {
        return hints->colorScheme() == Qt::ColorScheme::Dark;
    }
    return false;
}

bool Theme::effectiveDark(const QString& mode) const
{
    if (mode == QLatin1String("dark")) {
        return true;
    }
    if (mode == QLatin1String("light")) {
        return false;
    }
    return systemDark();
}

void Theme::onModeChanged()
{
    emit changed();
}

void Theme::onSystemColorSchemeChanged()
{
    if (m_mode == QLatin1String("system")) {
        emit changed();
    }
}

void Theme::setMode(const QString& mode)
{
    const QString normalized = mode.trimmed().toLower();
    const QString next = (normalized == QLatin1String("light") || normalized == QLatin1String("dark"))
                             ? normalized
                             : QStringLiteral("system");
    if (m_mode == next) {
        return;
    }
    m_mode = next;
    onModeChanged();
}

bool Theme::dark() const
{
    return effectiveDark(m_mode);
}

void Theme::setTextScale(int percent)
{
    const int clamped = std::clamp(percent, 85, 150);
    if (m_textScale == clamped) {
        return;
    }
    m_textScale = clamped;
    emit scaleChanged();
    emit changed();
}

void Theme::setReduceMotion(bool enabled)
{
    if (m_reduceMotion == enabled) {
        return;
    }
    m_reduceMotion = enabled;
    emit motionChanged();
}

int Theme::scaled(int base) const
{
    return qRound(static_cast<qreal>(base) * static_cast<qreal>(m_textScale) / 100.0);
}

QColor Theme::base() const { return QColor::fromString(dark() ? kDarkBase : kLightBase); }
QColor Theme::mantle() const { return QColor::fromString(dark() ? kDarkMantle : kLightMantle); }
QColor Theme::crust() const { return QColor::fromString(dark() ? kDarkCrust : kLightCrust); }
QColor Theme::surface0() const { return QColor::fromString(dark() ? kDarkSurface0 : kLightSurface0); }
QColor Theme::surface1() const { return QColor::fromString(dark() ? kDarkSurface1 : kLightSurface1); }
QColor Theme::surface2() const { return QColor::fromString(dark() ? kDarkSurface2 : kLightSurface2); }
QColor Theme::overlay() const { return QColor::fromString(dark() ? kDarkOverlay : kLightOverlay); }
QColor Theme::text() const { return QColor::fromString(dark() ? kDarkText : kLightText); }
QColor Theme::subtext() const { return QColor::fromString(dark() ? kDarkSubtext : kLightSubtext); }
QColor Theme::accent() const { return QColor::fromString(dark() ? kDarkAccent : kLightAccent); }
QColor Theme::onAccent() const { return QColor::fromString(QStringLiteral("#FFFFFF")); }

QColor Theme::accentHover() const
{
    // Subtle, accessible brightness shift for the primary button.
    return QColor(QStringLiteral("#115E59"));
}

QColor Theme::accentSoft() const { return QColor::fromString(dark() ? "#134E4A" : "#D7F2EC"); }
QColor Theme::green() const { return QColor::fromString(dark() ? kDarkGreen : kLightGreen); }
QColor Theme::greenSoft() const { return alpha(green(), 0.16); }
QColor Theme::peach() const { return QColor::fromString(dark() ? kDarkPeach : kLightPeach); }
QColor Theme::peachSoft() const { return alpha(peach(), 0.16); }
QColor Theme::red() const { return QColor::fromString(dark() ? kDarkRed : kLightRed); }
QColor Theme::redSoft() const { return alpha(red(), 0.14); }
QColor Theme::selection() const { return accentSoft(); }
QColor Theme::scrim() const { return alpha(crust(), 0.62); }
QColor Theme::shadow() const { return alpha(crust(), 0.28); }
QColor Theme::yellow() const { return QColor::fromString(dark() ? kDarkYellow : kLightYellow); }
QColor Theme::blue() const { return QColor::fromString(dark() ? kDarkBlue : kLightBlue); }
QColor Theme::lavender() const { return QColor::fromString(dark() ? kDarkLavender : kLightLavender); }
QColor Theme::mauve() const { return QColor::fromString(dark() ? kDarkMauve : kLightMauve); }
QColor Theme::pink() const { return QColor::fromString(dark() ? kDarkPink : kLightPink); }
QColor Theme::teal() const { return QColor::fromString(dark() ? kDarkTeal : kLightTeal); }
QColor Theme::sky() const { return QColor::fromString(dark() ? kDarkSky : kLightSky); }
QColor Theme::maroon() const { return QColor::fromString(dark() ? kDarkMaroon : kLightMaroon); }
QColor Theme::rosewater() const { return QColor::fromString(dark() ? kDarkRosewater : kLightRosewater); }
QColor Theme::flamingo() const { return QColor::fromString(dark() ? kDarkFlamingo : kLightFlamingo); }
QColor Theme::sapphire() const { return QColor::fromString(dark() ? kDarkSapphire : kLightSapphire); }

QColor Theme::moodColor(const QString& moodKey) const
{
    // Android mood palette (InsightsPage colorForMood), copied exactly. Each is paired with its icon
    // and name in the UI, so color is only a secondary cue.
    const QString key = moodKey.trimmed().toLower();
    if (key == QLatin1String("happy"))    return QColor::fromString(QStringLiteral("#10B981"));
    if (key == QLatin1String("calm"))     return QColor::fromString(QStringLiteral("#14B8A6"));
    if (key == QLatin1String("grateful")) return QColor::fromString(QStringLiteral("#F59E0B"));
    if (key == QLatin1String("excited"))  return QColor::fromString(QStringLiteral("#EC4899"));
    if (key == QLatin1String("neutral"))  return QColor::fromString(QStringLiteral("#64748B"));
    if (key == QLatin1String("tired"))    return QColor::fromString(QStringLiteral("#8B5CF6"));
    if (key == QLatin1String("bored"))    return QColor::fromString(QStringLiteral("#94A3B8"));
    if (key == QLatin1String("sad"))      return QColor::fromString(QStringLiteral("#3B82F6"));
    if (key == QLatin1String("lonely"))   return QColor::fromString(QStringLiteral("#6366F1"));
    if (key == QLatin1String("anxious"))  return QColor::fromString(QStringLiteral("#F97316"));
    if (key == QLatin1String("stressed")) return QColor::fromString(QStringLiteral("#E11D48"));
    if (key == QLatin1String("angry"))    return QColor::fromString(QStringLiteral("#EF4444"));
    return QColor::fromString(QStringLiteral("#06B6D4"));
}

QColor Theme::alpha(const QColor& color, qreal opacity) const
{
    QColor copy = color;
    copy.setAlphaF(static_cast<float>(std::clamp(opacity, 0.0, 1.0)));
    return copy;
}

} // namespace moodboost::qml
