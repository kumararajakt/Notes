#include "items/DropCapParagraphItem.h"

#include <QClipboard>
#include <QCursor>
#include <QDesktopServices>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QTextBlock>
#include <QTextBoundaryFinder>
#include <QTextCursor>
#include <QTextFragment>
#include <QTextOption>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace notes {

DropCapParagraphItem::DropCapParagraphItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setFlag(ItemAcceptsInputMethod, true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setActiveFocusOnTab(true);
    setCursor(QCursor(Qt::IBeamCursor));
    setAntialiasing(true);

    m_formatCtrl.setBlockType(QStringLiteral("paragraph"));
    m_formatCtrl.attachQTextDocument(&m_doc);

    connect(&m_formatCtrl, &InlineFormatController::markdownEdited, this, [this](const QString &md) {
        rebuildLayout();
        emit textLengthChanged();
        emit markdownEdited(md);
    });
    connect(&m_formatCtrl, &InlineFormatController::markdownTextChanged, this, &DropCapParagraphItem::markdownTextChanged);
    connect(&m_formatCtrl, &InlineFormatController::revisionChanged, this, [this]() {
        rebuildLayout();
        emit revisionChanged();
        emit textLengthChanged();
    });
    connect(&m_formatCtrl, &InlineFormatController::cursorPositionRequested, this, [this](int pos) {
        setCursorAndAnchor(pos, false);
    });
    connect(&m_doc, &QTextDocument::contentsChanged, this, [this]() {
        rebuildLayout();
    });

    m_caretTimer.setInterval(530);
    connect(&m_caretTimer, &QTimer::timeout, this, [this]() {
        m_caretVisible = !m_caretVisible;
        update();
    });

    rebuildLayout();
}

void DropCapParagraphItem::setMarkdownText(const QString &md)
{
    if (m_formatCtrl.markdownText() == md && m_doc.characterCount() > 1) {
        return;
    }
    m_formatCtrl.setMarkdownText(md);
    if (m_formatCtrl.serializeMarkdown() != md) {
        m_formatCtrl.setRevision(m_formatCtrl.revision() + 1);
    }
    rebuildLayout();
}

void DropCapParagraphItem::setRevision(int rev)
{
    m_formatCtrl.setRevision(rev);
    rebuildLayout();
}

void DropCapParagraphItem::setFontFamily(const QString &f)
{
    if (m_fontFamily == f) return;
    m_fontFamily = f;
    emit styleChanged();
    rebuildLayout();
}

void DropCapParagraphItem::setSerifFontFamily(const QString &f)
{
    if (m_serifFontFamily == f) return;
    m_serifFontFamily = f;
    emit styleChanged();
    rebuildLayout();
}

void DropCapParagraphItem::setMonoFontFamily(const QString &f)
{
    if (m_monoFontFamily == f) return;
    m_monoFontFamily = f;
    m_formatCtrl.setMonoFontFamily(f);
    emit styleChanged();
    rebuildLayout();
}

void DropCapParagraphItem::setFontSize(int px)
{
    if (m_fontSize == px || px < 10) return;
    m_fontSize = px;
    emit styleChanged();
    rebuildLayout();
}

void DropCapParagraphItem::setTextColor(const QColor &c)
{
    if (m_textColor == c) return;
    m_textColor = c;
    m_formatCtrl.setTextColor(c);
    emit styleChanged();
    update();
}

void DropCapParagraphItem::setAccentColor(const QColor &c)
{
    if (m_accentColor == c) return;
    m_accentColor = c;
    m_formatCtrl.setAccentColor(c);
    emit styleChanged();
    update();
}

void DropCapParagraphItem::setSelectionColor(const QColor &c)
{
    if (m_selectionColor == c) return;
    m_selectionColor = c;
    emit styleChanged();
    update();
}

void DropCapParagraphItem::setCodeBackground(const QColor &c)
{
    if (m_codeBg == c) return;
    m_codeBg = c;
    m_formatCtrl.setCodeBackground(c);
    emit styleChanged();
    rebuildLayout();
}

void DropCapParagraphItem::setHighlightBackground(const QColor &c)
{
    if (m_highlightBg == c) return;
    m_highlightBg = c;
    m_formatCtrl.setHighlightBackground(c);
    emit styleChanged();
    rebuildLayout();
}

