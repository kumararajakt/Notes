#include "core/InlineFormatController.h"

#include <QFont>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextFragment>
#include <md4c.h>

#include <algorithm>

namespace notes {

namespace {

struct InlineRun {
    QString text;
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strike = false;
    bool code = false;
    bool highlight = false;
    QString linkHref;
};

struct InlineParseState {
    QVector<InlineRun> runs;
    int boldDepth = 0;
    int italicDepth = 0;
    int underlineDepth = 0;
    int strikeDepth = 0;
    int codeDepth = 0;
    int highlightDepth = 0;
    QStringList linkStack;

    void append(const QString &text)
    {
        if (text.isEmpty()) {
            return;
        }
        InlineRun r;
        r.text = text;
        r.bold = boldDepth > 0;
        r.italic = italicDepth > 0;
        r.underline = underlineDepth > 0;
        r.strike = strikeDepth > 0;
        r.code = codeDepth > 0;
        r.highlight = highlightDepth > 0;
        r.linkHref = linkStack.isEmpty() ? QString() : linkStack.back();
        runs.append(std::move(r));
    }
};

int onInlineEnterBlock(MD_BLOCKTYPE, void *, void *) { return 0; }
int onInlineLeaveBlock(MD_BLOCKTYPE, void *, void *) { return 0; }

int onInlineEnterSpan(MD_SPANTYPE type, void *detail, void *userdata)
{
    auto *st = static_cast<InlineParseState *>(userdata);
    switch (type) {
    case MD_SPAN_STRONG: ++st->boldDepth; break;
    case MD_SPAN_EM:     ++st->italicDepth; break;
    case MD_SPAN_DEL:    ++st->strikeDepth; break;
    case MD_SPAN_CODE:   ++st->codeDepth; break;
#ifdef MD_FLAG_HIGHLIGHT
    case MD_SPAN_MARK:   ++st->highlightDepth; break;
#endif
    case MD_SPAN_A: {
        const auto *a = static_cast<const MD_SPAN_A_DETAIL *>(detail);
        QString href;
        if (a && a->href.text && a->href.size > 0) {
            href = QString::fromUtf8(a->href.text, static_cast<qsizetype>(a->href.size));
        }
        st->linkStack.append(href);
        break;
    }
    default: break;
    }
    return 0;
}

int onInlineLeaveSpan(MD_SPANTYPE type, void *, void *userdata)
{
    auto *st = static_cast<InlineParseState *>(userdata);
    switch (type) {
    case MD_SPAN_STRONG: st->boldDepth = std::max(0, st->boldDepth - 1); break;
    case MD_SPAN_EM:     st->italicDepth = std::max(0, st->italicDepth - 1); break;
    case MD_SPAN_DEL:    st->strikeDepth = std::max(0, st->strikeDepth - 1); break;
    case MD_SPAN_CODE:   st->codeDepth = std::max(0, st->codeDepth - 1); break;
#ifdef MD_FLAG_HIGHLIGHT
    case MD_SPAN_MARK:   st->highlightDepth = std::max(0, st->highlightDepth - 1); break;
#endif
    case MD_SPAN_A:
        if (!st->linkStack.isEmpty()) st->linkStack.removeLast();
        break;
    default: break;
    }
    return 0;
}

int onInlineText(MD_TEXTTYPE type, const MD_CHAR *text, MD_SIZE size, void *userdata)
{
    auto *st = static_cast<InlineParseState *>(userdata);
    if (type == MD_TEXT_BR) {
        st->append(QStringLiteral("\n"));
    } else if (type == MD_TEXT_SOFTBR) {
        st->append(QStringLiteral(" "));
    } else if (type == MD_TEXT_HTML) {
        const QString tag = QString::fromUtf8(text, static_cast<qsizetype>(size)).trimmed().toLower();
        if (tag == QLatin1String("<u>")) {
            ++st->underlineDepth;
        } else if (tag == QLatin1String("</u>")) {
            st->underlineDepth = std::max(0, st->underlineDepth - 1);
#ifndef MD_FLAG_HIGHLIGHT
        } else if (tag == QLatin1String("<mark>")) {
            ++st->highlightDepth;
        } else if (tag == QLatin1String("</mark>")) {
            st->highlightDepth = std::max(0, st->highlightDepth - 1);
#endif
        }
    } else {
        st->append(QString::fromUtf8(text, static_cast<qsizetype>(size)));
    }
    return 0;
}

QVector<InlineRun> parseInlineRuns(const QString &markdown)
{
    if (markdown.isEmpty()) {
        return {};
    }

    // Preserve explicit line breaks inside a single text block by parsing line-by-line
    const QStringList lines = markdown.split(QLatin1Char('\n'));
    QVector<InlineRun> allRuns;

    for (int li = 0; li < lines.size(); ++li) {
        if (li > 0) {
            InlineRun br;
            br.text = QStringLiteral("\n");
            allRuns.append(br);
        }
        const QString &line = lines[li];
        if (line.isEmpty()) {
            continue;
        }

        // Prevent md4c from interpreting a literal leading "# " or "- " inside a text block as block syntax
#ifndef MD_FLAG_HIGHLIGHT
        QString processedLine;
        processedLine.reserve(line.size());
        bool inCodeSpan = false;
        for (qsizetype i = 0; i < line.size(); ++i) {
            if (line[i] == QLatin1Char('`')) {
                inCodeSpan = !inCodeSpan;
                processedLine.append(line[i]);
                continue;
            }
            if (!inCodeSpan && i + 1 < line.size() && line[i] == QLatin1Char('=') && line[i + 1] == QLatin1Char('=')) {
                const qsizetype closeIdx = line.indexOf(QLatin1String("=="), i + 2);
                if (closeIdx > i + 2) {
                    processedLine.append(QStringLiteral("<mark>"));
                    processedLine.append(line.mid(i + 2, closeIdx - (i + 2)));
                    processedLine.append(QStringLiteral("</mark>"));
                    i = closeIdx + 1;
                    continue;
                }
            }
            processedLine.append(line[i]);
        }
        const QByteArray utf8 = processedLine.toUtf8();
#else
        const QByteArray utf8 = line.toUtf8();
#endif
        InlineParseState st;
        MD_PARSER parser{};
        parser.abi_version = 0;
        parser.flags = MD_FLAG_STRIKETHROUGH | MD_FLAG_NOINDENTEDCODEBLOCKS | MD_FLAG_NOHTMLBLOCKS;
#ifdef MD_FLAG_HIGHLIGHT
        parser.flags |= MD_FLAG_HIGHLIGHT;
#endif
        parser.enter_block = onInlineEnterBlock;
        parser.leave_block = onInlineLeaveBlock;
        parser.enter_span = onInlineEnterSpan;
        parser.leave_span = onInlineLeaveSpan;
        parser.text = onInlineText;

        // Prefix with zero-width non-breaking sentinel so md4c parses strictly as inline paragraph text
        const QByteArray wrapped = QByteArray("\xE2\x80\x8B") + utf8;
        md_parse(wrapped.constData(), static_cast<MD_SIZE>(wrapped.size()), &parser, &st);

        if (!st.runs.isEmpty() && st.runs.front().text.startsWith(QChar(0x200B))) {
            st.runs.front().text.remove(0, 1);
            if (st.runs.front().text.isEmpty()) {
                st.runs.removeFirst();
            }
        }
        for (InlineRun &r : st.runs) {
            allRuns.append(std::move(r));
        }
    }

    return allRuns;
}

} // namespace

InlineFormatController::InlineFormatController(QObject *parent)
    : QObject(parent)
{
}

void InlineFormatController::setQuickTextDocument(QQuickTextDocument *doc)
{
    if (m_quickDoc == doc) {
        return;
    }
    m_quickDoc = doc;
    attachQTextDocument(doc ? doc->textDocument() : nullptr);
    emit textDocumentChanged();
}

void InlineFormatController::attachQTextDocument(QTextDocument *doc)
{
    if (m_doc == doc) {
        return;
    }
    if (m_doc) {
        disconnect(m_doc, &QTextDocument::contentsChanged, this, &InlineFormatController::onContentsChanged);
    }

    m_doc = doc;
    m_hydratedOnce = false;

    if (m_doc) {
        connect(m_doc, &QTextDocument::contentsChanged, this, &InlineFormatController::onContentsChanged);
        hydrateFromMarkdown(m_markdownText);
    }
}

void InlineFormatController::setBlockType(const QString &type)
{
    if (m_blockType == type) {
        return;
    }
    m_blockType = type;
    emit blockTypeChanged();
}

void InlineFormatController::setMarkdownText(const QString &md)
{
    if (m_markdownText == md && m_hydratedOnce) {
        return;
    }
    m_markdownText = md;
    emit markdownTextChanged();
    if (m_doc && !m_hydratedOnce) {
        hydrateFromMarkdown(m_markdownText);
    }
}

void InlineFormatController::setRevision(int rev)
{
    if (m_revision == rev && m_hydratedOnce) {
        return;
    }
    m_revision = rev;
    emit revisionChanged();
    if (m_doc) {
        hydrateFromMarkdown(m_markdownText);
    }
}

void InlineFormatController::setEnableMarkdownShortcuts(bool enable)
{
    if (m_enableShortcuts == enable) {
        return;
    }
    m_enableShortcuts = enable;
    emit settingsChanged();
}

void InlineFormatController::setTextColor(const QColor &c)
{
    if (m_textColor == c) return;
    m_textColor = c;
    emit themeChanged();
    if (m_doc && m_hydratedOnce) hydrateFromMarkdown(serializeMarkdown());
}

void InlineFormatController::setAccentColor(const QColor &c)
{
    if (m_accentColor == c) return;
    m_accentColor = c;
    emit themeChanged();
    if (m_doc && m_hydratedOnce) hydrateFromMarkdown(serializeMarkdown());
}

void InlineFormatController::setCodeBackground(const QColor &c)
{
    if (m_codeBg == c) return;
    m_codeBg = c;
    emit themeChanged();
    if (m_doc && m_hydratedOnce) hydrateFromMarkdown(serializeMarkdown());
}

void InlineFormatController::setHighlightBackground(const QColor &c)
{
    if (m_highlightBg == c) return;
    m_highlightBg = c;
    emit themeChanged();
    if (m_doc && m_hydratedOnce) hydrateFromMarkdown(serializeMarkdown());
}

void InlineFormatController::setMonoFontFamily(const QString &family)
{
    if (m_monoFont == family) return;
    m_monoFont = family;
    emit themeChanged();
    if (m_doc && m_hydratedOnce) hydrateFromMarkdown(serializeMarkdown());
}

QTextCharFormat InlineFormatController::buildCharFormat(const FormatStyle &style) const
{
    QTextCharFormat fmt;

    if (style.bold) {
        fmt.setFontWeight(QFont::Bold);
    }
    if (style.italic) {
        fmt.setFontItalic(true);
    }
    if (style.underline) {
        fmt.setFontUnderline(true);
        fmt.setProperty(PropUnderline, true);
    }
    if (style.strike) {
        fmt.setFontStrikeOut(true);
    }
    if (style.code) {
        fmt.setFontFamilies({m_monoFont});
        fmt.setBackground(m_codeBg);
        fmt.setProperty(PropInlineCode, true);
    }
    if (style.highlight) {
        fmt.setBackground(m_highlightBg);
        fmt.setProperty(PropHighlight, true);
    }
    if (!style.linkHref.isEmpty()) {
        fmt.setForeground(m_accentColor);
        fmt.setFontUnderline(true);
        fmt.setAnchor(true);
        fmt.setAnchorHref(style.linkHref);
        fmt.setProperty(PropLinkHref, style.linkHref);
    }

    return fmt;
}

InlineFormatController::FormatStyle InlineFormatController::extractStyle(const QTextCharFormat &fmt)
{
    FormatStyle s;
    s.bold = fmt.fontWeight() >= QFont::Bold;
    s.italic = fmt.fontItalic();
    s.underline = fmt.boolProperty(PropUnderline);
    s.strike = fmt.fontStrikeOut();
    s.code = fmt.boolProperty(PropInlineCode);
    s.highlight = fmt.boolProperty(PropHighlight);
    s.linkHref = fmt.stringProperty(PropLinkHref);
    return s;
}

void InlineFormatController::hydrateFromMarkdown(const QString &md)
{
    if (!m_doc) {
        return;
    }

    m_isApplyingInternal = true;
    m_doc->clear();

    QTextCursor cursor(m_doc);
    if (!m_enableShortcuts || m_blockType == QLatin1String("code")) {
        cursor.insertText(md);
    } else {
        const QVector<InlineRun> runs = parseInlineRuns(md);
        for (const InlineRun &r : runs) {
            FormatStyle st;
            st.bold = r.bold;
            st.italic = r.italic;
            st.underline = r.underline;
            st.strike = r.strike;
            st.code = r.code;
            st.highlight = r.highlight;
            st.linkHref = r.linkHref;
            cursor.insertText(r.text, buildCharFormat(st));
        }
        styleInlineTags();
    }

    m_doc->clearUndoRedoStacks();
    m_prevPlainText = m_doc->toPlainText();
    m_hydratedOnce = true;
    m_isApplyingInternal = false;
}

void InlineFormatController::styleInlineTags()
{
    if (!m_doc || m_blockType == QLatin1String("code")) {
        return;
    }

    const QString plain = m_doc->toPlainText();
    static const QRegularExpression tagRe(QStringLiteral(R"((?:^|[\s(])(#([A-Za-z][A-Za-z0-9_/-]*)))"));

    // Clear stale tag tints first
    QTextCursor c(m_doc);
    for (QTextBlock blk = m_doc->begin(); blk.isValid(); blk = blk.next()) {
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (frag.isValid() && frag.charFormat().boolProperty(PropTagChip)) {
                QTextCharFormat cleaned = frag.charFormat();
                cleaned.clearForeground();
                cleaned.clearProperty(PropTagChip);
                c.setPosition(frag.position());
                c.setPosition(frag.position() + frag.length(), QTextCursor::KeepAnchor);
                c.setCharFormat(cleaned);
            }
        }
    }

