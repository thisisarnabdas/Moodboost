// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/PassphraseField.h"

#include "core/CryptoUtils.h"
#include "core/Theme.h"

#include <QClipboard>
#include <QCursor>
#include <QFocusEvent>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QHoverEvent>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <algorithm>
#include <utility>

namespace moodboost::qml {

namespace {

constexpr int kMaskGlyph = 0x2022; // bullet

bool isControlCharacter(const QChar& ch)
{
    return ch.category() == QChar::Other_Control || ch == QLatin1Char('\n') || ch == QLatin1Char('\r')
           || ch == QLatin1Char('\t');
}

QString sanitizedPassphraseText(const QString& raw)
{
    QString clean;
    clean.reserve(raw.size());
    for (const QChar ch : raw) {
        if (!isControlCharacter(ch)) {
            clean.append(ch);
        }
    }
    return clean;
}

} // namespace

PassphraseField::PassphraseField(QQuickItem* parent)
    : QQuickPaintedItem(parent)
{
    setFlag(ItemAcceptsInputMethod, true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setActiveFocusOnTab(true);
    setAcceptHoverEvents(true);
    setCursor(Qt::IBeamCursor);
    setImplicitWidth(420);
    setImplicitHeight(40);
    setAntialiasing(true);
    setOpaquePainting(false);
    m_cursorBlinkTimer.setInterval(530);
    m_cursorBlinkTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_cursorBlinkTimer, &QTimer::timeout, this, [this]() {
        m_cursorBlinkVisible = !m_cursorBlinkVisible;
        update();
    });
    updateStrength();
}

PassphraseField::~PassphraseField()
{
    scrubText();
}

void PassphraseField::setPlaceholder(const QString& placeholder)
{
    if (m_placeholder == placeholder) {
        return;
    }
    m_placeholder = placeholder;
    emit placeholderChanged();
    update();
}

void PassphraseField::setRevealed(bool revealed)
{
    if (m_revealed == revealed) {
        return;
    }
    m_revealed = revealed;
    emit revealedChanged();
    update();
}

void PassphraseField::setFontFamily(const QString& family)
{
    if (m_fontFamily == family) {
        return;
    }
    m_fontFamily = family;
    refreshMetrics();
    emit styleChanged();
    update();
}

void PassphraseField::setFontPixelSize(int size)
{
    const int bounded = qBound(10, size, 48);
    if (m_fontPixelSize == bounded) {
        return;
    }
    m_fontPixelSize = bounded;
    refreshMetrics();
    emit styleChanged();
    update();
}

void PassphraseField::setTextColor(const QColor& color)
{
    if (m_textColor == color) return;
    m_textColor = color;
    emit styleChanged();
    update();
}

void PassphraseField::setMutedColor(const QColor& color)
{
    if (m_mutedColor == color) return;
    m_mutedColor = color;
    emit styleChanged();
    update();
}

void PassphraseField::setBackgroundColor(const QColor& color)
{
    if (m_backgroundColor == color) return;
    m_backgroundColor = color;
    emit styleChanged();
    update();
}

void PassphraseField::setBorderColor(const QColor& color)
{
    if (m_borderColor == color) return;
    m_borderColor = color;
    emit styleChanged();
    update();
}

void PassphraseField::setAccentColor(const QColor& color)
{
    if (m_accentColor == color) return;
    m_accentColor = color;
    emit styleChanged();
    update();
}

QFont PassphraseField::textFont() const
{
    QFont f;
    const Theme* theme = Theme::instance();
    const QString family = !m_fontFamily.isEmpty()
                               ? m_fontFamily
                               : (theme ? theme->fontFamily() : QStringLiteral("Inter"));
    f.setFamily(family);
    f.setPixelSize(m_fontPixelSize > 0 ? m_fontPixelSize : (theme ? theme->bodySize() : 14));
    return f;
}

QColor PassphraseField::effective(const QColor& value, const QColor& fallback) const
{
    return value.isValid() ? value : fallback;
}

void PassphraseField::refreshMetrics()
{
    const QFontMetricsF fm(textFont());
    qreal width = 0.0;
    for (int i = 0; i < m_text.size(); ++i) {
        width += fm.horizontalAdvance(m_revealed ? m_text.at(i) : QChar(kMaskGlyph));
    }
    m_textWidth = width;
}

void PassphraseField::scrubText()
{
    if (!m_text.isEmpty()) {
        m_text.fill(QChar(0));
        m_text.clear();
    }
    m_text.squeeze();
    m_cursor = 0;
    m_anchor = 0;
    m_scrollX = 0.0;
    m_textWidth = 0.0;
}

void PassphraseField::notifyEdited()
{
    refreshMetrics();
    updateStrength();
    emit edited();
    updateInputMethod(Qt::ImQueryInput);
    resetCursorBlink();
}

void PassphraseField::resetCursorBlink()
{
    m_cursorBlinkVisible = true;
    if (hasActiveFocus()) {
        m_cursorBlinkTimer.start();
    } else {
        m_cursorBlinkTimer.stop();
    }
    update();
}

void PassphraseField::updateStrength()
{
    QString feedback;
    const int score = CryptoUtils::evaluatePassphraseStrength(m_text, &feedback);
    m_strengthScore = score;
    m_strengthFeedback = feedback;
}

void PassphraseField::clear()
{
    scrubText();
    m_strengthScore = 0;
    m_strengthFeedback = QString();
    emit edited();
    updateInputMethod(Qt::ImQueryInput);
    update();
}

bool PassphraseField::equalsPassphrase(const PassphraseField& other) const
{
    QByteArray a = m_text.toUtf8();
    QByteArray b = other.m_text.toUtf8();
    const bool sameLength = (a.size() == b.size());
    const int maxLen = qMax(a.size(), b.size());
    unsigned char diff = sameLength ? 0 : 1;
    for (int i = 0; i < maxLen; ++i) {
        const unsigned char av = i < a.size() ? static_cast<unsigned char>(a.at(i)) : 0;
        const unsigned char bv = i < b.size() ? static_cast<unsigned char>(b.at(i)) : 0;
        diff |= static_cast<unsigned char>(av ^ bv);
    }
    a.fill('\0');
    b.fill('\0');
    return diff == 0;
}

SecureByteBuffer PassphraseField::takePassphrase()
{
    SecureByteBuffer buffer = secureFromQStringAndClear(m_text);
    m_cursor = 0;
    m_anchor = 0;
    m_scrollX = 0.0;
    m_textWidth = 0.0;
    m_strengthScore = 0;
    m_strengthFeedback.clear();
    emit edited();
    updateInputMethod(Qt::ImQueryInput);
    update();
    return buffer;
}

void PassphraseField::insertText(const QString& raw)
{
    const QString text = sanitizedPassphraseText(raw);
    if (text.isEmpty()) {
        return;
    }
    deleteSelection();
    m_text.insert(m_cursor, text);
    m_cursor += text.size();
    m_anchor = m_cursor;
    notifyEdited();
}

void PassphraseField::deleteSelection()
{
    if (m_cursor == m_anchor) {
        return;
    }
    const int start = qMin(m_cursor, m_anchor);
    const int end = qMax(m_cursor, m_anchor);
    m_text.remove(start, end - start);
    m_cursor = start;
    m_anchor = start;
}

void PassphraseField::deleteBackward()
{
    if (m_cursor != m_anchor) {
        deleteSelection();
        notifyEdited();
        return;
    }
    if (m_cursor <= 0) {
        return;
    }
    m_text.remove(m_cursor - 1, 1);
    --m_cursor;
    m_anchor = m_cursor;
    notifyEdited();
}

void PassphraseField::deleteForward()
{
    if (m_cursor != m_anchor) {
        deleteSelection();
        notifyEdited();
        return;
    }
    if (m_cursor >= m_text.size()) {
        return;
    }
    m_text.remove(m_cursor, 1);
    m_anchor = m_cursor;
    notifyEdited();
}

void PassphraseField::moveCursor(int next, bool keepSelection)
{
    m_cursor = std::clamp(next, 0, static_cast<int>(m_text.size()));
    if (!keepSelection) {
        m_anchor = m_cursor;
    }
    updateInputMethod(Qt::ImCursorPosition);
    resetCursorBlink();
}

void PassphraseField::selectAll()
{
    m_anchor = 0;
    m_cursor = m_text.size();
    updateInputMethod(Qt::ImCursorPosition);
    resetCursorBlink();
}

void PassphraseField::copySelection(bool cut)
{
    if (m_cursor == m_anchor) {
        return;
    }
    const int start = qMin(m_cursor, m_anchor);
    const int end = qMax(m_cursor, m_anchor);
    if (QClipboard* clipboard = QGuiApplication::clipboard()) {
        clipboard->setText(m_text.mid(start, end - start));
    }
    if (cut) {
        deleteSelection();
        notifyEdited();
    }
}

void PassphraseField::pasteClipboard()
{
    if (QClipboard* clipboard = QGuiApplication::clipboard()) {
        insertText(clipboard->text());
    }
}

void PassphraseField::keyPressEvent(QKeyEvent* event)
{
    if (!event) {
        return;
    }
    const bool ctrl = event->modifiers().testFlag(Qt::ControlModifier);
    const bool shift = event->modifiers().testFlag(Qt::ShiftModifier);
    const bool alt = event->modifiers().testFlag(Qt::AltModifier);
    const bool meta = event->modifiers().testFlag(Qt::MetaModifier);

    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (!ctrl && !alt) {
            emit submitRequested();
            event->accept();
            return;
        }
        break;
    case Qt::Key_Escape:
        event->ignore();
        return;
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        event->ignore();
        return;
    case Qt::Key_Left:
        if (m_text.isEmpty()) break;
        moveCursor(m_cursor - 1, shift);
        event->accept();
        return;
    case Qt::Key_Right:
        if (m_text.isEmpty()) break;
        moveCursor(m_cursor + 1, shift);
        event->accept();
        return;
    case Qt::Key_Home:
        moveCursor(0, shift);
        event->accept();
        return;
    case Qt::Key_End:
        moveCursor(m_text.size(), shift);
        event->accept();
        return;
    case Qt::Key_Backspace:
        if (ctrl) {
            // Delete the previous word.
            if (m_cursor != m_anchor) {
                deleteSelection();
                notifyEdited();
            } else if (m_cursor > 0) {
                int pos = m_cursor;
                while (pos > 0 && m_text.at(pos - 1).isSpace()) --pos;
                while (pos > 0 && !m_text.at(pos - 1).isSpace()) --pos;
                m_text.remove(pos, m_cursor - pos);
                m_cursor = pos;
                m_anchor = pos;
                notifyEdited();
            }
        } else {
            deleteBackward();
        }
        event->accept();
        return;
    case Qt::Key_Delete:
        deleteForward();
        event->accept();
        return;
    default:
        break;
    }

