#include "core/BlockDocument.h"

#include "core/DocumentCommands.h"
#include "core/MarkdownCodec.h"
#include "storage/VaultManager.h"

#include <QRegularExpression>
#include <QSet>
#include <QUuid>
#include <algorithm>

namespace notes {

BlockDocument::BlockDocument(VaultManager *vault, QObject *parent)
    : QAbstractListModel(parent)
    , m_vault(vault)
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(400);
    connect(&m_saveTimer, &QTimer::timeout, this, &BlockDocument::saveNow);

    connect(&m_undoStack, &QUndoStack::canUndoChanged, this, &BlockDocument::undoStateChanged);
    connect(&m_undoStack, &QUndoStack::canRedoChanged, this, &BlockDocument::undoStateChanged);
}

int BlockDocument::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_blocks.size();
}

QVariant BlockDocument::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_blocks.size()) {
        return {};
    }

    const Block &b = m_blocks[index.row()];
    switch (role) {
    case BlockIdRole:          return QVariant::fromValue<qulonglong>(b.id);
    case BlockTypeRole:        return blockTypeToString(b.type);
    case MarkdownTextRole:     return b.markdownText;
    case IndentLevelRole:      return b.indentLevel;
    case ListIndexRole:        return b.listIndex;
    case CheckedRole:          return b.checked;
    case DropCapRole:          return b.dropCap;
    case CodeLanguageRole:     return b.codeLanguage;
    case ImagePathRole:        return b.imagePath;
    case ImageCaptionRole:     return b.imageCaption;
    case ImageWidthPercentRole:return b.imageWidthPercent;
    case ImageAlignRole:       return b.imageAlign;
    case TaskBoardColumnCountRole: return b.boardColumns.size();
    case TaskBoardSummaryRole: {
        int total = 0;
        int done = 0;
        for (const TaskColumn &c : b.boardColumns) {
            total += c.cards.size();
            for (const TaskCard &card : c.cards) {
                if (card.completed) ++done;
            }
        }
        return QStringLiteral("%1 columns · %2/%3 tasks done").arg(b.boardColumns.size()).arg(done).arg(total);
    }
    case RevisionRole:         return m_revisions[index.row()];
    default:                   return {};
    }
}

QHash<int, QByteArray> BlockDocument::roleNames() const
{
    return {
        {BlockIdRole, "blockId"},
        {BlockTypeRole, "blockType"},
        {MarkdownTextRole, "markdownText"},
        {IndentLevelRole, "indentLevel"},
        {ListIndexRole, "listIndex"},
        {CheckedRole, "checked"},
        {DropCapRole, "dropCap"},
        {CodeLanguageRole, "codeLanguage"},
        {ImagePathRole, "imagePath"},
        {ImageCaptionRole, "imageCaption"},
        {ImageWidthPercentRole, "imageWidthPercent"},
        {ImageAlignRole, "imageAlign"},
        {TaskBoardColumnCountRole, "taskBoardColumnCount"},
        {TaskBoardSummaryRole, "taskBoardSummary"},
        {RevisionRole, "revision"}
    };
}

bool BlockDocument::loadNote(const QString &relPath)
{
    if (m_dirty && !m_relPath.isEmpty()) {
        saveNow();
    }

    if (!m_vault || relPath.isEmpty()) {
        clear();
        return false;
    }

    m_saveTimer.stop();
    const ParsedNote parsed = m_vault->loadNote(relPath);

    beginResetModel();
    m_relPath = relPath;
    m_metadata = parsed.metadata;
    m_blocks = parsed.blocks;
    if (m_blocks.isEmpty()) {
        m_blocks.append(Block::makeDefault(BlockType::Paragraph));
    }
    m_revisions.fill(1, m_blocks.size());
    m_undoStack.clear();
    renumberOrderedLists();
    endResetModel();

    setDirty(false);
    recomputeWordCountAndInlineTags();

    emit noteLoaded();
    emit metadataChanged();
    emit countChanged();
    return true;
}

void BlockDocument::loadFromMarkdown(const QString &markdown, const QString &fallbackTitle)
{
    m_saveTimer.stop();
    const ParsedNote parsed = MarkdownCodec::parse(markdown, fallbackTitle);

    beginResetModel();
    m_metadata = parsed.metadata;
    m_blocks = parsed.blocks;
    if (m_blocks.isEmpty()) {
        m_blocks.append(Block::makeDefault(BlockType::Paragraph));
    }
    m_revisions.fill(1, m_blocks.size());
    m_undoStack.clear();
    renumberOrderedLists();
    endResetModel();

    setDirty(false);
    recomputeWordCountAndInlineTags();

    emit noteLoaded();
    emit metadataChanged();
    emit countChanged();
}