    auto it = tagRe.globalMatch(plain);
    while (it.hasNext()) {
        const auto m = it.next();
        const int start = m.capturedStart(1);
        const int len = m.capturedLength(1);
        if (start < 0 || len <= 0) {
            continue;
        }
        c.setPosition(start + 1);
        const QTextCharFormat existing = c.charFormat();
        if (existing.boolProperty(PropInlineCode) || !existing.stringProperty(PropLinkHref).isEmpty()) {
            continue;
        }
        c.setPosition(start);
        c.setPosition(start + len, QTextCursor::KeepAnchor);
        QTextCharFormat tagFmt = existing;
        tagFmt.setForeground(m_accentColor);
        tagFmt.setProperty(PropTagChip, true);
        c.mergeCharFormat(tagFmt);
    }
}

QString InlineFormatController::serializeRange(int fromPos, int toPos) const
{
    if (!m_doc) {
        return {};
    }

    if (!m_enableShortcuts || m_blockType == QLatin1String("code")) {
        const QString plain = m_doc->toPlainText();
        const int s = std::clamp(fromPos, 0, static_cast<int>(plain.size()));
        const int e = std::clamp(toPos, s, static_cast<int>(plain.size()));
        return plain.mid(s, e - s);
    }

    struct Coalesced {
        QString text;
        FormatStyle style;
    };

    QString out;
    bool firstBlock = true;

    for (QTextBlock blk = m_doc->begin(); blk.isValid(); blk = blk.next()) {
        const int blkStart = blk.position();
        const int blkEnd = blkStart + blk.length() - 1; // exclude trailing block separator
        if (blkEnd < fromPos) {
            continue;
        }
        if (blkStart > toPos) {
            break;
        }

        if (!firstBlock) {
            out += QLatin1Char('\n');
        }
        firstBlock = false;

        QVector<Coalesced> segments;
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid()) {
                continue;
            }
            const int fStart = frag.position();
            const int fEnd = fStart + frag.length();
            const int clipStart = std::max(fStart, fromPos);
            const int clipEnd = std::min(fEnd, toPos);
            if (clipStart >= clipEnd) {
                continue;
            }

            const QString piece = frag.text().mid(clipStart - fStart, clipEnd - clipStart);
            const FormatStyle style = extractStyle(frag.charFormat());
            if (!segments.isEmpty() && segments.back().style == style) {
                segments.back().text.append(piece);
            } else {
                segments.append(Coalesced{piece, style});
            }
        }

        for (const Coalesced &seg : segments) {
            QString wrapped = seg.text;
            if (seg.style.code) {
                if (wrapped.contains(QLatin1Char('`'))) {
                    wrapped = QStringLiteral("`` ") + wrapped + QStringLiteral(" ``");
                } else {
                    wrapped = QLatin1Char('`') + wrapped + QLatin1Char('`');
                }
            } else {
                if (seg.style.bold)      wrapped = QStringLiteral("**") + wrapped + QStringLiteral("**");
                if (seg.style.italic)    wrapped = QLatin1Char('*') + wrapped + QLatin1Char('*');
                if (seg.style.underline) wrapped = QStringLiteral("<u>") + wrapped + QStringLiteral("</u>");
                if (seg.style.strike)    wrapped = QStringLiteral("~~") + wrapped + QStringLiteral("~~");
                if (seg.style.highlight) wrapped = QStringLiteral("==") + wrapped + QStringLiteral("==");
            }
            if (!seg.style.linkHref.isEmpty()) {
                wrapped = QStringLiteral("[%1](%2)").arg(wrapped, seg.style.linkHref);
            }
            out += wrapped;
        }
    }

    return out;
}

