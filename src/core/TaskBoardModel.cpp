#include "core/TaskBoardModel.h"

#include "core/BlockDocument.h"

namespace notes {

TaskBoardModel::TaskBoardModel(QObject *parent)
    : QObject(parent)
{
}

void TaskBoardModel::setDocument(BlockDocument *doc)
{
    if (m_doc == doc) return;

    if (m_doc) {
        disconnect(m_doc, nullptr, this, nullptr);
    }

    m_doc = doc;
    if (m_doc) {
        connect(m_doc, &QAbstractItemModel::dataChanged, this, &TaskBoardModel::refresh);
        connect(m_doc, &QAbstractItemModel::modelReset, this, &TaskBoardModel::refresh);
        connect(m_doc, &QAbstractItemModel::rowsInserted, this, &TaskBoardModel::refresh);
        connect(m_doc, &QAbstractItemModel::rowsRemoved, this, &TaskBoardModel::refresh);
        connect(m_doc, &QAbstractItemModel::rowsMoved, this, &TaskBoardModel::refresh);
    }

    emit documentChanged();
    refresh();
}

void TaskBoardModel::setBlockIndex(int index)
{
    if (m_blockIndex == index) return;
    m_blockIndex = index;
    emit blockIndexChanged();
    refresh();
}

void TaskBoardModel::refresh()
{
    const QVariantList next = (m_doc && m_blockIndex >= 0) ? m_doc->taskBoardData(m_blockIndex) : QVariantList{};
    if (next != m_columns) {
        m_columns = next;
        emit columnsChanged();
    }
}

void TaskBoardModel::addColumn(const QString &title)
{
    if (m_doc && m_blockIndex >= 0) m_doc->addTaskColumn(m_blockIndex, title);
}

void TaskBoardModel::renameColumn(int colIndex, const QString &newTitle)
{
    if (m_doc && m_blockIndex >= 0) m_doc->renameTaskColumn(m_blockIndex, colIndex, newTitle);
}

void TaskBoardModel::deleteColumn(int colIndex)
{
    if (m_doc && m_blockIndex >= 0) m_doc->deleteTaskColumn(m_blockIndex, colIndex);
}

void TaskBoardModel::moveColumn(int fromCol, int toCol)
{
    if (m_doc && m_blockIndex >= 0) m_doc->moveTaskColumn(m_blockIndex, fromCol, toCol);
}

void TaskBoardModel::addCard(int colIndex,
                             const QString &title,
                             const QString &priority,
                             const QStringList &tags,
                             const QString &dueDate)
{
    if (m_doc && m_blockIndex >= 0) {
        m_doc->addTaskCard(m_blockIndex, colIndex, title, priority, tags, dueDate);
    }
}

void TaskBoardModel::updateCard(int colIndex,
                                int cardIndex,
                                const QString &title,
                                const QString &priority,
                                const QStringList &tags,
                                const QString &dueDate)
{
    if (m_doc && m_blockIndex >= 0) {
        m_doc->updateTaskCard(m_blockIndex, colIndex, cardIndex, title, priority, tags, dueDate);
    }
}

void TaskBoardModel::toggleCard(int colIndex, int cardIndex)
{
    if (m_doc && m_blockIndex >= 0) m_doc->toggleTaskCard(m_blockIndex, colIndex, cardIndex);
}

void TaskBoardModel::deleteCard(int colIndex, int cardIndex)
{
    if (m_doc && m_blockIndex >= 0) m_doc->deleteTaskCard(m_blockIndex, colIndex, cardIndex);
}

void TaskBoardModel::moveCard(int fromCol, int fromCard, int toCol, int toCard)
{
    if (m_doc && m_blockIndex >= 0) m_doc->moveTaskCard(m_blockIndex, fromCol, fromCard, toCol, toCard);
}

} // namespace notes