    if (ctrl && !alt) {
        if (event->key() == Qt::Key_A) {
            selectAll();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_C) {
            copySelection(false);
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_X) {
            copySelection(true);
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_V) {
            pasteClipboard();
            event->accept();
            return;
        }
    }
    if (ctrl || alt || meta) {
        event->ignore();
        return;
    }

    const QString text = event->text();
    if (!text.isEmpty() && !isControlCharacter(text.front())) {
        insertText(text);
        event->accept();
        return;
    }
    event->ignore();
}

void PassphraseField::inputMethodEvent(QInputMethodEvent* event)
{
    if (!event) {
        return;
    }
    if (!event->commitString().isEmpty()) {
        insertText(event->commitString());
    }
    event->accept();
}

QVariant PassphraseField::inputMethodQuery(Qt::InputMethodQuery query) const
{
    switch (query) {
    case Qt::ImEnabled:
        return true;
    case Qt::ImCursorRectangle:
        return QRectF(xForIndex(m_cursor), 9.0, 2.0, qMax(18.0, height() - 18.0));
    case Qt::ImFont:
        return textFont();
    case Qt::ImCursorPosition:
        return m_cursor;
    case Qt::ImAnchorPosition:
        return m_anchor;
    case Qt::ImHints:
        return static_cast<int>(Qt::ImhNoPredictiveText | Qt::ImhSensitiveData
                                | (m_revealed ? Qt::ImhNone : Qt::ImhHiddenText));
    case Qt::ImSurroundingText:
        return QString();
    case Qt::ImCurrentSelection:
        return QString();
    default:
        return QQuickPaintedItem::inputMethodQuery(query);
    }
}