QString InlineFormatController::serializeMarkdown() const
{
    if (!m_doc) {
        return m_markdownText;
    }
    return serializeRange(0, m_doc->characterCount());
}

QVariantMap InlineFormatController::splitMarkdownAt(int cursorPos) const
{
    if (!m_doc) {
        return {{QStringLiteral("before"), QString()}, {QStringLiteral("after"), QString()}};
    }
    const int total = std::max(0, m_doc->characterCount() - 1);
    const int pos = std::clamp(cursorPos, 0, total);
    return {
        {QStringLiteral("before"), serializeRange(0, pos)},
        {QStringLiteral("after"), serializeRange(pos, total)}
    };
}

void InlineFormatController::inspectSelection(int start, int end)
{
    bool bold = false, italic = false, underline = false, strike = false, code = false, highlight = false;
    QString href;

    if (m_doc && m_doc->characterCount() > 1) {
        const int maxPos = m_doc->characterCount() - 1;
        const int s = std::clamp(std::min(start, end), 0, maxPos);
        const int e = std::clamp(std::max(start, end), 0, maxPos);

        QTextCursor c(m_doc);
        if (s == e) {
            c.setPosition(std::min(s + 1, maxPos));
        } else {
            c.setPosition(s + 1);
        }
        const FormatStyle st = extractStyle(c.charFormat());
        bold = st.bold;
        italic = st.italic;
        underline = st.underline;
        strike = st.strike;
        code = st.code;
        highlight = st.highlight;
        href = st.linkHref;
    }

    if (bold != m_selBold || italic != m_selItalic || underline != m_selUnderline
        || strike != m_selStrike || code != m_selCode || highlight != m_selHighlight || href != m_selLinkHref) {
        m_selBold = bold;
        m_selItalic = italic;
        m_selUnderline = underline;
        m_selStrike = strike;
        m_selCode = code;
        m_selHighlight = highlight;
        m_selLinkHref = href;
        emit selectionStateChanged();
    }
}

