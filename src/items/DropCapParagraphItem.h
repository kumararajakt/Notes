#pragma once

#include "core/InlineFormatController.h"

#include <QColor>
#include <QFont>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QString>
#include <QTextDocument>
#include <QTextLayout>
#include <QTimer>
#include <QVector>

namespace notes {

class DropCapParagraphItem : public QQuickPaintedItem
{
    Q_OBJECT

    Q_PROPERTY(QString markdownText READ markdownText WRITE setMarkdownText NOTIFY markdownTextChanged)
    Q_PROPERTY(int revision READ revision WRITE setRevision NOTIFY revisionChanged)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY styleChanged)
    Q_PROPERTY(QString serifFontFamily READ serifFontFamily WRITE setSerifFontFamily NOTIFY styleChanged)
    Q_PROPERTY(QString monoFontFamily READ monoFontFamily WRITE setMonoFontFamily NOTIFY styleChanged)
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY styleChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY styleChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY styleChanged)
    Q_PROPERTY(QColor selectionColor READ selectionColor WRITE setSelectionColor NOTIFY styleChanged)
    Q_PROPERTY(QColor codeBackground READ codeBackground WRITE setCodeBackground NOTIFY styleChanged)
    Q_PROPERTY(QColor highlightBackground READ highlightBackground WRITE setHighlightBackground NOTIFY styleChanged)
    Q_PROPERTY(QColor placeholderColor READ placeholderColor WRITE setPlaceholderColor NOTIFY styleChanged)

    Q_PROPERTY(int cursorPosition READ cursorPosition WRITE setCursorPosition NOTIFY cursorChanged)
    Q_PROPERTY(int selectionStart READ selectionStart NOTIFY selectionChanged)
    Q_PROPERTY(int selectionEnd READ selectionEnd NOTIFY selectionChanged)
    Q_PROPERTY(int length READ length NOTIFY textLengthChanged)
    Q_PROPERTY(InlineFormatController *formatController READ formatController CONSTANT)

public:
    explicit DropCapParagraphItem(QQuickItem *parent = nullptr);

    QString markdownText() const { return m_formatCtrl.markdownText(); }
    void setMarkdownText(const QString &md);

    int revision() const { return m_formatCtrl.revision(); }
    void setRevision(int rev);

    QString fontFamily() const { return m_fontFamily; }
    void setFontFamily(const QString &f);

    QString serifFontFamily() const { return m_serifFontFamily; }
    void setSerifFontFamily(const QString &f);

    QString monoFontFamily() const { return m_monoFontFamily; }
    void setMonoFontFamily(const QString &f);

    int fontSize() const { return m_fontSize; }
    void setFontSize(int px);

    QColor textColor() const { return m_textColor; }
    void setTextColor(const QColor &c);

    QColor accentColor() const { return m_accentColor; }
    void setAccentColor(const QColor &c);

    QColor selectionColor() const { return m_selectionColor; }
    void setSelectionColor(const QColor &c);

    QColor codeBackground() const { return m_codeBg; }
    void setCodeBackground(const QColor &c);

    QColor highlightBackground() const { return m_highlightBg; }
    void setHighlightBackground(const QColor &c);

    QColor placeholderColor() const { return m_placeholderColor; }
    void setPlaceholderColor(const QColor &c);

    int cursorPosition() const { return m_cursorPos; }
    void setCursorPosition(int pos);

    int selectionStart() const { return std::min(m_anchorPos, m_cursorPos); }
    int selectionEnd() const { return std::max(m_anchorPos, m_cursorPos); }
    int length() const;

    InlineFormatController *formatController() { return &m_formatCtrl; }

    Q_INVOKABLE void focusAt(int pos);
    Q_INVOKABLE void select(int start, int end);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE QRectF positionToRectangle(int pos) const;

    // Layout inspection API (used by unit tests to verify true wrapping around Drop Cap)
    QString dropCapGlyph() const { return m_dropCapGlyph; }
    qreal dropCapAdvance() const { return m_dropCapAdvance; }
    qreal dropCapBoxHeight() const { return m_dropCapHeight; }
    int wrappedLineCount() const { return m_lines.size(); }
    qreal wrappedLineWidth(int lineIndex) const;
    qreal wrappedLineX(int lineIndex) const;
    int hitTest(const QPointF &pt) const;
    void relayoutNow() { rebuildLayout(); }

    void paint(QPainter *painter) override;

signals:
    void markdownTextChanged();
    void revisionChanged();
    void styleChanged();
    void cursorChanged();
    void selectionChanged();
    void textLengthChanged();

    void markdownEdited(const QString &newMarkdown);
    void splitRequested(const QString &beforeMarkdown, const QString &afterMarkdown);
    void backspaceAtStartRequested();
    void navigateAdjacentRequested(int delta);
    void undoRequested();
    void redoRequested();
    void pasteImageRequested();
    void openLinkEditorRequested();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void inputMethodEvent(QInputMethodEvent *event) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

private:
    struct VisualLine {
        int textStart = 0;   // Offset in body text (excluding first grapheme)
        int textLength = 0;
        qreal x = 0.0;
        qreal y = 0.0;
        qreal width = 0.0;
        qreal height = 0.0;
        qreal ascent = 0.0;
    };

    void rebuildLayout();
    void deleteSelectionOrRange(int from, int to);
    void insertPlainTextAtCursor(const QString &text);
    void setCursorAndAnchor(int pos, bool keepAnchor);
    int findWordStart(int pos) const;
    int findWordEnd(int pos) const;
    int moveVertical(int delta);
    QFont bodyFont() const;
    QFont dropCapFont() const;

    QTextDocument m_doc;
    InlineFormatController m_formatCtrl;

    QString m_fontFamily = QStringLiteral("Sans");
    QString m_serifFontFamily = QStringLiteral("DejaVu Serif");
    QString m_monoFontFamily = QStringLiteral("Monospace");
    int m_fontSize = 15;
    QColor m_textColor = QColor(QStringLiteral("#222222"));
    QColor m_accentColor = QColor(QStringLiteral("#3b82f6"));
    QColor m_selectionColor = QColor(59, 130, 246, 70);
    QColor m_codeBg = QColor(0, 0, 0, 18);
    QColor m_highlightBg = QColor(255, 224, 102, 110);
    QColor m_placeholderColor = QColor(128, 128, 128, 140);

    // Computed typographical layout
    QString m_dropCapGlyph;
    int m_firstGraphemeLen = 0;
    qreal m_dropCapFontPx = 54.0;
    qreal m_dropCapAdvance = 0.0;
    qreal m_dropCapHeight = 0.0;
    qreal m_dropCapBaselineY = 0.0;
    qreal m_dropCapDrawX = 0.0;
    qreal m_bodyLineHeight = 22.0;

    QTextLayout m_bodyLayout;
    QVector<VisualLine> m_lines;

    int m_cursorPos = 0;
    int m_anchorPos = 0;
    bool m_caretVisible = true;
    QTimer m_caretTimer;
    bool m_draggingSelection = false;
};

} // namespace notes