void DropCapParagraphItem::setPlaceholderColor(const QColor &c)
{
    if (m_placeholderColor == c) return;
    m_placeholderColor = c;
    emit styleChanged();
    update();
}

int DropCapParagraphItem::length() const
{
    return m_doc.toPlainText().size();
}

void DropCapParagraphItem::setCursorPosition(int pos)
{
    setCursorAndAnchor(pos, false);
}

void DropCapParagraphItem::focusAt(int pos)
{
    forceActiveFocus();
    const int len = length();
    setCursorAndAnchor((pos < 0 || pos > len) ? len : pos, false);
}

void DropCapParagraphItem::select(int start, int end)
{
    const int len = length();
    m_anchorPos = std::clamp(start, 0, len);
    m_cursorPos = std::clamp(end, 0, len);
    m_formatCtrl.inspectSelection(selectionStart(), selectionEnd());
    emit cursorChanged();
    emit selectionChanged();
    update();
}

void DropCapParagraphItem::selectAll()
{
    select(0, length());
}

QFont DropCapParagraphItem::bodyFont() const
{
    QFont f(m_fontFamily);
    f.setPixelSize(m_fontSize);
    return f;
}

QFont DropCapParagraphItem::dropCapFont() const
{
    QFont f(m_serifFontFamily);
    f.setPixelSize(static_cast<int>(std::round(m_dropCapFontPx)));
    f.setWeight(QFont::DemiBold);
    return f;
}

void DropCapParagraphItem::rebuildLayout()
{
    const QString plain = m_doc.toPlainText();
    const qreal availWidth = std::max<qreal>(120.0, width() > 0 ? width() : 640.0);

    const QFont bFont = bodyFont();
    const QFontMetricsF bFm(bFont);
    m_bodyLineHeight = std::ceil(bFm.height() * 1.32);

    m_lines.clear();
    m_dropCapGlyph.clear();
    m_firstGraphemeLen = 0;
    m_dropCapAdvance = 0.0;
    m_dropCapHeight = 0.0;

    if (plain.isEmpty()) {
        m_bodyLayout.clearLayout();
        m_bodyLayout.setText(QString());
        setImplicitHeight(m_bodyLineHeight * 2.2);
        update();
        return;
    }

    // Extract first Unicode grapheme cluster for the Drop Cap
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, plain);
    finder.toStart();
    const int nextBoundary = finder.toNextBoundary();
    m_firstGraphemeLen = (nextBoundary > 0) ? nextBoundary : 1;
    m_dropCapGlyph = plain.left(m_firstGraphemeLen);

    // Target 3 body lines of visual Drop Cap height
    const qreal targetCapHeight = m_bodyLineHeight * 2.0 + bFm.capHeight();
    // Compute serif pixel size so capHeight matches targetCapHeight optically
    QFont probe(m_serifFontFamily);
    probe.setPixelSize(100);
    probe.setWeight(QFont::DemiBold);
    const QFontMetricsF probeFm(probe);
    const qreal capRatio = (probeFm.capHeight() > 1.0) ? (probeFm.capHeight() / 100.0) : 0.72;
    m_dropCapFontPx = std::clamp(targetCapHeight / capRatio, 36.0, 96.0);

    const QFont dcFont = dropCapFont();
    const QFontMetricsF dcFm(dcFont);
    const QRectF tight = dcFm.tightBoundingRect(m_dropCapGlyph);

    const qreal glyphWidth = std::max(tight.width(), dcFm.horizontalAdvance(m_dropCapGlyph) * 0.78);
    // Align top of Drop Cap visually with cap top of line 1, and baseline cleanly with line 3
    const qreal line1CapTop = (m_bodyLineHeight - bFm.height()) * 0.5 + (bFm.ascent() - bFm.capHeight());
    m_dropCapBaselineY = line1CapTop + dcFm.capHeight();
    m_dropCapDrawX = -tight.left(); // Optical left alignment flush with margin
    m_dropCapAdvance = std::ceil(glyphWidth) + 12.0;
    m_dropCapHeight = m_bodyLineHeight * 3.0 - 2.0;

    // Build body text layout for remaining characters after first grapheme
    const QString bodyText = plain.mid(m_firstGraphemeLen);
    QString layoutText = bodyText;
    layoutText.replace(QLatin1Char('\n'), QChar(QChar::LineSeparator));

    m_bodyLayout.clearLayout();
    m_bodyLayout.setFont(bFont);
    m_bodyLayout.setText(layoutText);

    QTextOption opt;
    opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    m_bodyLayout.setTextOption(opt);

    // Transfer rich QTextCharFormat spans from QTextDocument into QTextLayout::FormatRange
    QList<QTextLayout::FormatRange> formats;
    for (QTextBlock blk = m_doc.begin(); blk.isValid(); blk = blk.next()) {
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid()) continue;
            const int fStart = frag.position();
            const int fEnd = fStart + frag.length();
            if (fEnd <= m_firstGraphemeLen) continue;

            const int clippedStart = std::max(fStart, m_firstGraphemeLen) - m_firstGraphemeLen;
            const int clippedLen = (fEnd - m_firstGraphemeLen) - clippedStart;
            if (clippedLen <= 0) continue;

            QTextLayout::FormatRange range;
            range.start = clippedStart;
            range.length = clippedLen;
            range.format = frag.charFormat();
            formats.append(range);
        }
    }
    m_bodyLayout.setFormats(formats);

    // Line-by-line placement: wrap beside the Drop Cap box while y < m_dropCapHeight, then full width!
    m_bodyLayout.beginLayout();
    qreal y = 0.0;
    while (true) {
        QTextLine line = m_bodyLayout.createLine();
        if (!line.isValid()) {
            break;
        }
        const bool besideDropCap = (y + 1.0 < m_dropCapHeight);
        const qreal lineX = besideDropCap ? m_dropCapAdvance : 0.0;
        const qreal lineW = std::max<qreal>(40.0, availWidth - lineX);
        line.setLineWidth(lineW);
        line.setPosition(QPointF(lineX, y));

        VisualLine vl;
        vl.textStart = line.textStart();
        vl.textLength = line.textLength();
        vl.x = lineX;
        vl.y = y;
        vl.width = lineW;
        vl.height = m_bodyLineHeight;
        vl.ascent = line.ascent();
        m_lines.append(vl);

        y += m_bodyLineHeight;
    }
    m_bodyLayout.endLayout();

    const qreal totalH = std::max(m_dropCapHeight, y) + 6.0;
    setImplicitHeight(totalH);

    // Clamp cursor/anchor if document shrank
    const int len = plain.size();
    m_cursorPos = std::clamp(m_cursorPos, 0, len);
    m_anchorPos = std::clamp(m_anchorPos, 0, len);

    update();
}