void InlineFormatController::toggleBold(int start, int end)
{
    if (!m_doc || start == end) return;
    inspectSelection(start, end);
    const bool next = !m_selBold;

    m_isApplyingInternal = true;
    QTextCursor c(m_doc);
    c.setPosition(std::min(start, end));
    c.setPosition(std::max(start, end), QTextCursor::KeepAnchor);
    QTextCharFormat fmt;
    fmt.setFontWeight(next ? QFont::Bold : QFont::Normal);
    c.mergeCharFormat(fmt);
    m_isApplyingInternal = false;

    inspectSelection(start, end);
    emitEditedMarkdown();
}

void InlineFormatController::toggleItalic(int start, int end)
{
    if (!m_doc || start == end) return;
    inspectSelection(start, end);
    const bool next = !m_selItalic;

    m_isApplyingInternal = true;
    QTextCursor c(m_doc);
    c.setPosition(std::min(start, end));
    c.setPosition(std::max(start, end), QTextCursor::KeepAnchor);
    QTextCharFormat fmt;
    fmt.setFontItalic(next);
    c.mergeCharFormat(fmt);
    m_isApplyingInternal = false;

    inspectSelection(start, end);
    emitEditedMarkdown();
}

void InlineFormatController::toggleUnderline(int start, int end)
{
    if (!m_doc || start == end) return;
    inspectSelection(start, end);
    const bool next = !m_selUnderline;

    m_isApplyingInternal = true;
    QTextCursor c(m_doc);
    c.setPosition(std::min(start, end));
    c.setPosition(std::max(start, end), QTextCursor::KeepAnchor);
    QTextCharFormat fmt = c.charFormat();
    const bool hasLink = !fmt.stringProperty(PropLinkHref).isEmpty();
    fmt.setFontUnderline(next || hasLink);
    if (next) {
        fmt.setProperty(PropUnderline, true);
    } else {
        fmt.clearProperty(PropUnderline);
    }
    c.setCharFormat(fmt);
    m_isApplyingInternal = false;

    inspectSelection(start, end);
    emitEditedMarkdown();
}

