#pragma once

#include "core/Block.h"

#include <QString>
#include <QUndoCommand>
#include <QVector>

namespace notes {

class BlockDocument;

// Command IDs for QUndoCommand::mergeWith()
enum CommandId {
    CmdUpdateText = 1001,
    CmdUpdateTitle = 1002,
    CmdUpdateImage = 1003
};

class UpdateTextCommand : public QUndoCommand
{
public:
    UpdateTextCommand(BlockDocument *doc,
                      uint64_t blockId,
                      const QString &oldText,
                      const QString &newText,
                      bool fromUserTyping);

    void undo() override;
    void redo() override;
    int id() const override { return CmdUpdateText; }
    bool mergeWith(const QUndoCommand *other) override;

private:
    BlockDocument *m_doc;
    uint64_t m_blockId;
    QString m_oldText;
    QString m_newText;
    bool m_firstRedo = true;
    bool m_fromUserTyping = false;
};

class UpdateTitleCommand : public QUndoCommand
{
public:
    UpdateTitleCommand(BlockDocument *doc, const QString &oldTitle, const QString &newTitle);

    void undo() override;
    void redo() override;
    int id() const override { return CmdUpdateTitle; }
    bool mergeWith(const QUndoCommand *other) override;

private:
    BlockDocument *m_doc;
    QString m_oldTitle;
    QString m_newTitle;
};

class InsertBlockCommand : public QUndoCommand
{
public:
    InsertBlockCommand(BlockDocument *doc, int row, Block block, bool focusOnRedo = true);

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_row;
    Block m_block;
    bool m_focusOnRedo;
};

class DeleteBlockCommand : public QUndoCommand
{
public:
    DeleteBlockCommand(BlockDocument *doc, int row);

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_row;
    Block m_removedBlock;
    bool m_insertedFallback = false;
    Block m_fallbackBlock;
};

class SplitBlockCommand : public QUndoCommand
{
public:
    SplitBlockCommand(BlockDocument *doc,
                      int row,
                      const QString &beforeMarkdown,
                      const QString &afterMarkdown);

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_row;
    QString m_originalMarkdown;
    QString m_beforeMarkdown;
    QString m_afterMarkdown;
    Block m_newBlock;
};

class MergeWithPreviousCommand : public QUndoCommand
{
public:
    MergeWithPreviousCommand(BlockDocument *doc, int row);

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_row;
    Block m_prevBefore;
    Block m_currRemoved;
    int m_joinPlainOffset = 0;
};

class ConvertBlockTypeCommand : public QUndoCommand
{
public:
    ConvertBlockTypeCommand(BlockDocument *doc,
                            int row,
                            BlockType newType,
                            const QString &newMarkdown,
                            bool hasNewMarkdown,
                            bool newChecked = false,
                            const QString &newCodeLang = QString());

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_row;
    Block m_before;
    Block m_after;
};

class ToggleChecklistCommand : public QUndoCommand
{
public:
    ToggleChecklistCommand(BlockDocument *doc, int row);

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_row;
    bool m_oldChecked = false;
};

class ToggleDropCapCommand : public QUndoCommand
{
public:
    ToggleDropCapCommand(BlockDocument *doc, int row);

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_row;
    bool m_oldDropCap = false;
};

class SetIndentCommand : public QUndoCommand
{
public:
    SetIndentCommand(BlockDocument *doc, int row, int newIndent);

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_row;
    int m_oldIndent = 0;
    int m_newIndent = 0;
};

class SetCodeLanguageCommand : public QUndoCommand
{
public:
    SetCodeLanguageCommand(BlockDocument *doc, int row, const QString &language);

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_row;
    QString m_oldLang;
    QString m_newLang;
};

class MoveBlockRangeCommand : public QUndoCommand
{
public:
    MoveBlockRangeCommand(BlockDocument *doc, int fromRow, int count, int targetRow);

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    int m_fromRow;
    int m_count;
    int m_targetRow; // Insertion index in original list coordinates
};

class UpdateImageCommand : public QUndoCommand
{
public:
    UpdateImageCommand(BlockDocument *doc,
                       uint64_t blockId,
                       const QString &newPath,
                       const QString &newCaption,
                       int newWidthPercent,
                       const QString &newAlign,
                       bool mergeableResize = false);

    void undo() override;
    void redo() override;
    int id() const override { return m_mergeableResize ? CmdUpdateImage : -1; }
    bool mergeWith(const QUndoCommand *other) override;

private:
    BlockDocument *m_doc;
    uint64_t m_blockId;
    QString m_oldPath, m_newPath;
    QString m_oldCaption, m_newCaption;
    int m_oldWidth = 100, m_newWidth = 100;
    QString m_oldAlign, m_newAlign;
    bool m_mergeableResize = false;
};

class UpdateTaskBoardCommand : public QUndoCommand
{
public:
    UpdateTaskBoardCommand(BlockDocument *doc,
                           uint64_t blockId,
                           QVector<TaskColumn> oldColumns,
                           QVector<TaskColumn> newColumns,
                           const QString &label = QStringLiteral("Edit Task Board"));

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    uint64_t m_blockId;
    QVector<TaskColumn> m_oldColumns;
    QVector<TaskColumn> m_newColumns;
};

class UpdateTableCommand : public QUndoCommand
{
public:
    UpdateTableCommand(BlockDocument *doc,
                       uint64_t blockId,
                       QVector<QStringList> oldRows,
                       QVector<QStringList> newRows,
                       const QString &label = QStringLiteral("Edit Table"));

    void undo() override;
    void redo() override;

private:
    BlockDocument *m_doc;
    uint64_t m_blockId;
    QVector<QStringList> m_oldRows;
    QVector<QStringList> m_newRows;
};

} // namespace notes
