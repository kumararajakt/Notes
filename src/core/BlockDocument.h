#pragma once

#include "core/Block.h"

#include <QAbstractListModel>
#include <QTimer>
#include <QUndoStack>
#include <QVector>

namespace notes {

class VaultManager;

class BlockDocument : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(QString relPath READ relPath NOTIFY noteLoaded)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY metadataChanged)
    Q_PROPERTY(QString folder READ folder NOTIFY noteLoaded)
    Q_PROPERTY(QStringList tags READ tags NOTIFY metadataChanged)
    Q_PROPERTY(bool pinned READ pinned NOTIFY metadataChanged)
    Q_PROPERTY(bool hasNote READ hasNote NOTIFY noteLoaded)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY undoStateChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY undoStateChanged)
    Q_PROPERTY(int wordCount READ wordCount NOTIFY wordCountChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        BlockIdRole = Qt::UserRole + 1,
        BlockTypeRole,
        MarkdownTextRole,
        IndentLevelRole,
        ListIndexRole,
        CheckedRole,
        DropCapRole,
        CodeLanguageRole,
        ImagePathRole,
        ImageCaptionRole,
        ImageWidthPercentRole,
        ImageAlignRole,
        TaskBoardColumnCountRole,
        TaskBoardSummaryRole,
        RevisionRole
    };

    explicit BlockDocument(VaultManager *vault = nullptr, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Document lifecycle
    Q_INVOKABLE bool loadNote(const QString &relPath);
    Q_INVOKABLE void loadFromMarkdown(const QString &markdown, const QString &fallbackTitle = QString());
    Q_INVOKABLE void clear();
    Q_INVOKABLE bool saveNow();

    Q_INVOKABLE QString toRawMarkdown() const;
    Q_INVOKABLE void applyRawMarkdown(const QString &markdown);

    // Metadata properties
    QString relPath() const { return m_relPath; }
    QString title() const { return m_metadata.title; }
    void setTitle(const QString &newTitle);
    QString folder() const;
    QStringList tags() const { return m_metadata.allTags(); }
    bool pinned() const { return m_metadata.pinned; }
    bool hasNote() const { return !m_relPath.isEmpty() || !m_blocks.isEmpty(); }
    bool dirty() const { return m_dirty; }
    bool canUndo() const { return m_undoStack.canUndo(); }
    bool canRedo() const { return m_undoStack.canRedo(); }
    int wordCount() const { return m_wordCount; }

    Q_INVOKABLE void togglePin();
    Q_INVOKABLE void addTag(const QString &tag);
    Q_INVOKABLE void removeTag(const QString &tag);

    // Block mutations (all undoable via QUndoStack)
    Q_INVOKABLE void updateBlockText(int row, const QString &markdownText, bool fromUserTyping = true);
    Q_INVOKABLE int insertBlockAfter(int row, const QString &typeStr = QStringLiteral("paragraph"),
                                     const QString &markdownText = QString());
    Q_INVOKABLE int appendBlock(const QString &typeStr = QStringLiteral("paragraph"),
                                const QString &markdownText = QString());
    Q_INVOKABLE void deleteBlock(int row);
    Q_INVOKABLE void duplicateBlock(int row);
    Q_INVOKABLE void splitBlock(int row, const QString &beforeMarkdown, const QString &afterMarkdown);
    Q_INVOKABLE void handleBackspaceAtStart(int row);
    Q_INVOKABLE void convertBlockType(int row, const QString &typeStr,
                                      const QString &replacementMarkdown = QString(),
                                      bool replaceMarkdown = false,
                                      bool checked = false,
                                      const QString &codeLanguage = QString());
    Q_INVOKABLE void toggleChecklist(int row);
    Q_INVOKABLE void toggleDropCap(int row);
    Q_INVOKABLE void indentBlock(int row);
    Q_INVOKABLE void outdentBlock(int row);
    Q_INVOKABLE void setCodeLanguage(int row, const QString &language);
    Q_INVOKABLE void moveBlock(int fromRow, int toRow);
    Q_INVOKABLE void moveBlockRange(int fromRow, int count, int targetRow);

    // Image block mutations
    Q_INVOKABLE int insertImageAfter(int row, const QString &imagePath, const QString &caption = QString());
    Q_INVOKABLE void replaceImage(int row, const QString &imagePath);
    Q_INVOKABLE void updateImageProperties(int row, const QString &caption, int widthPercent,
                                           const QString &align, bool mergeableResize = false);

    // Task Board mutations (all undoable)
    Q_INVOKABLE QVariantList taskBoardData(int row) const;
    Q_INVOKABLE void addTaskColumn(int row, const QString &title);
    Q_INVOKABLE void renameTaskColumn(int row, int colIndex, const QString &newTitle);
    Q_INVOKABLE void deleteTaskColumn(int row, int colIndex);
    Q_INVOKABLE void moveTaskColumn(int row, int fromCol, int toCol);
    Q_INVOKABLE void addTaskCard(int row, int colIndex, const QString &title,
                                 const QString &priority = QString(),
                                 const QStringList &tags = QStringList(),
                                 const QString &dueDate = QString());
    Q_INVOKABLE void updateTaskCard(int row, int colIndex, int cardIndex, const QString &title,
                                    const QString &priority, const QStringList &tags,
                                    const QString &dueDate);
    Q_INVOKABLE void toggleTaskCard(int row, int colIndex, int cardIndex);
    Q_INVOKABLE void deleteTaskCard(int row, int colIndex, int cardIndex);
    Q_INVOKABLE void moveTaskCard(int row, int fromCol, int fromCard, int toCol, int toCard);

    // Table block mutations (all undoable)
    Q_INVOKABLE QVariantList tableData(int row) const;
    Q_INVOKABLE void setTableCell(int row, int tableRow, int tableCol, const QString &text);
    Q_INVOKABLE void addTableRow(int row);
    Q_INVOKABLE void addTableColumn(int row);
    Q_INVOKABLE void deleteTableRow(int row, int tableRow);
    Q_INVOKABLE void deleteTableColumn(int row, int tableCol);

    // Cross-widget drag-and-drop conversions (atomic undoable macros)
    Q_INVOKABLE bool moveChecklistBlockToTaskBoard(int checklistRow, int boardRow, int colIndex = 0);
    Q_INVOKABLE bool extractTaskCardToCanvas(int boardRow, int colIndex, int cardIndex, int targetInsertRow);

    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

    // Direct read helpers for C++ / tests
    const Block &blockAt(int row) const { return m_blocks[row]; }
    const QVector<Block> &blocks() const { return m_blocks; }
    const NoteMetadata &metadata() const { return m_metadata; }
    int findRowByBlockId(uint64_t blockId) const;

signals:
    void noteLoaded();
    void metadataChanged();
    void dirtyChanged();
    void undoStateChanged();
    void wordCountChanged();
    void countChanged();
    void saved(const QString &relPath);
    void focusBlockRequested(int row, int cursorPos);

private:
    friend class UpdateTextCommand;
    friend class UpdateTitleCommand;
    friend class InsertBlockCommand;
    friend class DeleteBlockCommand;
    friend class SplitBlockCommand;
    friend class MergeWithPreviousCommand;
    friend class ConvertBlockTypeCommand;
    friend class ToggleChecklistCommand;
    friend class ToggleDropCapCommand;
    friend class SetIndentCommand;
    friend class SetCodeLanguageCommand;
    friend class MoveBlockRangeCommand;
    friend class UpdateImageCommand;
    friend class UpdateTaskBoardCommand;
    friend class UpdateTableCommand;

    // Low-level internal operations called only by QUndoCommand subclasses
    void applyBlockTextInternal(int row, const QString &text, bool bumpRevision);
    void applyTitleInternal(const QString &title);
    void insertBlockInternal(int row, const Block &block);
    Block removeBlockInternal(int row);
    void replaceBlockInternal(int row, const Block &block);
    void moveBlockRangeInternal(int fromRow, int count, int targetRow);

    void renumberOrderedLists();
    void recomputeWordCountAndInlineTags();
    void markDirty();
    void setDirty(bool dirty);

    VaultManager *m_vault = nullptr;
    QString m_relPath;
    NoteMetadata m_metadata;
    QVector<Block> m_blocks;
    QVector<int> m_revisions;
    QUndoStack m_undoStack;
    QTimer m_saveTimer;
    bool m_dirty = false;
    int m_wordCount = 0;
};

} // namespace notes