void InlineFormatController::toggleStrikethrough(int start, int end)
{
    if (!m_doc || start == end) return;
    inspectSelection(start, end);
    const bool next = !m_selStrike;

    m_isApplyingInternal = true;
    QTextCursor c(m_doc);
    c.setPosition(std::min(start, end));
    c.setPosition(std::max(start, end), QTextCursor::KeepAnchor);
    QTextCharFormat fmt;
    fmt.setFontStrikeOut(next);
    c.mergeCharFormat(fmt);
    m_isApplyingInternal = false;

    inspectSelection(start, end);
    emitEditedMarkdown();
}

void InlineFormatController::toggleInlineCode(int start, int end)
{
    if (!m_doc || start == end) return;
    inspectSelection(start, end);
    const bool next = !m_selCode;

    m_isApplyingInternal = true;
    QTextCursor c(m_doc);
    c.setPosition(std::min(start, end));
    c.setPosition(std::max(start, end), QTextCursor::KeepAnchor);
    QTextCharFormat fmt = c.charFormat();
    if (next) {
        fmt.setFontFamilies({m_monoFont});
        fmt.setBackground(m_codeBg);
        fmt.setProperty(PropInlineCode, true);
    } else {
        fmt.clearProperty(QTextFormat::FontFamilies);
        if (!fmt.boolProperty(PropHighlight)) {
            fmt.clearBackground();
        }
        fmt.clearProperty(PropInlineCode);
    }
    c.setCharFormat(fmt);
    m_isApplyingInternal = false;

    inspectSelection(start, end);
    emitEditedMarkdown();
}