void BlockDocument::clear()
{
    m_saveTimer.stop();
    beginResetModel();
    m_relPath.clear();
    m_metadata = {};
    m_blocks.clear();
    m_revisions.clear();
    m_undoStack.clear();
    endResetModel();

    setDirty(false);
    m_wordCount = 0;

    emit noteLoaded();
    emit metadataChanged();
    emit wordCountChanged();
    emit countChanged();
}

bool BlockDocument::saveNow()
{
    m_saveTimer.stop();
    if (!m_vault || m_relPath.isEmpty()) {
        setDirty(false);
        return false;
    }

    const bool ok = m_vault->saveNote(m_relPath, m_metadata, m_blocks);
    if (ok) {
        setDirty(false);
        emit saved(m_relPath);
    }
    return ok;
}

QString BlockDocument::toRawMarkdown() const
{
    return MarkdownCodec::serialize(m_metadata, m_blocks);
}

void BlockDocument::applyRawMarkdown(const QString &markdown)
{
    const ParsedNote parsed = MarkdownCodec::parse(markdown, m_metadata.title);

    beginResetModel();
    m_metadata = parsed.metadata;
    m_blocks = parsed.blocks;
    if (m_blocks.isEmpty()) {
        m_blocks.append(Block::makeDefault(BlockType::Paragraph));
    }
    m_revisions.fill(1, m_blocks.size());
    m_undoStack.clear();
    renumberOrderedLists();
    endResetModel();

    recomputeWordCountAndInlineTags();
    emit metadataChanged();
    emit countChanged();
    markDirty();
}

QString BlockDocument::folder() const
{
    const int slash = m_relPath.lastIndexOf(QLatin1Char('/'));
    return (slash > 0) ? m_relPath.left(slash) : QString();
}

void BlockDocument::setTitle(const QString &newTitle)
{
    const QString cleaned = newTitle.trimmed();
    if (cleaned == m_metadata.title) {
        return;
    }
    m_undoStack.push(new UpdateTitleCommand(this, m_metadata.title, cleaned));
}

void BlockDocument::togglePin()
{
    m_metadata.pinned = !m_metadata.pinned;
    emit metadataChanged();
    markDirty();
    saveNow();
}

void BlockDocument::addTag(const QString &tag)
{
    QString clean = tag.trimmed();
    while (clean.startsWith(QLatin1Char('#'))) {
        clean.remove(0, 1);
    }
    clean = clean.toLower();
    if (clean.isEmpty()) {
        return;
    }

    for (const QString &existing : m_metadata.tags) {
        if (existing.compare(clean, Qt::CaseInsensitive) == 0) {
            return;
        }
    }
    m_metadata.tags.append(clean);
    emit metadataChanged();
    markDirty();
    saveNow();
}

void BlockDocument::removeTag(const QString &tag)
{
    const QString clean = tag.trimmed().toLower();
    bool changed = false;
    for (int i = m_metadata.tags.size() - 1; i >= 0; --i) {
        if (m_metadata.tags[i].compare(clean, Qt::CaseInsensitive) == 0) {
            m_metadata.tags.removeAt(i);
            changed = true;
        }
    }
    if (changed) {
        emit metadataChanged();
        markDirty();
        saveNow();
    }
}

void BlockDocument::updateBlockText(int row, const QString &markdownText, bool fromUserTyping)
{
    if (row < 0 || row >= m_blocks.size()) {
        return;
    }
    if (m_blocks[row].markdownText == markdownText) {
        return;
    }
    m_undoStack.push(new UpdateTextCommand(
        this, m_blocks[row].id, m_blocks[row].markdownText, markdownText, fromUserTyping));
}

int BlockDocument::insertBlockAfter(int row, const QString &typeStr, const QString &markdownText)
{
    const int insertRow = std::clamp(row + 1, 0, static_cast<int>(m_blocks.size()));
    Block b = Block::makeDefault(blockTypeFromString(typeStr));
    b.markdownText = markdownText;
    m_undoStack.push(new InsertBlockCommand(this, insertRow, std::move(b), true));
    return insertRow;
}

int BlockDocument::appendBlock(const QString &typeStr, const QString &markdownText)
{
    return insertBlockAfter(m_blocks.size() - 1, typeStr, markdownText);
}

void BlockDocument::deleteBlock(int row)
{
    if (row < 0 || row >= m_blocks.size()) {
        return;
    }
    m_undoStack.push(new DeleteBlockCommand(this, row));
}

void BlockDocument::duplicateBlock(int row)
{
    if (row < 0 || row >= m_blocks.size()) {
        return;
    }
    Block copy = m_blocks[row];
    copy.id = Block::nextBlockId();
    m_undoStack.push(new InsertBlockCommand(this, row + 1, std::move(copy), true));
}