qreal DropCapParagraphItem::wrappedLineWidth(int lineIndex) const
{
    if (lineIndex < 0 || lineIndex >= m_lines.size()) return 0.0;
    return m_lines[lineIndex].width;
}

qreal DropCapParagraphItem::wrappedLineX(int lineIndex) const
{
    if (lineIndex < 0 || lineIndex >= m_lines.size()) return 0.0;
    return m_lines[lineIndex].x;
}

QRectF DropCapParagraphItem::positionToRectangle(int pos) const
{
    const int len = length();
    const int p = std::clamp(pos, 0, len);

    if (len == 0) {
        return QRectF(0, 0, 2, m_bodyLineHeight);
    }

    if (p == 0) {
        return QRectF(0, 0, 2, m_dropCapHeight);
    }
    if (p <= m_firstGraphemeLen) {
        return QRectF(m_dropCapAdvance - 6.0, 0, 2, m_bodyLineHeight);
    }

    const int bodyPos = p - m_firstGraphemeLen;
    for (int i = 0; i < m_bodyLayout.lineCount(); ++i) {
        const QTextLine line = m_bodyLayout.lineAt(i);
        const int ls = line.textStart();
        const int le = ls + line.textLength();
        if (bodyPos >= ls && (bodyPos < le || i == m_bodyLayout.lineCount() - 1)) {
            const qreal cx = line.x() + line.cursorToX(bodyPos);
            return QRectF(cx, line.y(), 2, m_bodyLineHeight);
        }
    }
    return QRectF(m_dropCapAdvance, 0, 2, m_bodyLineHeight);
}