void InlineFormatController::toggleHighlight(int start, int end)
{
    if (!m_doc || start == end) return;
    inspectSelection(start, end);
    const bool next = !m_selHighlight;

    m_isApplyingInternal = true;
    QTextCursor c(m_doc);
    c.setPosition(std::min(start, end));
    c.setPosition(std::max(start, end), QTextCursor::KeepAnchor);
    QTextCharFormat fmt = c.charFormat();
    if (next) {
        fmt.setBackground(m_highlightBg);
        fmt.setProperty(PropHighlight, true);
    } else {
        if (fmt.boolProperty(PropInlineCode)) {
            fmt.setBackground(m_codeBg);
        } else {
            fmt.clearBackground();
        }
        fmt.clearProperty(PropHighlight);
    }
    c.setCharFormat(fmt);
    m_isApplyingInternal = false;

    inspectSelection(start, end);
    emitEditedMarkdown();
}

void InlineFormatController::applyLink(int start, int end, const QString &href)
{
    if (!m_doc || start == end) return;
    const QString cleaned = href.trimmed();
    if (cleaned.isEmpty()) {
        removeLink(start, end);
        return;
    }

    m_isApplyingInternal = true;
    QTextCursor c(m_doc);
    c.setPosition(std::min(start, end));
    c.setPosition(std::max(start, end), QTextCursor::KeepAnchor);
    QTextCharFormat fmt;
    fmt.setForeground(m_accentColor);
    fmt.setFontUnderline(true);
    fmt.setAnchor(true);
    fmt.setAnchorHref(cleaned);
    fmt.setProperty(PropLinkHref, cleaned);
    c.mergeCharFormat(fmt);
    m_isApplyingInternal = false;

    inspectSelection(start, end);
    emitEditedMarkdown();
}