void BlockDocument::splitBlock(int row, const QString &beforeMarkdown, const QString &afterMarkdown)
{
    if (row < 0 || row >= m_blocks.size()) {
        return;
    }

    const Block &curr = m_blocks[row];
    // Pressing Enter on an empty list item or quote exits the list/quote back to a Paragraph (familiar UX)
    if ((curr.isListBlock() || curr.type == BlockType::Quote)
        && beforeMarkdown.trimmed().isEmpty()
        && afterMarkdown.trimmed().isEmpty()) {
        if (curr.isListBlock() && curr.indentLevel > 0) {
            outdentBlock(row);
        } else {
            m_undoStack.push(new ConvertBlockTypeCommand(this, row, BlockType::Paragraph, QString(), true));
        }
        return;
    }

    m_undoStack.push(new SplitBlockCommand(this, row, beforeMarkdown, afterMarkdown));
}

void BlockDocument::handleBackspaceAtStart(int row)
{
    if (row < 0 || row >= m_blocks.size()) {
        return;
    }

    const Block &curr = m_blocks[row];

    // Non-paragraph text blocks revert to Paragraph (or outdent) before merging upwards
    if (curr.isListBlock() && curr.indentLevel > 0) {
        outdentBlock(row);
        return;
    }
    if (curr.type != BlockType::Paragraph && curr.isTextBlock() && curr.type != BlockType::Code) {
        m_undoStack.push(new ConvertBlockTypeCommand(this, row, BlockType::Paragraph, QString(), false));
        return;
    }
    if (curr.dropCap) {
        toggleDropCap(row);
        return;
    }

    if (row == 0) {
        return;
    }

    const Block &prev = m_blocks[row - 1];
    if (!prev.isTextBlock() || prev.type == BlockType::Code) {
        // If current block is empty, remove it and focus previous; otherwise delete preceding divider
        if (prev.type == BlockType::Divider) {
            deleteBlock(row - 1);
            emit focusBlockRequested(row - 1, 0);
        } else if (curr.markdownText.isEmpty()) {
            deleteBlock(row);
        }
        return;
    }

    m_undoStack.push(new MergeWithPreviousCommand(this, row));
}

void BlockDocument::convertBlockType(int row,
                                     const QString &typeStr,
                                     const QString &replacementMarkdown,
                                     bool replaceMarkdown,
                                     bool checked,
                                     const QString &codeLanguage)
{
    if (row < 0 || row >= m_blocks.size()) {
        return;
    }
    const BlockType targetType = blockTypeFromString(typeStr);

    // Converting into a Divider also ensures a Paragraph follows so user can keep typing immediately
    if (targetType == BlockType::Divider) {
        m_undoStack.beginMacro(QStringLiteral("Insert Divider"));
        m_undoStack.push(new ConvertBlockTypeCommand(this, row, BlockType::Divider, QString(), true));
        if (row == m_blocks.size() - 1 || !m_blocks[row + 1].isTextBlock()) {
            m_undoStack.push(new InsertBlockCommand(this, row + 1, Block::makeDefault(BlockType::Paragraph), true));
        } else {
            emit focusBlockRequested(row + 1, 0);
        }
        m_undoStack.endMacro();
        return;
    }

    m_undoStack.push(new ConvertBlockTypeCommand(
        this, row, targetType, replacementMarkdown, replaceMarkdown, checked, codeLanguage));
}

void BlockDocument::toggleChecklist(int row)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Checklist) {
        return;
    }
    m_undoStack.push(new ToggleChecklistCommand(this, row));
}

void BlockDocument::toggleDropCap(int row)
{
    if (row < 0 || row >= m_blocks.size()) {
        return;
    }
    m_undoStack.push(new ToggleDropCapCommand(this, row));
}

void BlockDocument::indentBlock(int row)
{
    if (row < 0 || row >= m_blocks.size() || !m_blocks[row].isListBlock()) {
        return;
    }
    const int next = std::min(4, m_blocks[row].indentLevel + 1);
    if (next != m_blocks[row].indentLevel) {
        m_undoStack.push(new SetIndentCommand(this, row, next));
    }
}

void BlockDocument::outdentBlock(int row)
{
    if (row < 0 || row >= m_blocks.size() || !m_blocks[row].isListBlock()) {
        return;
    }
    const int next = std::max(0, m_blocks[row].indentLevel - 1);
    if (next != m_blocks[row].indentLevel) {
        m_undoStack.push(new SetIndentCommand(this, row, next));
    }
}

void BlockDocument::setCodeLanguage(int row, const QString &language)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Code) {
        return;
    }
    if (m_blocks[row].codeLanguage == language.trimmed()) {
        return;
    }
    m_undoStack.push(new SetCodeLanguageCommand(this, row, language));
}

void BlockDocument::moveBlock(int fromRow, int toRow)
{
    if (fromRow < 0 || fromRow >= m_blocks.size() || toRow < 0 || toRow >= m_blocks.size() || fromRow == toRow) {
        return;
    }
    const int targetInsertion = (toRow > fromRow) ? (toRow + 1) : toRow;
    moveBlockRange(fromRow, 1, targetInsertion);
}