int DropCapParagraphItem::hitTest(const QPointF &pt) const
{
    const int len = length();
    if (len == 0) {
        return 0;
    }

    // Clicked inside the Drop Cap glyph box
    if (pt.x() < m_dropCapAdvance - 4.0 && pt.y() < m_dropCapHeight) {
        return (pt.x() < m_dropCapAdvance * 0.45) ? 0 : m_firstGraphemeLen;
    }

    if (m_bodyLayout.lineCount() == 0) {
        return len;
    }

    for (int i = 0; i < m_bodyLayout.lineCount(); ++i) {
        const QTextLine line = m_bodyLayout.lineAt(i);
        if (pt.y() <= line.y() + m_bodyLineHeight || i == m_bodyLayout.lineCount() - 1) {
            const qreal localX = std::max<qreal>(0.0, pt.x() - line.x());
            const int bodyIdx = line.xToCursor(localX);
            return std::clamp(m_firstGraphemeLen + bodyIdx, 0, len);
        }
    }
    return len;
}

void DropCapParagraphItem::paint(QPainter *painter)
{
    painter->setRenderHint(QPainter::TextAntialiasing, true);
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QString plain = m_doc.toPlainText();

    if (plain.isEmpty()) {
        // Subtle editorial placeholder
        painter->setFont(bodyFont());
        painter->setPen(m_placeholderColor);
        painter->drawText(QRectF(0, 0, width(), m_bodyLineHeight),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          QStringLiteral("Start your opening Drop Cap paragraph..."));
        if (hasActiveFocus() && m_caretVisible) {
            painter->fillRect(QRectF(0, 2, 1.5, m_bodyLineHeight - 4), m_accentColor);
        }
        return;
    }

    const int selS = selectionStart();
    const int selE = selectionEnd();
    const bool hasSel = (selS != selE);

    // 1. Highlight Drop Cap glyph if covered by selection
    if (hasSel && selS < m_firstGraphemeLen && selE > 0) {
        painter->fillRect(QRectF(0, 0, m_dropCapAdvance - 8.0, m_dropCapHeight), m_selectionColor);
    }

    // 2. Paint oversized editorial serif Drop Cap glyph
    painter->setFont(dropCapFont());
    painter->setPen(m_textColor);
    painter->drawText(QPointF(m_dropCapDrawX, m_dropCapBaselineY), m_dropCapGlyph);

    // 3. Paint wrapped body text with rich formatting and selection highlight
    QList<QTextLayout::FormatRange> selections;
    if (hasSel && selE > m_firstGraphemeLen) {
        QTextLayout::FormatRange selRange;
        selRange.start = std::max(0, selS - m_firstGraphemeLen);
        selRange.length = (selE - m_firstGraphemeLen) - selRange.start;
        if (selRange.length > 0) {
            selRange.format.setBackground(m_selectionColor);
            selections.append(selRange);
        }
    }

    painter->setPen(m_textColor);
    m_bodyLayout.draw(painter, QPointF(0, 0), selections);

    // 4. Paint crisp blinking caret
    if (hasActiveFocus() && m_caretVisible) {
        const QRectF caretRect = positionToRectangle(m_cursorPos);
        painter->fillRect(QRectF(caretRect.x(), caretRect.y() + 2.0, 1.5, caretRect.height() - 4.0), m_textColor);
    }
}

void DropCapParagraphItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (!qFuzzyCompare(newGeometry.width(), oldGeometry.width())) {
        rebuildLayout();
    }
}

void DropCapParagraphItem::focusInEvent(QFocusEvent *event)
{
    QQuickPaintedItem::focusInEvent(event);
    m_caretVisible = true;
    m_caretTimer.start();
    update();
}

void DropCapParagraphItem::focusOutEvent(QFocusEvent *event)
{
    QQuickPaintedItem::focusOutEvent(event);
    m_caretTimer.stop();
    m_caretVisible = false;
    update();
}

void DropCapParagraphItem::setCursorAndAnchor(int pos, bool keepAnchor)
{
    const int len = length();
    const int next = std::clamp(pos, 0, len);
    const bool prevSelChanged = (m_cursorPos != next) || (!keepAnchor && m_anchorPos != next);

    m_cursorPos = next;
    if (!keepAnchor) {
        m_anchorPos = next;
    }
    m_caretVisible = true;
    if (hasActiveFocus()) {
        m_caretTimer.start();
    }
    m_formatCtrl.inspectSelection(selectionStart(), selectionEnd());

    emit cursorChanged();
    if (prevSelChanged) {
        emit selectionChanged();
    }
    update();
}

void DropCapParagraphItem::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus();
    const int pos = hitTest(event->position());

    if (event->modifiers() & Qt::ControlModifier) {
        const QString href = m_formatCtrl.linkAtPosition(pos);
        if (!href.isEmpty()) {
            QDesktopServices::openUrl(QUrl(href));
            event->accept();
            return;
        }
    }

    const bool shift = (event->modifiers() & Qt::ShiftModifier) != 0;
    setCursorAndAnchor(pos, shift);
    m_draggingSelection = true;
    event->accept();
}