void InlineFormatController::removeLink(int start, int end)
{
    if (!m_doc || start == end) return;

    m_isApplyingInternal = true;
    QTextCursor c(m_doc);
    c.setPosition(std::min(start, end));
    c.setPosition(std::max(start, end), QTextCursor::KeepAnchor);
    QTextCharFormat fmt = c.charFormat();
    fmt.clearForeground();
    fmt.setFontUnderline(false);
    fmt.setAnchor(false);
    fmt.setAnchorHref(QString());
    fmt.clearProperty(PropLinkHref);
    c.setCharFormat(fmt);
    m_isApplyingInternal = false;

    inspectSelection(start, end);
    emitEditedMarkdown();
}

QString InlineFormatController::linkAtPosition(int pos) const
{
    if (!m_doc || m_doc->characterCount() <= 1) {
        return {};
    }
    const int p = std::clamp(pos, 0, m_doc->characterCount() - 1);
    QTextCursor c(m_doc);
    c.setPosition(std::min(p + 1, m_doc->characterCount() - 1));
    return c.charFormat().stringProperty(PropLinkHref);
}

bool InlineFormatController::tryEnterShortcut()
{
    if (!m_doc || !m_enableShortcuts || m_blockType != QLatin1String("paragraph")) {
        return false;
    }

    const QString plain = m_doc->toPlainText().trimmed();
    if (plain == QLatin1String("---") || plain == QLatin1String("***")) {
        emit blockTypeTriggered(QStringLiteral("divider"), QString(), false, QString());
        return true;
    }
    if (plain.startsWith(QStringLiteral("```"))) {
        const QString lang = plain.mid(3).trimmed();
        emit blockTypeTriggered(QStringLiteral("code"), QString(), false, lang);
        return true;
    }
    return false;
}

bool InlineFormatController::tryApplyBlockPrefixShortcut()
{
    if (!m_doc || !m_enableShortcuts || m_blockType != QLatin1String("paragraph")) {
        return false;
    }

    const QString plain = m_doc->toPlainText();

    struct PrefixRule {
        QString prefix;
        QString targetType;
        bool checked = false;
    };

    static const QVector<PrefixRule> rules = {
        {QStringLiteral("### "), QStringLiteral("heading3"), false},
        {QStringLiteral("## "),  QStringLiteral("heading2"), false},
        {QStringLiteral("# "),   QStringLiteral("heading1"), false},
        {QStringLiteral("- "),   QStringLiteral("bulletList"), false},
        {QStringLiteral("* "),   QStringLiteral("bulletList"), false},
        {QStringLiteral("1. "),  QStringLiteral("numberedList"), false},
        {QStringLiteral("[] "),  QStringLiteral("checklist"), false},
        {QStringLiteral("[ ] "), QStringLiteral("checklist"), false},
        {QStringLiteral("[x] "), QStringLiteral("checklist"), true},
        {QStringLiteral("[X] "), QStringLiteral("checklist"), true},
        {QStringLiteral("> "),   QStringLiteral("quote"), false},
        {QStringLiteral("--- "), QStringLiteral("divider"), false}
    };

    for (const PrefixRule &rule : rules) {
        if (plain.startsWith(rule.prefix)) {
            const QString rest = serializeRange(rule.prefix.size(), m_doc->characterCount() - 1);
            emit blockTypeTriggered(rule.targetType, rest, rule.checked, QString());
            return true;
        }
    }

    static const QRegularExpression codeFenceRe(QStringLiteral(R"(^```([A-Za-z0-9_+-]*)\s$)"));
    if (const auto m = codeFenceRe.match(plain); m.hasMatch()) {
        emit blockTypeTriggered(QStringLiteral("code"), QString(), false, m.captured(1));
        return true;
    }

    return false;
}