void BlockDocument::moveBlockRange(int fromRow, int count, int targetRow)
{
    if (count <= 0 || fromRow < 0 || fromRow + count > m_blocks.size()) {
        return;
    }
    targetRow = std::clamp(targetRow, 0, static_cast<int>(m_blocks.size()));
    if (targetRow >= fromRow && targetRow <= fromRow + count) {
        return; // No-op move into own span
    }
    m_undoStack.push(new MoveBlockRangeCommand(this, fromRow, count, targetRow));
}

int BlockDocument::insertImageAfter(int row, const QString &imagePath, const QString &caption)
{
    if (imagePath.trimmed().isEmpty()) {
        return -1;
    }
    const int insertRow = std::clamp(row + 1, 0, static_cast<int>(m_blocks.size()));
    Block img = Block::makeDefault(BlockType::Image);
    img.imagePath = imagePath.trimmed();
    img.imageCaption = caption.trimmed();

    m_undoStack.beginMacro(QStringLiteral("Insert Image"));
    m_undoStack.push(new InsertBlockCommand(this, insertRow, std::move(img), false));
    // Ensure a paragraph follows when inserting at end of document so user can keep writing
    if (insertRow == m_blocks.size() - 1) {
        m_undoStack.push(new InsertBlockCommand(this, insertRow + 1, Block::makeDefault(BlockType::Paragraph), true));
    }
    m_undoStack.endMacro();
    return insertRow;
}

void BlockDocument::replaceImage(int row, const QString &imagePath)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Image || imagePath.trimmed().isEmpty()) {
        return;
    }
    const Block &b = m_blocks[row];
    m_undoStack.push(new UpdateImageCommand(
        this, b.id, imagePath.trimmed(), b.imageCaption, b.imageWidthPercent, b.imageAlign, false));
}

void BlockDocument::updateImageProperties(int row,
                                          const QString &caption,
                                          int widthPercent,
                                          const QString &align,
                                          bool mergeableResize)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Image) {
        return;
    }
    const Block &b = m_blocks[row];
    const int clampedW = std::clamp(widthPercent, 20, 100);
    const QString normAlign = align.trimmed().isEmpty() ? b.imageAlign : align.trimmed().toLower();
    if (b.imageCaption == caption && b.imageWidthPercent == clampedW && b.imageAlign == normAlign) {
        return;
    }
    m_undoStack.push(new UpdateImageCommand(
        this, b.id, b.imagePath, caption, clampedW, normAlign, mergeableResize));
}

QVariantList BlockDocument::taskBoardData(int row) const
{
    QVariantList colsOut;
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) {
        return colsOut;
    }

    for (const TaskColumn &col : m_blocks[row].boardColumns) {
        QVariantList cardsOut;
        for (const TaskCard &card : col.cards) {
            cardsOut.append(QVariantMap{
                {QStringLiteral("id"), card.id},
                {QStringLiteral("title"), card.title},
                {QStringLiteral("completed"), card.completed},
                {QStringLiteral("priority"), card.priority},
                {QStringLiteral("tags"), card.tags},
                {QStringLiteral("dueDate"), card.dueDate}
            });
        }
        colsOut.append(QVariantMap{
            {QStringLiteral("id"), col.id},
            {QStringLiteral("title"), col.title},
            {QStringLiteral("cards"), cardsOut}
        });
    }
    return colsOut;
}

void BlockDocument::addTaskColumn(int row, const QString &title)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) return;
    const QString clean = title.trimmed().isEmpty() ? QStringLiteral("New Column") : title.trimmed();
    QVector<TaskColumn> next = m_blocks[row].boardColumns;
    TaskColumn col;
    col.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    col.title = clean;
    next.append(std::move(col));
    m_undoStack.push(new UpdateTaskBoardCommand(this, m_blocks[row].id, m_blocks[row].boardColumns, std::move(next), QStringLiteral("Add Column")));
}

void BlockDocument::renameTaskColumn(int row, int colIndex, const QString &newTitle)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) return;
    if (colIndex < 0 || colIndex >= m_blocks[row].boardColumns.size()) return;
    const QString clean = newTitle.trimmed();
    if (clean.isEmpty() || clean == m_blocks[row].boardColumns[colIndex].title) return;

    QVector<TaskColumn> next = m_blocks[row].boardColumns;
    next[colIndex].title = clean;
    m_undoStack.push(new UpdateTaskBoardCommand(this, m_blocks[row].id, m_blocks[row].boardColumns, std::move(next), QStringLiteral("Rename Column")));
}

void BlockDocument::deleteTaskColumn(int row, int colIndex)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) return;
    if (colIndex < 0 || colIndex >= m_blocks[row].boardColumns.size() || m_blocks[row].boardColumns.size() <= 1) return;

    QVector<TaskColumn> next = m_blocks[row].boardColumns;
    next.removeAt(colIndex);
    m_undoStack.push(new UpdateTaskBoardCommand(this, m_blocks[row].id, m_blocks[row].boardColumns, std::move(next), QStringLiteral("Delete Column")));
}

