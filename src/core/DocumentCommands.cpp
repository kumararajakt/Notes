#include "core/DocumentCommands.h"

#include "core/BlockDocument.h"
#include "core/MarkdownCodec.h"

#include <algorithm>

namespace notes {

// --- UpdateTextCommand ---

UpdateTextCommand::UpdateTextCommand(BlockDocument *doc,
                                     uint64_t blockId,
                                     const QString &oldText,
                                     const QString &newText,
                                     bool fromUserTyping)
    : QUndoCommand(QStringLiteral("Edit Text"))
    , m_doc(doc)
    , m_blockId(blockId)
    , m_oldText(oldText)
    , m_newText(newText)
    , m_fromUserTyping(fromUserTyping)
{
}

void UpdateTextCommand::undo()
{
    const int row = m_doc->findRowByBlockId(m_blockId);
    if (row >= 0) {
        m_doc->applyBlockTextInternal(row, m_oldText, true);
        emit m_doc->focusBlockRequested(row, -1);
    }
}

void UpdateTextCommand::redo()
{
    const int row = m_doc->findRowByBlockId(m_blockId);
    if (row >= 0) {
        // On initial user typing, the QTextDocument already has the text — avoid re-hydrating and jumping cursor.
        const bool bumpRevision = !(m_firstRedo && m_fromUserTyping);
        m_doc->applyBlockTextInternal(row, m_newText, bumpRevision);
        if (!m_firstRedo) {
            emit m_doc->focusBlockRequested(row, -1);
        }
    }
    m_firstRedo = false;
}

bool UpdateTextCommand::mergeWith(const QUndoCommand *other)
{
    if (!m_fromUserTyping || other->id() != id()) {
        return false;
    }
    const auto *rhs = static_cast<const UpdateTextCommand *>(other);
    if (!rhs->m_fromUserTyping || rhs->m_blockId != m_blockId) {
        return false;
    }
    // Start a fresh undo step after sentence-ending punctuation or large edits
    const qsizetype delta = std::abs(rhs->m_newText.size() - m_newText.size());
    if (delta > 16) {
        return false;
    }
    if (!rhs->m_newText.isEmpty() && rhs->m_newText.endsWith(QLatin1Char('\n'))) {
        return false;
    }
    m_newText = rhs->m_newText;
    return true;
}

// --- UpdateTitleCommand ---

UpdateTitleCommand::UpdateTitleCommand(BlockDocument *doc, const QString &oldTitle, const QString &newTitle)
    : QUndoCommand(QStringLiteral("Edit Title"))
    , m_doc(doc)
    , m_oldTitle(oldTitle)
    , m_newTitle(newTitle)
{
}

void UpdateTitleCommand::undo()
{
    m_doc->applyTitleInternal(m_oldTitle);
}

void UpdateTitleCommand::redo()
{
    m_doc->applyTitleInternal(m_newTitle);
}

bool UpdateTitleCommand::mergeWith(const QUndoCommand *other)
{
    if (other->id() != id()) {
        return false;
    }
    const auto *rhs = static_cast<const UpdateTitleCommand *>(other);
    m_newTitle = rhs->m_newTitle;
    return true;
}

// --- InsertBlockCommand ---

InsertBlockCommand::InsertBlockCommand(BlockDocument *doc, int row, Block block, bool focusOnRedo)
    : QUndoCommand(QStringLiteral("Insert Block"))
    , m_doc(doc)
    , m_row(row)
    , m_block(std::move(block))
    , m_focusOnRedo(focusOnRedo)
{
}

void InsertBlockCommand::undo()
{
    m_doc->removeBlockInternal(m_row);
    const int target = std::clamp(m_row - 1, 0, std::max(0, m_doc->rowCount() - 1));
    emit m_doc->focusBlockRequested(target, -1);
}

void InsertBlockCommand::redo()
{
    m_doc->insertBlockInternal(m_row, m_block);
    if (m_focusOnRedo) {
        emit m_doc->focusBlockRequested(m_row, 0);
    }
}

// --- DeleteBlockCommand ---

DeleteBlockCommand::DeleteBlockCommand(BlockDocument *doc, int row)
    : QUndoCommand(QStringLiteral("Delete Block"))
    , m_doc(doc)
    , m_row(row)
    , m_removedBlock(doc->blockAt(row))
    , m_fallbackBlock(Block::makeDefault(BlockType::Paragraph))
{
}

void DeleteBlockCommand::undo()
{
    if (m_insertedFallback) {
        m_doc->removeBlockInternal(0);
    }
    m_doc->insertBlockInternal(m_row, m_removedBlock);
    emit m_doc->focusBlockRequested(m_row, 0);
}

void DeleteBlockCommand::redo()
{
    m_doc->removeBlockInternal(m_row);
    m_insertedFallback = (m_doc->rowCount() == 0);
    if (m_insertedFallback) {
        m_doc->insertBlockInternal(0, m_fallbackBlock);
    }
    const int target = std::clamp(m_row - 1, 0, m_doc->rowCount() - 1);
    emit m_doc->focusBlockRequested(target, -1);
}

// --- SplitBlockCommand ---

SplitBlockCommand::SplitBlockCommand(BlockDocument *doc,
                                     int row,
                                     const QString &beforeMarkdown,
                                     const QString &afterMarkdown)
    : QUndoCommand(QStringLiteral("Split Block"))
    , m_doc(doc)
    , m_row(row)
    , m_originalMarkdown(doc->blockAt(row).markdownText)
    , m_beforeMarkdown(beforeMarkdown)
    , m_afterMarkdown(afterMarkdown)
{
    const Block &src = doc->blockAt(row);
    // Continuing a list creates the same list type; splitting headings/quotes creates a Paragraph below
    BlockType nextType = BlockType::Paragraph;
    int nextIndent = 0;
    if (src.isListBlock()) {
        nextType = src.type;
        nextIndent = src.indentLevel;
    }
    m_newBlock = Block::makeDefault(nextType);
    m_newBlock.indentLevel = nextIndent;
    m_newBlock.markdownText = afterMarkdown;
}

void SplitBlockCommand::undo()
{
    m_doc->removeBlockInternal(m_row + 1);
    m_doc->applyBlockTextInternal(m_row, m_originalMarkdown, true);
    emit m_doc->focusBlockRequested(m_row, MarkdownCodec::stripInlineMarkdown(m_beforeMarkdown).size());
}

void SplitBlockCommand::redo()
{
    m_doc->applyBlockTextInternal(m_row, m_beforeMarkdown, true);
    m_doc->insertBlockInternal(m_row + 1, m_newBlock);
    emit m_doc->focusBlockRequested(m_row + 1, 0);
}

// --- MergeWithPreviousCommand ---

MergeWithPreviousCommand::MergeWithPreviousCommand(BlockDocument *doc, int row)
    : QUndoCommand(QStringLiteral("Merge Blocks"))
    , m_doc(doc)
    , m_row(row)
    , m_prevBefore(doc->blockAt(row - 1))
    , m_currRemoved(doc->blockAt(row))
    , m_joinPlainOffset(MarkdownCodec::stripInlineMarkdown(m_prevBefore.markdownText).size())
{
}

void MergeWithPreviousCommand::undo()
{
    m_doc->replaceBlockInternal(m_row - 1, m_prevBefore);
    m_doc->insertBlockInternal(m_row, m_currRemoved);
    emit m_doc->focusBlockRequested(m_row, 0);
}

void MergeWithPreviousCommand::redo()
{
    Block merged = m_prevBefore;
    merged.markdownText = m_prevBefore.markdownText + m_currRemoved.markdownText;
    m_doc->removeBlockInternal(m_row);
    m_doc->replaceBlockInternal(m_row - 1, merged);
    emit m_doc->focusBlockRequested(m_row - 1, m_joinPlainOffset);
}

// --- ConvertBlockTypeCommand ---

ConvertBlockTypeCommand::ConvertBlockTypeCommand(BlockDocument *doc,
                                                 int row,
                                                 BlockType newType,
                                                 const QString &newMarkdown,
                                                 bool hasNewMarkdown,
                                                 bool newChecked,
                                                 const QString &newCodeLang)
    : QUndoCommand(QStringLiteral("Convert Block"))
    , m_doc(doc)
    , m_row(row)
    , m_before(doc->blockAt(row))
    , m_after(doc->blockAt(row))
{
    m_after.type = newType;
    if (hasNewMarkdown) {
        m_after.markdownText = newMarkdown;
    }
    if (newType != BlockType::Paragraph) {
        m_after.dropCap = false;
    }
    if (!m_after.isListBlock()) {
        m_after.indentLevel = 0;
        m_after.listIndex = 1;
    }
    m_after.checked = (newType == BlockType::Checklist) ? newChecked : false;
    if (newType == BlockType::Code) {
        m_after.codeLanguage = newCodeLang;
    } else if (newType == BlockType::TaskBoard && m_after.boardColumns.isEmpty()) {
        m_after.boardColumns = Block::makeDefault(BlockType::TaskBoard).boardColumns;
    } else if (newType == BlockType::Table && m_after.tableRows.isEmpty()) {
        m_after.tableRows = Block::makeDefault(BlockType::Table).tableRows;
    }
}

void ConvertBlockTypeCommand::undo()
{
    m_doc->replaceBlockInternal(m_row, m_before);
    emit m_doc->focusBlockRequested(m_row, -1);
}

void ConvertBlockTypeCommand::redo()
{
    m_doc->replaceBlockInternal(m_row, m_after);
    emit m_doc->focusBlockRequested(m_row, 0);
}

// --- ToggleChecklistCommand ---

ToggleChecklistCommand::ToggleChecklistCommand(BlockDocument *doc, int row)
    : QUndoCommand(QStringLiteral("Toggle Checklist"))
    , m_doc(doc)
    , m_row(row)
    , m_oldChecked(doc->blockAt(row).checked)
{
}

void ToggleChecklistCommand::undo()
{
    Block b = m_doc->blockAt(m_row);
    b.checked = m_oldChecked;
    m_doc->replaceBlockInternal(m_row, b);
}

void ToggleChecklistCommand::redo()
{
    Block b = m_doc->blockAt(m_row);
    b.checked = !m_oldChecked;
    m_doc->replaceBlockInternal(m_row, b);
}

// --- ToggleDropCapCommand ---

ToggleDropCapCommand::ToggleDropCapCommand(BlockDocument *doc, int row)
    : QUndoCommand(QStringLiteral("Toggle Drop Cap"))
    , m_doc(doc)
    , m_row(row)
    , m_oldDropCap(doc->blockAt(row).dropCap)
{
}

void ToggleDropCapCommand::undo()
{
    Block b = m_doc->blockAt(m_row);
    b.dropCap = m_oldDropCap;
    m_doc->replaceBlockInternal(m_row, b);
}

void ToggleDropCapCommand::redo()
{
    Block b = m_doc->blockAt(m_row);
    b.type = BlockType::Paragraph;
    b.dropCap = !m_oldDropCap;
    m_doc->replaceBlockInternal(m_row, b);
}

// --- SetIndentCommand ---

SetIndentCommand::SetIndentCommand(BlockDocument *doc, int row, int newIndent)
    : QUndoCommand(QStringLiteral("Indent Block"))
    , m_doc(doc)
    , m_row(row)
    , m_oldIndent(doc->blockAt(row).indentLevel)
    , m_newIndent(std::clamp(newIndent, 0, 4))
{
}

void SetIndentCommand::undo()
{
    Block b = m_doc->blockAt(m_row);
    b.indentLevel = m_oldIndent;
    m_doc->replaceBlockInternal(m_row, b);
}

void SetIndentCommand::redo()
{
    Block b = m_doc->blockAt(m_row);
    b.indentLevel = m_newIndent;
    m_doc->replaceBlockInternal(m_row, b);
}

// --- SetCodeLanguageCommand ---

SetCodeLanguageCommand::SetCodeLanguageCommand(BlockDocument *doc, int row, const QString &language)
    : QUndoCommand(QStringLiteral("Change Code Language"))
    , m_doc(doc)
    , m_row(row)
    , m_oldLang(doc->blockAt(row).codeLanguage)
    , m_newLang(language.trimmed())
{
}

void SetCodeLanguageCommand::undo()
{
    Block b = m_doc->blockAt(m_row);
    b.codeLanguage = m_oldLang;
    m_doc->replaceBlockInternal(m_row, b);
}

void SetCodeLanguageCommand::redo()
{
    Block b = m_doc->blockAt(m_row);
    b.codeLanguage = m_newLang;
    m_doc->replaceBlockInternal(m_row, b);
}

// --- MoveBlockRangeCommand ---

MoveBlockRangeCommand::MoveBlockRangeCommand(BlockDocument *doc, int fromRow, int count, int targetRow)
    : QUndoCommand(QStringLiteral("Reorder Blocks"))
    , m_doc(doc)
    , m_fromRow(fromRow)
    , m_count(count)
    , m_targetRow(targetRow)
{
}

void MoveBlockRangeCommand::undo()
{
    // Compute where the moved range landed so we can move it back cleanly
    const int landedAt = (m_targetRow > m_fromRow) ? (m_targetRow - m_count) : m_targetRow;
    const int restoreTarget = (m_targetRow > m_fromRow) ? m_fromRow : (m_fromRow + m_count);
    m_doc->moveBlockRangeInternal(landedAt, m_count, restoreTarget);
}

void MoveBlockRangeCommand::redo()
{
    m_doc->moveBlockRangeInternal(m_fromRow, m_count, m_targetRow);
}

// --- UpdateImageCommand ---

UpdateImageCommand::UpdateImageCommand(BlockDocument *doc,
                                       uint64_t blockId,
                                       const QString &newPath,
                                       const QString &newCaption,
                                       int newWidthPercent,
                                       const QString &newAlign,
                                       bool mergeableResize)
    : QUndoCommand(QStringLiteral("Update Image"))
    , m_doc(doc)
    , m_blockId(blockId)
    , m_newPath(newPath)
    , m_newCaption(newCaption)
    , m_newWidth(std::clamp(newWidthPercent, 20, 100))
    , m_newAlign(newAlign)
    , m_mergeableResize(mergeableResize)
{
    const int row = m_doc->findRowByBlockId(m_blockId);
    if (row >= 0) {
        const Block &b = m_doc->blockAt(row);
        m_oldPath = b.imagePath;
        m_oldCaption = b.imageCaption;
        m_oldWidth = b.imageWidthPercent;
        m_oldAlign = b.imageAlign;
    }
}

void UpdateImageCommand::undo()
{
    const int row = m_doc->findRowByBlockId(m_blockId);
    if (row >= 0) {
        Block b = m_doc->blockAt(row);
        b.imagePath = m_oldPath;
        b.imageCaption = m_oldCaption;
        b.imageWidthPercent = m_oldWidth;
        b.imageAlign = m_oldAlign;
        m_doc->replaceBlockInternal(row, b);
    }
}

void UpdateImageCommand::redo()
{
    const int row = m_doc->findRowByBlockId(m_blockId);
    if (row >= 0) {
        Block b = m_doc->blockAt(row);
        b.imagePath = m_newPath;
        b.imageCaption = m_newCaption;
        b.imageWidthPercent = m_newWidth;
        b.imageAlign = m_newAlign;
        m_doc->replaceBlockInternal(row, b);
    }
}

bool UpdateImageCommand::mergeWith(const QUndoCommand *other)
{
    if (!m_mergeableResize || other->id() != CmdUpdateImage) {
        return false;
    }
    const auto *rhs = static_cast<const UpdateImageCommand *>(other);
    if (rhs->m_blockId != m_blockId) {
        return false;
    }
    m_newWidth = rhs->m_newWidth;
    m_newAlign = rhs->m_newAlign;
    return true;
}

// --- UpdateTaskBoardCommand ---

UpdateTaskBoardCommand::UpdateTaskBoardCommand(BlockDocument *doc,
                                               uint64_t blockId,
                                               QVector<TaskColumn> oldColumns,
                                               QVector<TaskColumn> newColumns,
                                               const QString &label)
    : QUndoCommand(label)
    , m_doc(doc)
    , m_blockId(blockId)
    , m_oldColumns(std::move(oldColumns))
    , m_newColumns(std::move(newColumns))
{
}

void UpdateTaskBoardCommand::undo()
{
    const int row = m_doc->findRowByBlockId(m_blockId);
    if (row >= 0) {
        Block b = m_doc->blockAt(row);
        b.boardColumns = m_oldColumns;
        m_doc->replaceBlockInternal(row, b);
    }
}

void UpdateTaskBoardCommand::redo()
{
    const int row = m_doc->findRowByBlockId(m_blockId);
    if (row >= 0) {
        Block b = m_doc->blockAt(row);
        b.boardColumns = m_newColumns;
        m_doc->replaceBlockInternal(row, b);
    }
}

// --- UpdateTableCommand ---

UpdateTableCommand::UpdateTableCommand(BlockDocument *doc,
                                       uint64_t blockId,
                                       QVector<QStringList> oldRows,
                                       QVector<QStringList> newRows,
                                       const QString &label)
    : QUndoCommand(label)
    , m_doc(doc)
    , m_blockId(blockId)
    , m_oldRows(std::move(oldRows))
    , m_newRows(std::move(newRows))
{
}

void UpdateTableCommand::undo()
{
    const int row = m_doc->findRowByBlockId(m_blockId);
    if (row >= 0) {
        Block b = m_doc->blockAt(row);
        b.tableRows = m_oldRows;
        m_doc->replaceBlockInternal(row, b);
    }
}

void UpdateTableCommand::redo()
{
    const int row = m_doc->findRowByBlockId(m_blockId);
    if (row >= 0) {
        Block b = m_doc->blockAt(row);
        b.tableRows = m_newRows;
        m_doc->replaceBlockInternal(row, b);
    }
}

} // namespace notes