bool InlineFormatController::tryApplyInlineShortcut(int triggerSpacePos)
{
    if (!m_doc || !m_enableShortcuts || m_blockType == QLatin1String("code")) {
        return false;
    }

    const QString plain = m_doc->toPlainText();
    if (triggerSpacePos <= 2 || triggerSpacePos >= plain.size()) {
        return false;
    }

    const QString beforeSpace = plain.left(triggerSpacePos);

    struct InlineRule {
        QRegularExpression re;
        FormatStyle style;
    };

    static const QVector<InlineRule> rules = {
        {QRegularExpression(QStringLiteral(R"(\*\*([^*]+)\*\*$)")), FormatStyle{true, false, false, false, false, {}}},
        {QRegularExpression(QStringLiteral(R"(~~([^~]+)~~$)")),     FormatStyle{false, false, true, false, false, {}}},
        {QRegularExpression(QStringLiteral(R"(==([^=]+)==$)")),     FormatStyle{false, false, false, false, true, {}}},
        {QRegularExpression(QStringLiteral(R"(`([^`]+)`$)")),       FormatStyle{false, false, false, true, false, {}}},
        {QRegularExpression(QStringLiteral(R"((?<!\*)\*([^*]+)\*$)")), FormatStyle{false, true, false, false, false, {}}}
    };

    for (const InlineRule &rule : rules) {
        const auto m = rule.re.match(beforeSpace);
        if (!m.hasMatch()) {
            continue;
        }

        const int matchStart = m.capturedStart(0);
        const int matchEnd = m.capturedEnd(0);
        const QString innerText = m.captured(1);

        m_isApplyingInternal = true;
        QTextCursor c(m_doc);
        c.setPosition(matchStart);
        c.setPosition(matchEnd + 1, QTextCursor::KeepAnchor); // include the trigger space
        c.insertText(innerText, buildCharFormat(rule.style));
        // Insert trailing space with clean default formatting so subsequent typing isn't trapped in bold/code
        c.insertText(QStringLiteral(" "), QTextCharFormat());
        const int newCursorPos = c.position();
        m_isApplyingInternal = false;

        emit cursorPositionRequested(newCursorPos);
        return true;
    }

    return false;
}

void InlineFormatController::emitEditedMarkdown()
{
    const QString serialized = serializeMarkdown();
    if (serialized != m_markdownText) {
        m_markdownText = serialized;
        emit markdownTextChanged();
        emit markdownEdited(serialized);
    }
}

void InlineFormatController::onContentsChanged()
{
    if (m_isApplyingInternal || !m_doc) {
        return;
    }

    const QString plain = m_doc->toPlainText();
    if (plain == m_prevPlainText) {
        return;
    }

    if (m_enableShortcuts && plain.size() > m_prevPlainText.size()) {
        // Compute common prefix & suffix to locate the exact inserted character(s)
        int prefix = 0;
        const int minLen = static_cast<int>(std::min(plain.size(), m_prevPlainText.size()));
        while (prefix < minLen && plain.at(prefix) == m_prevPlainText.at(prefix)) {
            ++prefix;
        }
        int suffix = 0;
        while (suffix < (minLen - prefix)
               && plain.at(plain.size() - 1 - suffix) == m_prevPlainText.at(m_prevPlainText.size() - 1 - suffix)) {
            ++suffix;
        }
        const int insertedEnd = static_cast<int>(plain.size()) - suffix - 1;
        if (insertedEnd >= prefix && insertedEnd >= 0 && insertedEnd < plain.size()
            && plain.at(insertedEnd) == QLatin1Char(' ')) {
            if (tryApplyBlockPrefixShortcut()) {
                m_prevPlainText = m_doc->toPlainText();
                return;
            }
            tryApplyInlineShortcut(insertedEnd);
        }
    }

    m_isApplyingInternal = true;
    styleInlineTags();
    m_isApplyingInternal = false;

    m_prevPlainText = m_doc->toPlainText();
    emitEditedMarkdown();
}

} // namespace notes
