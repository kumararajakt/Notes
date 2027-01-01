#include "core/MarkdownCodec.h"

#include <QRegularExpression>
#include <QSet>
#include <QUuid>
#include <md4c.h>

#include <algorithm>
#include <string>

namespace notes {

namespace {

QString normalizeNewlines(QStringView input)
{
    QString s = input.toString();
    s.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    s.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return s;
}

QString unquoteYamlScalar(const QString &value)
{
    QString v = value.trimmed();
    if (v.size() >= 2) {
        const QChar first = v.front();
        const QChar last = v.back();
        if ((first == QLatin1Char('"') && last == QLatin1Char('"'))
            || (first == QLatin1Char('\'') && last == QLatin1Char('\''))) {
            v = v.mid(1, v.size() - 2);
            if (first == QLatin1Char('"')) {
                v.replace(QStringLiteral("\\\""), QStringLiteral("\""));
                v.replace(QStringLiteral("\\\\"), QStringLiteral("\\"));
            }
        }
    }
    return v;
}

QString quoteYamlIfNeeded(const QString &value)
{
    static const QRegularExpression needsQuotes(QStringLiteral(R"([:#{}\[\],&*!|>'\"%@`]|^\s|\s$)"));
    if (value.isEmpty() || needsQuotes.match(value).hasMatch()) {
        QString escaped = value;
        escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
        escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
        return QLatin1Char('"') + escaped + QLatin1Char('"');
    }
    return value;
}

// Parse leading YAML frontmatter if present. Returns body substring without frontmatter.
QString extractFrontmatter(const QString &normalized, NoteMetadata &meta)
{
    if (!normalized.startsWith(QStringLiteral("---\n"))) {
        return normalized;
    }

    int closePos = normalized.indexOf(QStringLiteral("\n---\n"), 4);
    int bodyStart = -1;
    if (closePos >= 0) {
        bodyStart = closePos + 5;
    } else if (normalized.endsWith(QStringLiteral("\n---"))) {
        closePos = normalized.size() - 4;
        bodyStart = normalized.size();
    } else {
        return normalized;
    }

    const QString yamlBlock = normalized.mid(4, closePos - 4);
    const QStringList lines = yamlBlock.split(QLatin1Char('\n'));

    bool readingTagsList = false;
    for (const QString &rawLine : lines) {
        const QString trimmed = rawLine.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#'))) {
            continue;
        }

        if (readingTagsList && trimmed.startsWith(QStringLiteral("- "))) {
            const QString item = unquoteYamlScalar(trimmed.mid(2));
            if (!item.isEmpty()) {
                meta.tags.append(item);
            }
            continue;
        }

        readingTagsList = false;
        const int colon = rawLine.indexOf(QLatin1Char(':'));
        if (colon <= 0) {
            continue;
        }

        const QString key = rawLine.left(colon).trimmed();
        const QString value = rawLine.mid(colon + 1).trimmed();

        if (key == QLatin1String("title")) {
            meta.title = unquoteYamlScalar(value);
        } else if (key == QLatin1String("pinned")) {
            const QString lower = value.toLower();
            meta.pinned = (lower == QLatin1String("true") || lower == QLatin1String("yes") || lower == QLatin1String("1"));
        } else if (key == QLatin1String("created")) {
            meta.createdAt = QDateTime::fromString(unquoteYamlScalar(value), Qt::ISODate);
        } else if (key == QLatin1String("updated")) {
            meta.updatedAt = QDateTime::fromString(unquoteYamlScalar(value), Qt::ISODate);
        } else if (key == QLatin1String("tags")) {
            if (value.isEmpty()) {
                readingTagsList = true;
            } else if (value.startsWith(QLatin1Char('[')) && value.endsWith(QLatin1Char(']'))) {
                const QString inner = value.mid(1, value.size() - 2);
                for (const QString &part : inner.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                    const QString cleaned = unquoteYamlScalar(part);
                    if (!cleaned.isEmpty()) {
                        meta.tags.append(cleaned);
                    }
                }
            } else {
                const QString single = unquoteYamlScalar(value);
                if (!single.isEmpty()) {
                    meta.tags.append(single);
                }
            }
        } else {
            meta.extraFrontmatter.insert(key, value);
        }
    }