void BlockDocument::moveTaskColumn(int row, int fromCol, int toCol)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) return;
    const int n = static_cast<int>(m_blocks[row].boardColumns.size());
    if (fromCol < 0 || fromCol >= n || toCol < 0 || toCol >= n || fromCol == toCol) return;

    QVector<TaskColumn> next = m_blocks[row].boardColumns;
    TaskColumn col = std::move(next[fromCol]);
    next.removeAt(fromCol);
    next.insert(toCol, std::move(col));
    m_undoStack.push(new UpdateTaskBoardCommand(this, m_blocks[row].id, m_blocks[row].boardColumns, std::move(next), QStringLiteral("Move Column")));
}

void BlockDocument::addTaskCard(int row,
                                int colIndex,
                                const QString &title,
                                const QString &priority,
                                const QStringList &tags,
                                const QString &dueDate)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) return;
    if (colIndex < 0 || colIndex >= m_blocks[row].boardColumns.size()) return;
    const QString clean = title.trimmed();
    if (clean.isEmpty()) return;

    QVector<TaskColumn> next = m_blocks[row].boardColumns;
    TaskCard card;
    card.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    card.title = clean;
    card.priority = priority.trimmed().toLower();
    card.dueDate = dueDate.trimmed();
    for (const QString &t : tags) {
        QString ct = t.trimmed().toLower();
        while (ct.startsWith(QLatin1Char('#'))) ct.remove(0, 1);
        if (!ct.isEmpty() && !card.tags.contains(ct)) card.tags.append(ct);
    }
    next[colIndex].cards.append(std::move(card));
    m_undoStack.push(new UpdateTaskBoardCommand(this, m_blocks[row].id, m_blocks[row].boardColumns, std::move(next), QStringLiteral("Add Task")));
}

void BlockDocument::updateTaskCard(int row,
                                   int colIndex,
                                   int cardIndex,
                                   const QString &title,
                                   const QString &priority,
                                   const QStringList &tags,
                                   const QString &dueDate)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) return;
    if (colIndex < 0 || colIndex >= m_blocks[row].boardColumns.size()) return;
    if (cardIndex < 0 || cardIndex >= m_blocks[row].boardColumns[colIndex].cards.size()) return;

    QVector<TaskColumn> next = m_blocks[row].boardColumns;
    TaskCard &card = next[colIndex].cards[cardIndex];
    if (!title.trimmed().isEmpty()) card.title = title.trimmed();
    card.priority = priority.trimmed().toLower();
    card.dueDate = dueDate.trimmed();
    card.tags.clear();
    for (const QString &t : tags) {
        QString ct = t.trimmed().toLower();
        while (ct.startsWith(QLatin1Char('#'))) ct.remove(0, 1);
        if (!ct.isEmpty() && !card.tags.contains(ct)) card.tags.append(ct);
    }
    m_undoStack.push(new UpdateTaskBoardCommand(this, m_blocks[row].id, m_blocks[row].boardColumns, std::move(next), QStringLiteral("Edit Task")));
}

void BlockDocument::toggleTaskCard(int row, int colIndex, int cardIndex)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) return;
    if (colIndex < 0 || colIndex >= m_blocks[row].boardColumns.size()) return;
    if (cardIndex < 0 || cardIndex >= m_blocks[row].boardColumns[colIndex].cards.size()) return;

    QVector<TaskColumn> next = m_blocks[row].boardColumns;
    next[colIndex].cards[cardIndex].completed = !next[colIndex].cards[cardIndex].completed;
    m_undoStack.push(new UpdateTaskBoardCommand(this, m_blocks[row].id, m_blocks[row].boardColumns, std::move(next), QStringLiteral("Toggle Task")));
}

void BlockDocument::deleteTaskCard(int row, int colIndex, int cardIndex)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) return;
    if (colIndex < 0 || colIndex >= m_blocks[row].boardColumns.size()) return;
    if (cardIndex < 0 || cardIndex >= m_blocks[row].boardColumns[colIndex].cards.size()) return;

    QVector<TaskColumn> next = m_blocks[row].boardColumns;
    next[colIndex].cards.removeAt(cardIndex);
    m_undoStack.push(new UpdateTaskBoardCommand(this, m_blocks[row].id, m_blocks[row].boardColumns, std::move(next), QStringLiteral("Delete Task")));
}