qreal PassphraseField::xForIndex(int index) const
{
    const QFontMetricsF fm(textFont());
    const int clamped = std::clamp(index, 0, static_cast<int>(m_text.size()));
    qreal width = 0.0;
    if (m_revealed) {
        width = fm.horizontalAdvance(m_text.left(clamped));
    } else {
        width = fm.horizontalAdvance(QChar(kMaskGlyph)) * clamped;
    }
    return 14.0 - m_scrollX + width;
}

int PassphraseField::cursorIndexAt(const QPointF& pos) const
{
    const QFontMetricsF fm(textFont());
    const qreal step = m_revealed ? fm.averageCharWidth() : fm.horizontalAdvance(QChar(kMaskGlyph));
    if (step <= 0.01) {
        return 0;
    }
    const qreal local = pos.x() - 14.0 + m_scrollX;
    int index = qRound(local / step);
    return std::clamp(index, 0, static_cast<int>(m_text.size()));
}

QRectF PassphraseField::eyeRect() const
{
    return QRectF(width() - 42.0, (height() - 32.0) * 0.5, 32.0, 32.0);
}

bool PassphraseField::inEye(const QPointF& pos) const
{
    return eyeRect().contains(pos);
}

void PassphraseField::mousePressEvent(QMouseEvent* event)
{
    if (!event) {
        return;
    }
    forceActiveFocus(Qt::MouseFocusReason);
    const QPointF pos = event->position();
    if (inEye(pos)) {
        setRevealed(!m_revealed);
        resetCursorBlink();
        event->accept();
        return;
    }
    const int index = cursorIndexAt(pos);
    if (event->modifiers().testFlag(Qt::ShiftModifier)) {
        m_cursor = index;
    } else {
        m_cursor = index;
        m_anchor = index;
    }
    m_dragging = true;
    resetCursorBlink();
    event->accept();
}