    return normalized.mid(bodyStart);
}

QString mdAttrToQString(const MD_ATTRIBUTE &attr)
{
    if (!attr.text || attr.size == 0) {
        return {};
    }
    return QString::fromUtf8(attr.text, static_cast<qsizetype>(attr.size));
}

bool parseDropCapDirective(const QString &html)
{
    static const QRegularExpression re(QStringLiteral(R"(^\s*<!--\s*dropcap\s*-->\s*$)"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re.match(html).hasMatch();
}

bool parseImageDirective(const QString &html, int &widthPercent, QString &align)
{
    static const QRegularExpression re(QStringLiteral(R"(^\s*<!--\s*image\s*:\s*([^>]+?)\s*-->\s*$)"),
                                       QRegularExpression::CaseInsensitiveOption);
    const auto m = re.match(html);
    if (!m.hasMatch()) {
        return false;
    }

    const QString params = m.captured(1);
    static const QRegularExpression widthRe(QStringLiteral(R"(width\s*=\s*(\d+)%?)"),
                                            QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression alignRe(QStringLiteral(R"(align\s*=\s*(left|center|wide|full))"),
                                            QRegularExpression::CaseInsensitiveOption);

    if (const auto wm = widthRe.match(params); wm.hasMatch()) {
        widthPercent = std::clamp(wm.captured(1).toInt(), 20, 100);
    }
    if (const auto am = alignRe.match(params); am.hasMatch()) {
        align = am.captured(1).toLower();
    }
    return true;
}

struct ListFrame {
    bool ordered = false;
    int nextIndex = 1;
};

struct ActiveLink {
    QString href;
    bool isAutolink = false;
};

struct ActiveImage {
    QString src;
    QString alt;
};

struct ParserState {
    QVector<Block> blocks;

    // Context stacks
    QVector<ListFrame> listStack;
    int quoteDepth = 0;

    // Pending directive states
    bool pendingDropCap = false;
    QString pendingHtmlBuffer;
    bool inHtmlBlock = false;

    // Active block accumulator
    bool hasActiveBlock = false;
    Block activeBlock;
    bool inCodeBlock = false;

    // Active paragraph image detection (a paragraph with ONLY a single image becomes BlockType::Image)
    bool activeBlockMayBePureImage = false;
    bool sawPureImage = false;
    ActiveImage pureImage;

    // Inline span tracking
    QVector<ActiveLink> linkStack;
    int imageSpanDepth = 0;
    ActiveImage currentSpanImage;
    int codeSpanDepth = 0;

    // Table accumulator
    bool inTable = false;
    bool inTableCell = false;
    QVector<QStringList> tableRows;
    QStringList currentTableRow;
    QString currentTableCell;

    void flushActiveBlock()
    {
        if (!hasActiveBlock) {
            return;
        }

        if (activeBlock.type == BlockType::Paragraph && activeBlockMayBePureImage && sawPureImage
            && activeBlock.markdownText.trimmed().isEmpty()) {
            Block img = Block::makeDefault(BlockType::Image);
            img.imagePath = pureImage.src;
            img.imageCaption = pureImage.alt.trimmed();
            blocks.append(std::move(img));
        } else {
            if (activeBlock.type == BlockType::Code) {
                if (activeBlock.markdownText.endsWith(QLatin1Char('\n'))) {
                    activeBlock.markdownText.chop(1);
                }
                if (activeBlock.codeLanguage.compare(QLatin1String("taskboard"), Qt::CaseInsensitive) == 0) {
                    Block board = Block::makeDefault(BlockType::TaskBoard);
                    board.boardColumns = MarkdownCodec::parseTaskBoard(activeBlock.markdownText);
                    blocks.append(std::move(board));
                    hasActiveBlock = false;
                    inCodeBlock = false;
                    return;
                }
            } else {
                activeBlock.markdownText = activeBlock.markdownText.trimmed();
            }

            if (activeBlock.type == BlockType::Paragraph && pendingDropCap) {
                activeBlock.dropCap = true;
                pendingDropCap = false;
            }
            blocks.append(std::move(activeBlock));
        }

        hasActiveBlock = false;
        inCodeBlock = false;
        activeBlockMayBePureImage = false;
        sawPureImage = false;
        pureImage = {};
    }

    void startBlock(BlockType type)
    {
        flushActiveBlock();
        activeBlock = Block::makeDefault(type);
        hasActiveBlock = true;
        activeBlockMayBePureImage = (type == BlockType::Paragraph);
        sawPureImage = false;
        pureImage = {};
    }

    void appendTextToActive(const QString &text)
    {
        if (inTableCell) {
            currentTableCell.append(text);
            return;
        }
        if (imageSpanDepth > 0) {
            currentSpanImage.alt.append(text);
            return;
        }
        if (!hasActiveBlock) {
            return;
        }
        if (!text.trimmed().isEmpty()) {
            activeBlockMayBePureImage = false;
        }
        activeBlock.markdownText.append(text);
    }
};

int onEnterBlock(MD_BLOCKTYPE type, void *detail, void *userdata)
{
    auto *st = static_cast<ParserState *>(userdata);

    switch (type) {
    case MD_BLOCK_DOC:
        break;

    case MD_BLOCK_QUOTE:
        st->flushActiveBlock();
        ++st->quoteDepth;
        break;

    case MD_BLOCK_UL: {
        // If inside a parent list item, flush the parent item's text before nested children.
        st->flushActiveBlock();
        st->listStack.append(ListFrame{false, 1});
        break;
    }

    case MD_BLOCK_OL: {
        st->flushActiveBlock();
        const auto *ol = static_cast<const MD_BLOCK_OL_DETAIL *>(detail);
        st->listStack.append(ListFrame{true, ol ? static_cast<int>(ol->start) : 1});
        break;
    }

    case MD_BLOCK_LI: {
        st->flushActiveBlock();
        const auto *li = static_cast<const MD_BLOCK_LI_DETAIL *>(detail);
        const int indent = std::clamp(static_cast<int>(st->listStack.size()) - 1, 0, 4);

        if (li && li->is_task) {
            st->startBlock(BlockType::Checklist);
            st->activeBlock.indentLevel = indent;
            st->activeBlock.checked = (li->task_mark == 'x' || li->task_mark == 'X');
        } else if (!st->listStack.isEmpty() && st->listStack.back().ordered) {
            st->startBlock(BlockType::NumberedList);
            st->activeBlock.indentLevel = indent;
            st->activeBlock.listIndex = st->listStack.back().nextIndex++;
        } else {
            st->startBlock(BlockType::BulletList);
            st->activeBlock.indentLevel = indent;
        }
        break;
    }

    case MD_BLOCK_H: {
        const auto *h = static_cast<const MD_BLOCK_H_DETAIL *>(detail);
        BlockType bt = BlockType::Heading1;
        if (h) {
            if (h->level == 2) bt = BlockType::Heading2;
            else if (h->level >= 3) bt = BlockType::Heading3;
        }
        st->startBlock(bt);
        break;
    }

    case MD_BLOCK_P: {
        // Inside a list item, the first paragraph writes directly into the active list block.
        if (st->hasActiveBlock && st->activeBlock.isListBlock() && st->activeBlock.markdownText.isEmpty()) {
            break;
        }
        if (st->quoteDepth > 0) {
            st->startBlock(BlockType::Quote);
        } else {
            st->startBlock(BlockType::Paragraph);
        }
        break;
    }

    case MD_BLOCK_CODE: {
        const auto *c = static_cast<const MD_BLOCK_CODE_DETAIL *>(detail);
        st->startBlock(BlockType::Code);
        st->inCodeBlock = true;
        if (c) {
            st->activeBlock.codeLanguage = mdAttrToQString(c->lang).trimmed();
        }
        break;
    }

    case MD_BLOCK_HR: {
        st->flushActiveBlock();
        st->blocks.append(Block::makeDefault(BlockType::Divider));
        break;
    }

    case MD_BLOCK_HTML: {
        st->flushActiveBlock();
        st->inHtmlBlock = true;
        st->pendingHtmlBuffer.clear();
        break;
    }

    case MD_BLOCK_TABLE: {
        st->flushActiveBlock();
        st->inTable = true;
        st->tableRows.clear();
        break;
    }

    case MD_BLOCK_TR: {
        st->currentTableRow.clear();
        break;
    }

    case MD_BLOCK_TH:
    case MD_BLOCK_TD: {
        st->inTableCell = true;
        st->currentTableCell.clear();
        break;
    }

    default:
        break;
    }

    return 0;
}

int onLeaveBlock(MD_BLOCKTYPE type, void * /*detail*/, void *userdata)
{
    auto *st = static_cast<ParserState *>(userdata);

    switch (type) {
    case MD_BLOCK_QUOTE:
        st->flushActiveBlock();
        if (st->quoteDepth > 0) {
            --st->quoteDepth;
        }
        break;

    case MD_BLOCK_UL:
    case MD_BLOCK_OL:
        st->flushActiveBlock();
        if (!st->listStack.isEmpty()) {
            st->listStack.removeLast();
        }
        break;

    case MD_BLOCK_LI:
        st->flushActiveBlock();
        break;

    case MD_BLOCK_H:
    case MD_BLOCK_CODE:
        st->flushActiveBlock();
        break;

    case MD_BLOCK_P:
        if (st->hasActiveBlock && !st->activeBlock.isListBlock()) {
            st->flushActiveBlock();
        }
        break;

    case MD_BLOCK_HTML: {
        st->inHtmlBlock = false;
        const QString html = st->pendingHtmlBuffer.trimmed();
        st->pendingHtmlBuffer.clear();

        if (parseDropCapDirective(html)) {
            st->pendingDropCap = true;
        } else {
            int width = 100;
            QString align = QStringLiteral("center");
            if (parseImageDirective(html, width, align)
                && !st->blocks.isEmpty()
                && st->blocks.back().type == BlockType::Image) {
                st->blocks.back().imageWidthPercent = width;
                st->blocks.back().imageAlign = align;
            }
        }
        break;
    }

    case MD_BLOCK_TH:
    case MD_BLOCK_TD: {
        st->inTableCell = false;
        st->currentTableRow.append(st->currentTableCell.trimmed());
        st->currentTableCell.clear();
        break;
    }

    case MD_BLOCK_TR: {
        if (!st->currentTableRow.isEmpty()) {
            st->tableRows.append(st->currentTableRow);
            st->currentTableRow.clear();
        }
        break;
    }

    case MD_BLOCK_TABLE: {
        st->inTable = false;
        if (!st->tableRows.isEmpty()) {
            Block tbl = Block::makeDefault(BlockType::Table);
            tbl.tableRows = st->tableRows;
            st->blocks.append(std::move(tbl));
        }
        st->tableRows.clear();
        break;
    }

    default:
        break;
    }

    return 0;
}

int onEnterSpan(MD_SPANTYPE type, void *detail, void *userdata)
{
    auto *st = static_cast<ParserState *>(userdata);

    if (st->imageSpanDepth > 0) {
        if (type == MD_SPAN_IMG) {
            ++st->imageSpanDepth;
        }
        return 0;
    }

    switch (type) {
    case MD_SPAN_STRONG:
        st->appendTextToActive(QStringLiteral("**"));
        break;
    case MD_SPAN_EM:
        st->appendTextToActive(QStringLiteral("*"));
        break;
    case MD_SPAN_DEL:
        st->appendTextToActive(QStringLiteral("~~"));
        break;
#ifdef MD_FLAG_HIGHLIGHT
    case MD_SPAN_MARK:
        st->appendTextToActive(QStringLiteral("=="));
        break;
#endif
    case MD_SPAN_CODE:
        ++st->codeSpanDepth;
        st->appendTextToActive(QStringLiteral("`"));
        break;
    case MD_SPAN_A: {
        const auto *a = static_cast<const MD_SPAN_A_DETAIL *>(detail);
        ActiveLink link;
        if (a) {
            link.href = mdAttrToQString(a->href);
            link.isAutolink = [](const auto *d) -> bool {
                if constexpr (requires { d->is_autolink; }) {
                    return d->is_autolink != 0;
                }
                return false;
            }(a);
        }
        st->linkStack.append(link);
        if (!link.isAutolink) {
            st->appendTextToActive(QStringLiteral("["));
        }
        break;
    }
    case MD_SPAN_IMG: {
        const auto *img = static_cast<const MD_SPAN_IMG_DETAIL *>(detail);
        ++st->imageSpanDepth;
        st->currentSpanImage = {};
        if (img) {
            st->currentSpanImage.src = mdAttrToQString(img->src);
        }
        break;
    }
    default:
        break;
    }

    return 0;
}

int onLeaveSpan(MD_SPANTYPE type, void * /*detail*/, void *userdata)
{
    auto *st = static_cast<ParserState *>(userdata);

    if (type == MD_SPAN_IMG && st->imageSpanDepth > 0) {
        --st->imageSpanDepth;
        if (st->imageSpanDepth == 0) {
            if (st->activeBlockMayBePureImage && !st->sawPureImage
                && st->activeBlock.markdownText.trimmed().isEmpty()) {
                st->sawPureImage = true;
                st->pureImage = st->currentSpanImage;
            } else {
                // Inline image fallback inside text block
                st->activeBlockMayBePureImage = false;
                st->activeBlock.markdownText.append(
                    QStringLiteral("![%1](%2)").arg(st->currentSpanImage.alt, st->currentSpanImage.src));
            }
            st->currentSpanImage = {};
        }
        return 0;
    }

    if (st->imageSpanDepth > 0) {
        return 0;
    }

    switch (type) {
    case MD_SPAN_STRONG:
        st->appendTextToActive(QStringLiteral("**"));
        break;
    case MD_SPAN_EM:
        st->appendTextToActive(QStringLiteral("*"));
        break;
    case MD_SPAN_DEL:
        st->appendTextToActive(QStringLiteral("~~"));
        break;
#ifdef MD_FLAG_HIGHLIGHT
    case MD_SPAN_MARK:
        st->appendTextToActive(QStringLiteral("=="));
        break;
#endif
    case MD_SPAN_CODE:
        if (st->codeSpanDepth > 0) {
            --st->codeSpanDepth;
        }
        st->appendTextToActive(QStringLiteral("`"));
        break;
    case MD_SPAN_A: {
        if (!st->linkStack.isEmpty()) {
            const ActiveLink link = st->linkStack.takeLast();
            if (!link.isAutolink) {
                st->appendTextToActive(QStringLiteral("](%1)").arg(link.href));
            }
        }
        break;
    }
    default:
        break;
    }

    return 0;
}

int onText(MD_TEXTTYPE type, const MD_CHAR *text, MD_SIZE size, void *userdata)
{
    auto *st = static_cast<ParserState *>(userdata);
    const QString chunk = QString::fromUtf8(text, static_cast<qsizetype>(size));

    if (st->inHtmlBlock) {
        st->pendingHtmlBuffer.append(chunk);
        return 0;
    }

    switch (type) {
    case MD_TEXT_BR:
        st->appendTextToActive(QStringLiteral("\n"));
        break;
    case MD_TEXT_SOFTBR:
        st->appendTextToActive(QStringLiteral(" "));
        break;
    case MD_TEXT_NULLCHAR:
        st->appendTextToActive(QString(QChar(0xFFFD)));
        break;
    case MD_TEXT_CODE:
        if (st->inCodeBlock) {
            st->activeBlock.markdownText.append(chunk);
        } else {
            st->appendTextToActive(chunk);
        }
        break;
    case MD_TEXT_HTML:
        // Ignore inline HTML comments silently if encountered
        if (!chunk.trimmed().startsWith(QStringLiteral("<!--"))) {
            st->appendTextToActive(chunk);
        }
        break;
    default:
        st->appendTextToActive(chunk);
        break;
    }

    return 0;
}

} // namespace

ParsedNote MarkdownCodec::parse(QStringView markdown, const QString &fallbackTitle)
{
    ParsedNote result;
    const QString normalized = normalizeNewlines(markdown);
    const QString body = extractFrontmatter(normalized, result.metadata);

    const QByteArray utf8 = body.toUtf8();
    ParserState state;

    MD_PARSER parser{};
    parser.abi_version = 0;
    parser.flags = MD_FLAG_TASKLISTS
                 | MD_FLAG_STRIKETHROUGH
                 | MD_FLAG_PERMISSIVEAUTOLINKS
                 | MD_FLAG_TABLES;
#ifdef MD_FLAG_HIGHLIGHT
    parser.flags |= MD_FLAG_HIGHLIGHT;
#endif
    parser.enter_block = onEnterBlock;
    parser.leave_block = onLeaveBlock;
    parser.enter_span = onEnterSpan;
    parser.leave_span = onLeaveSpan;
    parser.text = onText;

    if (!utf8.isEmpty()) {
        md_parse(utf8.constData(), static_cast<MD_SIZE>(utf8.size()), &parser, &state);
        state.flushActiveBlock();
    }

    result.blocks = std::move(state.blocks);

    // Ensure at least one empty paragraph for brand-new/empty notes
    if (result.blocks.isEmpty()) {
        result.blocks.append(Block::makeDefault(BlockType::Paragraph));
    }

    // Collect inline tags, plain text, first image, and fallback title
    QStringList plainParts;
    QSet<QString> seenInlineTags;

    for (const Block &b : result.blocks) {
        if (b.type == BlockType::Image) {
            if (result.firstImagePath.isEmpty() && !b.imagePath.isEmpty()) {
                result.firstImagePath = b.imagePath;
            }
            if (!b.imageCaption.isEmpty()) {
                plainParts.append(b.imageCaption);
            }
            continue;
        }

        if (b.type == BlockType::TaskBoard) {
            for (const TaskColumn &col : b.boardColumns) {
                plainParts.append(col.title);
                for (const TaskCard &card : col.cards) {
                    plainParts.append(card.title);
                    for (const QString &t : card.tags) {
                        const QString norm = t.toLower();
                        if (!seenInlineTags.contains(norm)) {
                            seenInlineTags.insert(norm);
                            result.metadata.inlineTags.append(norm);
                        }
                    }
                }
            }
            continue;
        }

        if (b.type == BlockType::Table) {
            for (const QStringList &row : b.tableRows) {
                for (const QString &cell : row) {
                    if (!cell.trimmed().isEmpty()) {
                        plainParts.append(stripInlineMarkdown(cell));
                    }
                }
            }
            continue;
        }

        if (b.type == BlockType::Code) {
            if (!b.markdownText.isEmpty()) {
                plainParts.append(b.markdownText);
            }
            continue;
        }

        if (b.isTextBlock() && !b.markdownText.isEmpty()) {
            const QString stripped = stripInlineMarkdown(b.markdownText);
            if (!stripped.isEmpty()) {
                plainParts.append(stripped);
            }
            for (const QString &tag : extractInlineTags(b.markdownText)) {
                if (!seenInlineTags.contains(tag)) {
                    seenInlineTags.insert(tag);
                    result.metadata.inlineTags.append(tag);
                }
            }
        }
    }

    result.plainText = plainParts.join(QLatin1Char('\n'));

    // Derive title if YAML frontmatter omitted it
    if (result.metadata.title.trimmed().isEmpty()) {
        for (const Block &b : result.blocks) {
            if ((b.type == BlockType::Heading1 || b.type == BlockType::Heading2)
                && !b.markdownText.trimmed().isEmpty()) {
                result.metadata.title = stripInlineMarkdown(b.markdownText).trimmed();
                break;
            }
        }
    }
    if (result.metadata.title.trimmed().isEmpty()) {
        if (!fallbackTitle.trimmed().isEmpty()) {
            result.metadata.title = fallbackTitle.trimmed();
        } else {
            for (const Block &b : result.blocks) {
                if (b.isTextBlock() && !b.markdownText.trimmed().isEmpty()) {
                    result.metadata.title = stripInlineMarkdown(b.markdownText).left(80).trimmed();
                    break;
                }
            }
        }
    }
    if (result.metadata.title.trimmed().isEmpty()) {
        result.metadata.title = QStringLiteral("Untitled Note");
    }

    return result;
}

QString MarkdownCodec::serialize(const NoteMetadata &metadata, const QVector<Block> &blocks)
{
    QString out;

    // 1. YAML Frontmatter
    if (metadata.hasFrontmatterData()) {
        out += QStringLiteral("---\n");
        if (!metadata.title.trimmed().isEmpty()) {
            out += QStringLiteral("title: ") + quoteYamlIfNeeded(metadata.title.trimmed()) + QLatin1Char('\n');
        }
        if (!metadata.tags.isEmpty()) {
            out += QStringLiteral("tags:\n");
            QSet<QString> emitted;
            for (const QString &rawTag : metadata.tags) {
                QString t = rawTag.trimmed();
                while (t.startsWith(QLatin1Char('#'))) {
                    t.remove(0, 1);
                }
                t = t.toLower();
                if (!t.isEmpty() && !emitted.contains(t)) {
                    emitted.insert(t);
                    out += QStringLiteral("  - ") + quoteYamlIfNeeded(t) + QLatin1Char('\n');
                }
            }
        }
        if (metadata.pinned) {
            out += QStringLiteral("pinned: true\n");
        }
        if (metadata.createdAt.isValid()) {
            out += QStringLiteral("created: ") + metadata.createdAt.toUTC().toString(Qt::ISODate) + QLatin1Char('\n');
        }
        if (metadata.updatedAt.isValid()) {
            out += QStringLiteral("updated: ") + metadata.updatedAt.toUTC().toString(Qt::ISODate) + QLatin1Char('\n');
        }
        for (auto it = metadata.extraFrontmatter.cbegin(); it != metadata.extraFrontmatter.cend(); ++it) {
            out += it.key() + QStringLiteral(": ") + it.value() + QLatin1Char('\n');
        }
        out += QStringLiteral("---\n\n");
    }

    // 2. Blocks
    for (int i = 0; i < blocks.size(); ++i) {
        const Block &b = blocks[i];
        const bool prevWasSameList = (i > 0) && b.isListBlock() && blocks[i - 1].isListBlock();

        if (i > 0) {
            out += prevWasSameList ? QStringLiteral("\n") : QStringLiteral("\n\n");
        }

        const QString indent = QString(b.indentLevel * 2, QLatin1Char(' '));

        switch (b.type) {
        case BlockType::Paragraph:
            if (b.dropCap) {
                out += QStringLiteral("<!-- dropcap -->\n");
            }
            out += b.markdownText;
            break;

        case BlockType::Heading1:
            out += QStringLiteral("# ") + b.markdownText;
            break;

        case BlockType::Heading2:
            out += QStringLiteral("## ") + b.markdownText;
            break;

        case BlockType::Heading3:
            out += QStringLiteral("### ") + b.markdownText;
            break;

        case BlockType::BulletList:
            out += indent + QStringLiteral("- ") + b.markdownText;
            break;

        case BlockType::NumberedList:
            out += indent + QString::number(std::max(1, b.listIndex)) + QStringLiteral(". ") + b.markdownText;
            break;

        case BlockType::Checklist:
            out += indent + (b.checked ? QStringLiteral("- [x] ") : QStringLiteral("- [ ] ")) + b.markdownText;
            break;

        case BlockType::Quote: {
            const QStringList lines = b.markdownText.split(QLatin1Char('\n'));
            for (int li = 0; li < lines.size(); ++li) {
                if (li > 0) {
                    out += QLatin1Char('\n');
                }
                out += QStringLiteral("> ") + lines[li];
            }
            break;
        }

        case BlockType::Code:
            out += QStringLiteral("```") + b.codeLanguage + QLatin1Char('\n');
            out += b.markdownText;
            if (!b.markdownText.isEmpty() && !b.markdownText.endsWith(QLatin1Char('\n'))) {
                out += QLatin1Char('\n');
            }
            out += QStringLiteral("```");
            break;

        case BlockType::Divider:
            out += QStringLiteral("---");
            break;

        case BlockType::Image:
            out += QStringLiteral("![%1](%2)").arg(b.imageCaption, b.imagePath);
            if (b.imageWidthPercent != 100 || b.imageAlign != QLatin1String("center")) {
                out += QStringLiteral("\n<!-- image: width=%1% align=%2 -->")
                           .arg(std::clamp(b.imageWidthPercent, 20, 100))
                           .arg(b.imageAlign.isEmpty() ? QStringLiteral("center") : b.imageAlign);
            }
            break;

        case BlockType::TaskBoard:
            out += QStringLiteral("```taskboard\n");
            out += serializeTaskBoard(b.boardColumns);
            if (!out.endsWith(QLatin1Char('\n'))) {
                out += QLatin1Char('\n');
            }
            out += QStringLiteral("```");
            break;

        case BlockType::Table: {
            const int rowCount = static_cast<int>(b.tableRows.size());
            int colCount = 0;
            for (const QStringList &r : b.tableRows) {
                colCount = std::max(colCount, static_cast<int>(r.size()));
            }
            if (rowCount == 0 || colCount == 0) {
                out += QStringLiteral("| Column 1 | Column 2 |\n| --- | --- |\n|  |  |");
                break;
            }
            auto escapeCell = [](QString c) {
                c.replace(QLatin1Char('|'), QStringLiteral("\\|"));
                c.replace(QLatin1Char('\n'), QLatin1Char(' '));
                return c;
            };
            auto formatRow = [&](const QStringList &r) {
                QString line = QStringLiteral("|");
                for (int c = 0; c < colCount; ++c) {
                    const QString val = (c < r.size()) ? escapeCell(r[c]) : QString();
                    line += QStringLiteral(" ") + val + QStringLiteral(" |");
                }
                return line;
            };
            out += formatRow(b.tableRows[0]) + QLatin1Char('\n');
            QString sep = QStringLiteral("|");
            for (int c = 0; c < colCount; ++c) {
                sep += QStringLiteral(" --- |");
            }
            out += sep;
            for (int r = 1; r < rowCount; ++r) {
                out += QLatin1Char('\n') + formatRow(b.tableRows[r]);
            }
            break;
        }
        }
    }

    if (!out.endsWith(QLatin1Char('\n'))) {
        out += QLatin1Char('\n');
    }

    return out;
}

QVector<TaskColumn> MarkdownCodec::parseTaskBoard(QStringView content)
{
    QVector<TaskColumn> columns;
    const QString normalized = normalizeNewlines(content);
    const QStringList lines = normalized.split(QLatin1Char('\n'));

    static const QRegularExpression colRe(QStringLiteral(R"(^##\s+(.+)$)"));
    static const QRegularExpression cardRe(QStringLiteral(R"(^-\s+\[([ xX])\]\s+(.+)$)"));
    static const QRegularExpression tagTokenRe(QStringLiteral(R"(^#([A-Za-z][A-Za-z0-9_/-]*)$)"));
    static const QRegularExpression prioTokenRe(QStringLiteral(R"(^!(low|medium|high)$)"),
                                                QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression dueTokenRe(QStringLiteral(R"(^\^(\d{4}-\d{2}-\d{2})$)"));

    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty()) {
            continue;
        }

        if (const auto cm = colRe.match(line); cm.hasMatch()) {
            TaskColumn col;
            col.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            col.title = cm.captured(1).trimmed();
            columns.append(std::move(col));
            continue;
        }

        if (const auto tm = cardRe.match(line); tm.hasMatch()) {
            if (columns.isEmpty()) {
                TaskColumn defaultCol;
                defaultCol.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                defaultCol.title = QStringLiteral("To Do");
                columns.append(std::move(defaultCol));
            }

            TaskCard card;
            card.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            card.completed = (tm.captured(1).compare(QLatin1String("x"), Qt::CaseInsensitive) == 0);

            const QStringList tokens = tm.captured(2).trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
            QStringList titleParts;
            for (const QString &tok : tokens) {
                if (const auto mTag = tagTokenRe.match(tok); mTag.hasMatch()) {
                    card.tags.append(mTag.captured(1).toLower());
                } else if (const auto mPrio = prioTokenRe.match(tok); mPrio.hasMatch()) {
                    card.priority = mPrio.captured(1).toLower();
                } else if (const auto mDue = dueTokenRe.match(tok); mDue.hasMatch()) {
                    card.dueDate = mDue.captured(1);
                } else {
                    titleParts.append(tok);
                }
            }
            card.title = titleParts.join(QLatin1Char(' '));
            columns.back().cards.append(std::move(card));
        }
    }

    if (columns.isEmpty()) {
        Block fallback = Block::makeDefault(BlockType::TaskBoard);
        return fallback.boardColumns;
    }

    return columns;
}

QString MarkdownCodec::serializeTaskBoard(const QVector<TaskColumn> &columns)
{
    QString out;
    for (int i = 0; i < columns.size(); ++i) {
        if (i > 0) {
            out += QLatin1Char('\n');
        }
        const TaskColumn &col = columns[i];
        out += QStringLiteral("## ") + col.title.trimmed() + QLatin1Char('\n');
        for (const TaskCard &card : col.cards) {
            out += card.completed ? QStringLiteral("- [x] ") : QStringLiteral("- [ ] ");
            out += card.title.trimmed();
            for (const QString &tag : card.tags) {
                if (!tag.trimmed().isEmpty()) {
                    out += QStringLiteral(" #") + tag.trimmed().toLower();
                }
            }
            if (!card.priority.trimmed().isEmpty()) {
                out += QStringLiteral(" !") + card.priority.trimmed().toLower();
            }
            if (!card.dueDate.trimmed().isEmpty()) {
                out += QStringLiteral(" ^") + card.dueDate.trimmed();
            }
            out += QLatin1Char('\n');
        }
    }
    return out;
}

QStringList MarkdownCodec::extractInlineTags(QStringView text)
{
    QString cleaned = text.toString();
    // Strip inline code spans and markdown link destinations so "#anchor" or `#code` aren't treated as tags
    static const QRegularExpression codeSpanRe(QStringLiteral(R"(`[^`]*`)"));
    static const QRegularExpression linkDestRe(QStringLiteral(R"(\]\([^)]*\))"));
    cleaned.remove(codeSpanRe);
    cleaned.replace(linkDestRe, QStringLiteral("]"));

    static const QRegularExpression tagRe(QStringLiteral(R"((?:^|[\s(])#([A-Za-z][A-Za-z0-9_/-]*))"));
    QStringList tags;
    QSet<QString> seen;

    auto it = tagRe.globalMatch(cleaned);
    while (it.hasNext()) {
        const auto m = it.next();
        QString tag = m.captured(1).toLower();
        while (tag.endsWith(QLatin1Char('/'))) {
            tag.chop(1);
        }
        if (!tag.isEmpty() && !seen.contains(tag)) {
            seen.insert(tag);
            tags.append(tag);
        }
    }
    return tags;
}

QString MarkdownCodec::stripInlineMarkdown(QStringView markdown)
{
    QString s = markdown.toString();
    // [label](url) -> label
    static const QRegularExpression linkRe(QStringLiteral(R"(\[([^\]]+)\]\([^)]+\))"));
    s.replace(linkRe, QStringLiteral(R"(\1)"));
    // Remove **, *, ~~, ==, `, <u>, </u>
    static const QRegularExpression markersRe(QStringLiteral(R"(\*\*|\*|~~|==|`|<\/?u>)"));
    s.remove(markersRe);
    return s.simplified();
}

QString MarkdownCodec::buildExcerpt(const QVector<Block> &blocks, int maxChars)
{
    QStringList parts;
    for (const Block &b : blocks) {
        if (b.type == BlockType::Heading1) {
            continue; // Usually repeats the note title
        }
        if (b.type == BlockType::Image) {
            if (!b.imageCaption.trimmed().isEmpty()) {
                parts.append(b.imageCaption.trimmed());
            }
            continue;
        }
        if (b.type == BlockType::TaskBoard) {
            int totalCards = 0;
            int doneCards = 0;
            for (const TaskColumn &c : b.boardColumns) {
                totalCards += c.cards.size();
                for (const TaskCard &card : c.cards) {
                    if (card.completed) ++doneCards;
                }
            }
            parts.append(QStringLiteral("Task Board (%1/%2 done)").arg(doneCards).arg(totalCards));
            continue;
        }
        if (b.type == BlockType::Table) {
            parts.append(QStringLiteral("Table (%1 rows)").arg(b.tableRows.size()));
            continue;
        }
        if (b.isTextBlock() && !b.markdownText.trimmed().isEmpty()) {
            parts.append(stripInlineMarkdown(b.markdownText));
        }
        if (parts.join(QStringLiteral(" ")).size() >= maxChars) {
            break;
        }
    }

    QString excerpt = parts.join(QStringLiteral(" ")).simplified();
    if (excerpt.size() > maxChars) {
        excerpt = excerpt.left(maxChars - 1).trimmed() + QChar(0x2026);
    }
    return excerpt;
}

} // namespace notes