void BlockDocument::moveTaskCard(int row, int fromCol, int fromCard, int toCol, int toCard)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::TaskBoard) return;
    const int nCols = static_cast<int>(m_blocks[row].boardColumns.size());
    if (fromCol < 0 || fromCol >= nCols || toCol < 0 || toCol >= nCols) return;
    if (fromCard < 0 || fromCard >= m_blocks[row].boardColumns[fromCol].cards.size()) return;

    QVector<TaskColumn> next = m_blocks[row].boardColumns;
    TaskCard card = std::move(next[fromCol].cards[fromCard]);
    next[fromCol].cards.removeAt(fromCard);

    int destIdx = (toCard < 0) ? static_cast<int>(next[toCol].cards.size())
                               : std::clamp(toCard, 0, static_cast<int>(next[toCol].cards.size()));
    if (fromCol == toCol && fromCard < destIdx) {
        --destIdx;
    }
    destIdx = std::clamp(destIdx, 0, static_cast<int>(next[toCol].cards.size()));
    next[toCol].cards.insert(destIdx, std::move(card));

    m_undoStack.push(new UpdateTaskBoardCommand(this, m_blocks[row].id, m_blocks[row].boardColumns, std::move(next), QStringLiteral("Move Task")));
}

QVariantList BlockDocument::tableData(int row) const
{
    QVariantList out;
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Table) {
        return out;
    }
    for (const QStringList &r : m_blocks[row].tableRows) {
        QVariantList cells;
        for (const QString &c : r) {
            cells.append(c);
        }
        out.append(QVariant::fromValue(cells));
    }
    return out;
}

void BlockDocument::setTableCell(int row, int tableRow, int tableCol, const QString &text)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Table) return;
    if (tableRow < 0 || tableRow >= m_blocks[row].tableRows.size() || tableCol < 0) return;

    QVector<QStringList> next = m_blocks[row].tableRows;
    while (next[tableRow].size() <= tableCol) {
        next[tableRow].append(QString());
    }
    if (next[tableRow][tableCol] == text) return;
    next[tableRow][tableCol] = text;

    m_undoStack.push(new UpdateTableCommand(this, m_blocks[row].id, m_blocks[row].tableRows, std::move(next), QStringLiteral("Edit Table Cell")));
}

void BlockDocument::addTableRow(int row)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Table) return;
    QVector<QStringList> next = m_blocks[row].tableRows;
    const int cols = next.isEmpty() ? 2 : std::max(1, static_cast<int>(next[0].size()));
    QStringList newRow;
    newRow.reserve(cols);
    for (int i = 0; i < cols; ++i) newRow.append(QString());
    next.append(std::move(newRow));

    m_undoStack.push(new UpdateTableCommand(this, m_blocks[row].id, m_blocks[row].tableRows, std::move(next), QStringLiteral("Add Table Row")));
}

void BlockDocument::addTableColumn(int row)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Table) return;
    QVector<QStringList> next = m_blocks[row].tableRows;
    if (next.isEmpty()) {
        next.append({QStringLiteral("Column 1"), QStringLiteral("Column 2")});
    } else {
        for (int r = 0; r < next.size(); ++r) {
            next[r].append(r == 0 ? QStringLiteral("Column %1").arg(next[0].size() + 1) : QString());
        }
    }
    m_undoStack.push(new UpdateTableCommand(this, m_blocks[row].id, m_blocks[row].tableRows, std::move(next), QStringLiteral("Add Table Column")));
}

void BlockDocument::deleteTableRow(int row, int tableRow)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Table) return;
    if (tableRow <= 0 || tableRow >= m_blocks[row].tableRows.size() || m_blocks[row].tableRows.size() <= 2) return;
    QVector<QStringList> next = m_blocks[row].tableRows;
    next.removeAt(tableRow);
    m_undoStack.push(new UpdateTableCommand(this, m_blocks[row].id, m_blocks[row].tableRows, std::move(next), QStringLiteral("Delete Table Row")));
}

void BlockDocument::deleteTableColumn(int row, int tableCol)
{
    if (row < 0 || row >= m_blocks.size() || m_blocks[row].type != BlockType::Table) return;
    if (m_blocks[row].tableRows.isEmpty() || tableCol < 0 || m_blocks[row].tableRows[0].size() <= 1) return;
    QVector<QStringList> next = m_blocks[row].tableRows;
    for (QStringList &r : next) {
        if (tableCol < r.size()) r.removeAt(tableCol);
    }
    m_undoStack.push(new UpdateTableCommand(this, m_blocks[row].id, m_blocks[row].tableRows, std::move(next), QStringLiteral("Delete Table Column")));
}