void DropCapParagraphItem::mouseMoveEvent(QMouseEvent *event)
{
    if (m_draggingSelection) {
        setCursorAndAnchor(hitTest(event->position()), true);
        event->accept();
    }
}

void DropCapParagraphItem::mouseDoubleClickEvent(QMouseEvent *event)
{
    forceActiveFocus();
    const int pos = hitTest(event->position());
    select(findWordStart(pos), findWordEnd(pos));
    m_draggingSelection = false;
    event->accept();
}

int DropCapParagraphItem::findWordStart(int pos) const
{
    const QString plain = m_doc.toPlainText();
    int p = std::clamp(pos, 0, static_cast<int>(plain.size()));
    while (p > 0 && plain.at(p - 1).isSpace()) --p;
    while (p > 0 && !plain.at(p - 1).isSpace()) --p;
    return p;
}

int DropCapParagraphItem::findWordEnd(int pos) const
{
    const QString plain = m_doc.toPlainText();
    int p = std::clamp(pos, 0, static_cast<int>(plain.size()));
    while (p < plain.size() && !plain.at(p).isSpace()) ++p;
    return p;
}

int DropCapParagraphItem::moveVertical(int delta)
{
    if (m_lines.isEmpty()) {
        emit navigateAdjacentRequested(delta);
        return m_cursorPos;
    }

    const QRectF curr = positionToRectangle(m_cursorPos);
    const int currLineIdx = static_cast<int>(std::floor(curr.y() / std::max<qreal>(1.0, m_bodyLineHeight)));
    const int nextLineIdx = currLineIdx + delta;

    if (nextLineIdx < 0) {
        emit navigateAdjacentRequested(-1);
        return m_cursorPos;
    }
    if (nextLineIdx >= m_lines.size()) {
        emit navigateAdjacentRequested(1);
        return m_cursorPos;
    }

    const qreal targetY = m_lines[nextLineIdx].y + m_bodyLineHeight * 0.5;
    return hitTest(QPointF(curr.x(), targetY));
}

void DropCapParagraphItem::deleteSelectionOrRange(int from, int to)
{
    const int len = length();
    const int s = std::clamp(std::min(from, to), 0, len);
    const int e = std::clamp(std::max(from, to), 0, len);
    if (s == e) return;

    QTextCursor c(&m_doc);
    c.setPosition(s);
    c.setPosition(e, QTextCursor::KeepAnchor);
    c.removeSelectedText();
    setCursorAndAnchor(s, false);
}

void DropCapParagraphItem::insertPlainTextAtCursor(const QString &text)
{
    if (text.isEmpty()) return;
    QTextCursor c(&m_doc);
    c.setPosition(selectionStart());
    c.setPosition(selectionEnd(), QTextCursor::KeepAnchor);
    c.insertText(text);
    setCursorAndAnchor(c.position(), false);
}

