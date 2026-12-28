// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Export.h"

#include "core/SecureBuffer.h"

#include <QColor>
#include <QQuickPaintedItem>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <optional>

namespace moodboost::qml {

/// Secure passphrase entry for QML.
///
/// The typed passphrase lives only inside this C++ item. It is never exposed
/// as a QML property or signal. QML receives only non-secret metadata
/// (length, hasText, strengthScore, strengthFeedback). On submit, the owning
/// bridge calls takePassphrase(), which moves the UTF-8 bytes into a
/// SecureByteBuffer and immediately clears and recreates the editor state.
class MOODBOOST_QML_API PassphraseField : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString placeholder READ placeholder WRITE setPlaceholder NOTIFY placeholderChanged)
    Q_PROPERTY(bool revealed READ revealed WRITE setRevealed NOTIFY revealedChanged)
    Q_PROPERTY(bool hasText READ hasText NOTIFY edited)
    Q_PROPERTY(int length READ length NOTIFY edited)
    Q_PROPERTY(int strengthScore READ strengthScore NOTIFY edited)
    Q_PROPERTY(QString strengthFeedback READ strengthFeedback NOTIFY edited)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY styleChanged)
    Q_PROPERTY(int fontPixelSize READ fontPixelSize WRITE setFontPixelSize NOTIFY styleChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY styleChanged)
    Q_PROPERTY(QColor mutedColor READ mutedColor WRITE setMutedColor NOTIFY styleChanged)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY styleChanged)
    Q_PROPERTY(QColor borderColor READ borderColor WRITE setBorderColor NOTIFY styleChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY styleChanged)

public:
    explicit PassphraseField(QQuickItem* parent = nullptr);
    ~PassphraseField() override;

    QString placeholder() const { return m_placeholder; }
    void setPlaceholder(const QString& placeholder);
    bool revealed() const { return m_revealed; }
    void setRevealed(bool revealed);
    bool hasText() const { return !m_text.isEmpty(); }
    int length() const { return m_text.size(); }
    int strengthScore() const { return m_strengthScore; }
    QString strengthFeedback() const { return m_strengthFeedback; }

    QString fontFamily() const { return m_fontFamily; }
    void setFontFamily(const QString& family);
    int fontPixelSize() const { return m_fontPixelSize; }
    void setFontPixelSize(int size);
    QColor textColor() const { return m_textColor; }
    void setTextColor(const QColor& color);
    QColor mutedColor() const { return m_mutedColor; }
    void setMutedColor(const QColor& color);
    QColor backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(const QColor& color);
    QColor borderColor() const { return m_borderColor; }
    void setBorderColor(const QColor& color);
    QColor accentColor() const { return m_accentColor; }
    void setAccentColor(const QColor& color);

    /// Empties, wipes and resets the editor. Callable from QML.
    Q_INVOKABLE void clear();

    /// Non-secret validation helpers usable from bridge C++ only.
    bool equalsPassphrase(const PassphraseField& other) const;
    SecureByteBuffer takePassphrase();

    void paint(QPainter* painter) override;

signals:
    void placeholderChanged();
    void revealedChanged();
    void edited();
    void styleChanged();
    void submitRequested();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void inputMethodEvent(QInputMethodEvent* event) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

private:
    bool isRevealedMode() const;
    QRectF eyeRect() const;
    bool inEye(const QPointF& pos) const;
    int cursorIndexAt(const QPointF& pos) const;
    qreal xForIndex(int index) const;
    QFont textFont() const;
    QColor effective(const QColor& value, const QColor& fallback) const;
    void insertText(const QString& text);
    void deleteSelection();
    void deleteBackward();
    void deleteForward();
    void moveCursor(int next, bool keepSelection);
    void selectAll();
    void copySelection(bool cut);
    void pasteClipboard();
    void updateStrength();
    void refreshMetrics();
    void scrubText();
    void notifyEdited();
    void resetCursorBlink();

    QString m_text;
    QString m_placeholder;
    int m_cursor = 0;
    int m_anchor = 0;
    qreal m_scrollX = 0.0;
    qreal m_textWidth = 0.0;
    bool m_revealed = false;
    bool m_hoverEye = false;
    bool m_dragging = false;
    bool m_cursorBlinkVisible = true;
    QTimer m_cursorBlinkTimer;
    int m_strengthScore = 0;
    QString m_strengthFeedback;

    QString m_fontFamily;
    int m_fontPixelSize = 0;
    QColor m_textColor;
    QColor m_mutedColor;
    QColor m_backgroundColor;
    QColor m_borderColor;
    QColor m_accentColor;
};

} // namespace moodboost::qml