bool BlockDocument::moveChecklistBlockToTaskBoard(int checklistRow, int boardRow, int colIndex)
{
    if (checklistRow < 0 || checklistRow >= m_blocks.size()
        || boardRow < 0 || boardRow >= m_blocks.size()
        || checklistRow == boardRow) {
        return false;
    }

    const Block &src = m_blocks[checklistRow];
    const Block &board = m_blocks[boardRow];
    if (!src.isTextBlock() || board.type != BlockType::TaskBoard || board.boardColumns.isEmpty()) {
        return false;
    }

    const int targetCol = std::clamp(colIndex, 0, static_cast<int>(board.boardColumns.size()) - 1);
    const QString plainTitle = MarkdownCodec::stripInlineMarkdown(src.markdownText).trimmed();
    if (plainTitle.isEmpty()) {
        return false;
    }

    const QStringList tags = MarkdownCodec::extractInlineTags(src.markdownText);
    QString cleanedTitle = plainTitle;
    for (const QString &t : tags) {
        cleanedTitle.remove(QRegularExpression(
            QStringLiteral(R"((?:^|\s)#%1\b)").arg(QRegularExpression::escape(t)),
            QRegularExpression::CaseInsensitiveOption));
    }
    cleanedTitle = cleanedTitle.simplified();
    if (cleanedTitle.isEmpty()) {
        cleanedTitle = plainTitle;
    }

    TaskCard card;
    card.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    card.title = cleanedTitle;
    card.completed = (src.type == BlockType::Checklist) ? src.checked : false;
    card.tags = tags;

    QVector<TaskColumn> nextCols = board.boardColumns;
    nextCols[targetCol].cards.append(std::move(card));

    m_undoStack.beginMacro(QStringLiteral("Move Block to Task Board"));
    m_undoStack.push(new UpdateTaskBoardCommand(this, board.id, board.boardColumns, std::move(nextCols), QStringLiteral("Add Card from Block")));
    m_undoStack.push(new DeleteBlockCommand(this, checklistRow));
    m_undoStack.endMacro();
    return true;
}

bool BlockDocument::extractTaskCardToCanvas(int boardRow, int colIndex, int cardIndex, int targetInsertRow)
{
    if (boardRow < 0 || boardRow >= m_blocks.size() || m_blocks[boardRow].type != BlockType::TaskBoard) {
        return false;
    }
    const Block &board = m_blocks[boardRow];
    if (colIndex < 0 || colIndex >= board.boardColumns.size()) {
        return false;
    }
    if (cardIndex < 0 || cardIndex >= board.boardColumns[colIndex].cards.size()) {
        return false;
    }

    const TaskCard card = board.boardColumns[colIndex].cards[cardIndex];
    QVector<TaskColumn> nextCols = board.boardColumns;
    nextCols[colIndex].cards.removeAt(cardIndex);

    Block checklist = Block::makeDefault(BlockType::Checklist);
    checklist.checked = card.completed;
    QString md = card.title;
    for (const QString &t : card.tags) {
        if (!t.trimmed().isEmpty()) {
            md += QStringLiteral(" #") + t.trimmed();
        }
    }
    checklist.markdownText = md;

    const int clampedInsert = std::clamp(targetInsertRow, 0, static_cast<int>(m_blocks.size()));

    m_undoStack.beginMacro(QStringLiteral("Move Card to Checklist"));
    m_undoStack.push(new UpdateTaskBoardCommand(this, board.id, board.boardColumns, std::move(nextCols), QStringLiteral("Remove Card")));
    m_undoStack.push(new InsertBlockCommand(this, clampedInsert, std::move(checklist), true));
    m_undoStack.endMacro();
    return true;
}

void BlockDocument::undo()
{
    if (m_undoStack.canUndo()) {
        m_undoStack.undo();
    }
}

void BlockDocument::redo()
{
    if (m_undoStack.canRedo()) {
        m_undoStack.redo();
    }
}

int BlockDocument::findRowByBlockId(uint64_t blockId) const
{
    for (int i = 0; i < m_blocks.size(); ++i) {
        if (m_blocks[i].id == blockId) {
            return i;
        }
    }
    return -1;
}

void BlockDocument::applyBlockTextInternal(int row, const QString &text, bool bumpRevision)
{
    if (row < 0 || row >= m_blocks.size()) {
        return;
    }
    m_blocks[row].markdownText = text;
    if (bumpRevision) {
        ++m_revisions[row];
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx, {MarkdownTextRole, RevisionRole});
    } else {
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx, {MarkdownTextRole});
    }
    recomputeWordCountAndInlineTags();
    markDirty();
}

void BlockDocument::applyTitleInternal(const QString &title)
{
    m_metadata.title = title;
    emit metadataChanged();
    markDirty();
}

void BlockDocument::insertBlockInternal(int row, const Block &block)
{
    row = std::clamp(row, 0, static_cast<int>(m_blocks.size()));
    beginInsertRows(QModelIndex(), row, row);
    m_blocks.insert(row, block);
    m_revisions.insert(row, 1);
    endInsertRows();

    renumberOrderedLists();
    recomputeWordCountAndInlineTags();
    emit countChanged();
    markDirty();
}

Block BlockDocument::removeBlockInternal(int row)
{
    Block removed = m_blocks[row];
    beginRemoveRows(QModelIndex(), row, row);
    m_blocks.removeAt(row);
    m_revisions.removeAt(row);
    endRemoveRows();

    renumberOrderedLists();
    recomputeWordCountAndInlineTags();
    emit countChanged();
    markDirty();
    return removed;
}