void PassphraseField::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (!event) {
        return;
    }
    if (inEye(event->position())) {
        setRevealed(!m_revealed);
    } else {
        selectAll();
    }
    event->accept();
}

void PassphraseField::mouseMoveEvent(QMouseEvent* event)
{
    if (!event) {
        return;
    }
    if (m_dragging) {
        m_cursor = cursorIndexAt(event->position());
        update();
        updateInputMethod(Qt::ImCursorPosition);
    }
    event->accept();
}

void PassphraseField::mouseReleaseEvent(QMouseEvent* event)
{
    m_dragging = false;
    if (event) {
        event->accept();
    }
}

void PassphraseField::hoverMoveEvent(QHoverEvent* event)
{
    if (!event) {
        return;
    }
    const bool overEye = inEye(event->position());
    if (overEye != m_hoverEye) {
        m_hoverEye = overEye;
        setCursor(overEye ? Qt::PointingHandCursor : Qt::IBeamCursor);
        update();
    }
    event->accept();
}

void PassphraseField::hoverLeaveEvent(QHoverEvent* event)
{
    if (m_hoverEye) {
        m_hoverEye = false;
        setCursor(Qt::IBeamCursor);
        update();
    }
    if (event) {
        event->accept();
    }
}

void PassphraseField::focusInEvent(QFocusEvent* event)
{
    QQuickPaintedItem::focusInEvent(event);
    resetCursorBlink();
}

void PassphraseField::focusOutEvent(QFocusEvent* event)
{
    QQuickPaintedItem::focusOutEvent(event);
    m_dragging = false;
    m_cursorBlinkTimer.stop();
    m_cursorBlinkVisible = false;
    update();
}