void DropCapParagraphItem::keyPressEvent(QKeyEvent *event)
{
    const bool ctrl = (event->modifiers() & Qt::ControlModifier) != 0;
    const bool shift = (event->modifiers() & Qt::ShiftModifier) != 0;

    if (ctrl) {
        switch (event->key()) {
        case Qt::Key_A:
            selectAll();
            event->accept();
            return;
        case Qt::Key_C:
            if (selectionStart() != selectionEnd()) {
                QGuiApplication::clipboard()->setText(m_doc.toPlainText().mid(selectionStart(), selectionEnd() - selectionStart()));
            }
            event->accept();
            return;
        case Qt::Key_X:
            if (shift) {
                m_formatCtrl.toggleStrikethrough(selectionStart(), selectionEnd());
                rebuildLayout();
            } else if (selectionStart() != selectionEnd()) {
                QGuiApplication::clipboard()->setText(m_doc.toPlainText().mid(selectionStart(), selectionEnd() - selectionStart()));
                deleteSelectionOrRange(selectionStart(), selectionEnd());
            }
            event->accept();
            return;
        case Qt::Key_V: {
            const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
            if (mime && mime->hasImage()) {
                emit pasteImageRequested();
            } else if (mime && mime->hasText()) {
                insertPlainTextAtCursor(mime->text());
            }
            event->accept();
            return;
        }
        case Qt::Key_B:
            m_formatCtrl.toggleBold(selectionStart(), selectionEnd());
            rebuildLayout();
            event->accept();
            return;
        case Qt::Key_I:
            m_formatCtrl.toggleItalic(selectionStart(), selectionEnd());
            rebuildLayout();
            event->accept();
            return;
        case Qt::Key_U:
            m_formatCtrl.toggleUnderline(selectionStart(), selectionEnd());
            rebuildLayout();
            event->accept();
            return;
        case Qt::Key_QuoteLeft:
            m_formatCtrl.toggleInlineCode(selectionStart(), selectionEnd());
            rebuildLayout();
            event->accept();
            return;
        case Qt::Key_K:
            if (selectionStart() != selectionEnd()) {
                emit openLinkEditorRequested();
            }
            event->accept();
            return;
        case Qt::Key_Z:
            if (shift) emit redoRequested();
            else emit undoRequested();
            event->accept();
            return;
        case Qt::Key_Y:
            emit redoRequested();
            event->accept();
            return;
        default:
            if (shift && event->key() == Qt::Key_H) {
                m_formatCtrl.toggleHighlight(selectionStart(), selectionEnd());
                rebuildLayout();
                event->accept();
                return;
            }
            break;
        }
    }

    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (shift) {
            insertPlainTextAtCursor(QStringLiteral("\n"));
        } else {
            const QVariantMap split = m_formatCtrl.splitMarkdownAt(m_cursorPos);
            emit splitRequested(split.value(QStringLiteral("before")).toString(),
                                split.value(QStringLiteral("after")).toString());
        }
        event->accept();
        return;

    case Qt::Key_Backspace:
        if (selectionStart() != selectionEnd()) {
            deleteSelectionOrRange(selectionStart(), selectionEnd());
        } else if (m_cursorPos == 0) {
            emit backspaceAtStartRequested();
        } else {
            deleteSelectionOrRange(m_cursorPos - 1, m_cursorPos);
        }
        event->accept();
        return;

    case Qt::Key_Delete:
        if (selectionStart() != selectionEnd()) {
            deleteSelectionOrRange(selectionStart(), selectionEnd());
        } else if (m_cursorPos < length()) {
            deleteSelectionOrRange(m_cursorPos, m_cursorPos + 1);
        }
        event->accept();
        return;

    case Qt::Key_Left:
        setCursorAndAnchor(ctrl ? findWordStart(m_cursorPos) : (m_cursorPos - 1), shift);
        event->accept();
        return;

    case Qt::Key_Right:
        setCursorAndAnchor(ctrl ? findWordEnd(m_cursorPos + 1) : (m_cursorPos + 1), shift);
        event->accept();
        return;

    case Qt::Key_Home:
        setCursorAndAnchor(0, shift);
        event->accept();
        return;

    case Qt::Key_End:
        setCursorAndAnchor(length(), shift);
        event->accept();
        return;

    case Qt::Key_Up: {
        const int next = moveVertical(-1);
        if (next != m_cursorPos) setCursorAndAnchor(next, shift);
        event->accept();
        return;
    }

    case Qt::Key_Down: {
        const int next = moveVertical(1);
        if (next != m_cursorPos) setCursorAndAnchor(next, shift);
        event->accept();
        return;
    }

    default:
        if (!ctrl && !event->text().isEmpty() && event->text().at(0) >= QChar(0x20)) {
            insertPlainTextAtCursor(event->text());
            event->accept();
            return;
        }
        break;
    }

    QQuickPaintedItem::keyPressEvent(event);
}

void DropCapParagraphItem::inputMethodEvent(QInputMethodEvent *event)
{
    if (!event->commitString().isEmpty()) {
        insertPlainTextAtCursor(event->commitString());
    }
    event->accept();
}

QVariant DropCapParagraphItem::inputMethodQuery(Qt::InputMethodQuery query) const
{
    switch (query) {
    case Qt::ImCursorRectangle:
        return positionToRectangle(m_cursorPos);
    case Qt::ImCursorPosition:
        return m_cursorPos;
    case Qt::ImAnchorPosition:
        return m_anchorPos;
    case Qt::ImSurroundingText:
        return m_doc.toPlainText();
    default:
        return QQuickPaintedItem::inputMethodQuery(query);
    }
}

} // namespace notes