void BlockDocument::replaceBlockInternal(int row, const Block &block)
{
    if (row < 0 || row >= m_blocks.size()) {
        return;
    }
    m_blocks[row] = block;
    ++m_revisions[row];
    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx);

    renumberOrderedLists();
    recomputeWordCountAndInlineTags();
    markDirty();
}

void BlockDocument::moveBlockRangeInternal(int fromRow, int count, int targetRow)
{
    if (count <= 0 || fromRow < 0 || fromRow + count > m_blocks.size()) {
        return;
    }
    targetRow = std::clamp(targetRow, 0, static_cast<int>(m_blocks.size()));
    if (targetRow >= fromRow && targetRow <= fromRow + count) {
        return;
    }

    if (!beginMoveRows(QModelIndex(), fromRow, fromRow + count - 1, QModelIndex(), targetRow)) {
        return;
    }

    QVector<Block> movedBlocks;
    QVector<int> movedRevs;
    movedBlocks.reserve(count);
    movedRevs.reserve(count);
    for (int i = 0; i < count; ++i) {
        movedBlocks.append(std::move(m_blocks[fromRow + i]));
        movedRevs.append(m_revisions[fromRow + i]);
    }
    m_blocks.remove(fromRow, count);
    m_revisions.remove(fromRow, count);

    const int insertPos = (targetRow > fromRow) ? (targetRow - count) : targetRow;
    for (int i = 0; i < count; ++i) {
        m_blocks.insert(insertPos + i, std::move(movedBlocks[i]));
        m_revisions.insert(insertPos + i, movedRevs[i]);
    }

    endMoveRows();

    renumberOrderedLists();
    markDirty();
}

void BlockDocument::renumberOrderedLists()
{
    int counters[5] = {0, 0, 0, 0, 0};

    for (int i = 0; i < m_blocks.size(); ++i) {
        Block &b = m_blocks[i];
        if (b.type == BlockType::NumberedList) {
            const int lvl = std::clamp(b.indentLevel, 0, 4);
            ++counters[lvl];
            for (int deeper = lvl + 1; deeper < 5; ++deeper) {
                counters[deeper] = 0;
            }
            if (b.listIndex != counters[lvl]) {
                b.listIndex = counters[lvl];
                const QModelIndex idx = index(i);
                emit dataChanged(idx, idx, {ListIndexRole});
            }
        } else if (!b.isListBlock()) {
            std::fill(std::begin(counters), std::end(counters), 0);
        }
    }
}

void BlockDocument::recomputeWordCountAndInlineTags()
{
    int totalWords = 0;
    QStringList newInlineTags;
    QSet<QString> seenTags;
    static const QRegularExpression wsRe(QStringLiteral(R"(\s+)"));

    for (const Block &b : m_blocks) {
        if (b.type == BlockType::Table) {
            for (const QStringList &r : b.tableRows) {
                for (const QString &cell : r) {
                    if (!cell.trimmed().isEmpty()) {
                        totalWords += cell.trimmed().split(wsRe, Qt::SkipEmptyParts).size();
                    }
                }
            }
            continue;
        }
        if (b.type == BlockType::TaskBoard) {
            for (const TaskColumn &col : b.boardColumns) {
                for (const TaskCard &card : col.cards) {
                    if (!card.title.trimmed().isEmpty()) {
                        totalWords += card.title.trimmed().split(wsRe, Qt::SkipEmptyParts).size();
                    }
                    for (const QString &t : card.tags) {
                        const QString norm = t.toLower();
                        if (!seenTags.contains(norm)) {
                            seenTags.insert(norm);
                            newInlineTags.append(norm);
                        }
                    }
                }
            }
            continue;
        }
        if (!b.isTextBlock() || b.markdownText.isEmpty()) {
            continue;
        }
        const QString plain = (b.type == BlockType::Code)
            ? b.markdownText
            : MarkdownCodec::stripInlineMarkdown(b.markdownText);
        const QString trimmed = plain.trimmed();
        if (!trimmed.isEmpty()) {
            totalWords += trimmed.split(wsRe, Qt::SkipEmptyParts).size();
        }
        if (b.type != BlockType::Code) {
            for (const QString &t : MarkdownCodec::extractInlineTags(b.markdownText)) {
                if (!seenTags.contains(t)) {
                    seenTags.insert(t);
                    newInlineTags.append(t);
                }
            }
        }
    }

    if (totalWords != m_wordCount) {
        m_wordCount = totalWords;
        emit wordCountChanged();
    }
    if (newInlineTags != m_metadata.inlineTags) {
        m_metadata.inlineTags = newInlineTags;
        emit metadataChanged();
    }
}

void BlockDocument::markDirty()
{
    setDirty(true);
    if (m_vault && !m_relPath.isEmpty()) {
        m_saveTimer.start();
    }
}

void BlockDocument::setDirty(bool dirty)
{
    if (m_dirty == dirty) {
        return;
    }
    m_dirty = dirty;
    emit dirtyChanged();
}

} // namespace notes