void PassphraseField::paint(QPainter* painter)
{
    if (!painter) {
        return;
    }
    const Theme* theme = Theme::instance();
    const QColor textCol = effective(m_textColor, theme ? theme->text() : QColor(Qt::black));
    const QColor mutedCol = effective(m_mutedColor, theme ? theme->subtext() : textCol);
    const QColor bgCol = effective(m_backgroundColor, theme ? theme->surface0() : QColor(Qt::white));
    const QColor borderCol = effective(m_borderColor, theme ? theme->surface1() : mutedCol);
    const QColor accentCol = effective(m_accentColor, theme ? theme->accent() : textCol);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const qreal radius = theme ? theme->inputRadius() : 10.0;
    const QRectF frame = QRectF(0.5, 0.5, width() - 1.0, height() - 1.0);
    painter->setBrush(bgCol);
    painter->setPen(QPen(hasActiveFocus() ? accentCol : borderCol, hasActiveFocus() ? 2.0 : 1.0));
    painter->drawRoundedRect(frame, radius, radius);

    const qreal fieldRight = width() - 48.0;
    const qreal textTop = 0.0;
    const qreal textHeight = height();
    QFont f = textFont();
    painter->setFont(f);
    const QFontMetricsF fm(f);
    const qreal baseline = textTop + (textHeight + fm.ascent() - fm.descent()) * 0.5;

    // Compute horizontal scroll so the cursor stays visible.
    const qreal visibleWidth = qMax<qreal>(16.0, fieldRight - 14.0);
    const qreal cursorX = 14.0 + (m_revealed ? fm.horizontalAdvance(m_text.left(m_cursor))
                                              : fm.horizontalAdvance(QChar(kMaskGlyph)) * m_cursor)
                          - m_scrollX;
    if (cursorX < 14.0) {
        m_scrollX = qMax<qreal>(0.0, m_scrollX + (cursorX - 14.0));
    } else if (cursorX > 14.0 + visibleWidth - 2.0) {
        m_scrollX += cursorX - (14.0 + visibleWidth - 2.0);
    }
    m_scrollX = std::clamp(m_scrollX, 0.0, qMax<qreal>(0.0, m_textWidth - visibleWidth));

    painter->save();
    QPainterPath clip;
    clip.addRect(QRectF(2.0, 2.0, qMax<qreal>(0.0, fieldRight - 2.0), height() - 4.0));
    painter->setClipPath(clip);

    if (m_text.isEmpty()) {
        painter->setPen(mutedCol);
        painter->drawText(QPointF(14.0, baseline), m_placeholder);
    } else {
        // Draw selection highlight (subtle accent tint).
        if (m_cursor != m_anchor) {
            const int start = qMin(m_cursor, m_anchor);
            const int end = qMax(m_cursor, m_anchor);
            const qreal x1 = 14.0 + (m_revealed ? fm.horizontalAdvance(m_text.left(start))
                                                : fm.horizontalAdvance(QChar(kMaskGlyph)) * start) - m_scrollX;
            const qreal x2 = 14.0 + (m_revealed ? fm.horizontalAdvance(m_text.left(end))
                                                : fm.horizontalAdvance(QChar(kMaskGlyph)) * end) - m_scrollX;
            QColor sel = accentCol;
            sel.setAlphaF(0.24f);
            painter->fillRect(QRectF(x1, (height() - fm.height()) * 0.5, x2 - x1, fm.height()), sel);
        }

        if (m_revealed) {
            painter->setPen(textCol);
            painter->drawText(QPointF(14.0 - m_scrollX, baseline), m_text);
        } else {
            painter->setPen(textCol);
            for (int i = 0; i < m_text.size(); ++i) {
                const qreal x = 14.0 + fm.horizontalAdvance(QChar(kMaskGlyph)) * i - m_scrollX;
                painter->drawText(QPointF(x, baseline), QString(QChar(kMaskGlyph)));
            }
        }
    }

    if (hasActiveFocus() && m_cursorBlinkVisible) {
        const qreal caretX = 14.0 + (m_revealed ? fm.horizontalAdvance(m_text.left(m_cursor))
                                                 : fm.horizontalAdvance(QChar(kMaskGlyph)) * m_cursor)
                              - m_scrollX;
        painter->setPen(QPen(accentCol, 1.5));
        painter->drawLine(QPointF(caretX, height() * 0.25), QPointF(caretX, height() * 0.75));
    }
    painter->restore();

    // Eye toggle (drawn, no external image needed).
    const QRectF eye = eyeRect();
    const QPointF center = eye.center();
    const QColor eyeColor = m_hoverEye ? accentCol : mutedCol;
    painter->setPen(QPen(eyeColor, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(Qt::NoBrush);
    QPainterPath almond;
    almond.moveTo(center.x() - 8.0, center.y());
    almond.cubicTo(center.x() - 4.2, center.y() - 5.2, center.x() + 4.2, center.y() - 5.2,
                   center.x() + 8.0, center.y());
    almond.cubicTo(center.x() + 4.2, center.y() + 5.2, center.x() - 4.2, center.y() + 5.2,
                   center.x() - 8.0, center.y());
    painter->drawPath(almond);
    painter->drawEllipse(center, 2.4, 2.4);
    if (!m_revealed) {
        painter->drawLine(QPointF(center.x() - 6.5, center.y() + 6.0),
                          QPointF(center.x() + 6.5, center.y() - 6.0));
    }

    painter->restore();
}

} // namespace moodboost::qml
