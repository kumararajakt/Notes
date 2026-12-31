#pragma once

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVariantList>

namespace notes {

class BlockDocument;

class TaskBoardModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(notes::BlockDocument *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(int blockIndex READ blockIndex WRITE setBlockIndex NOTIFY blockIndexChanged)
    Q_PROPERTY(QVariantList columns READ columns NOTIFY columnsChanged)

public:
    explicit TaskBoardModel(QObject *parent = nullptr);

    BlockDocument *document() const { return m_doc; }
    void setDocument(BlockDocument *doc);

    int blockIndex() const { return m_blockIndex; }
    void setBlockIndex(int index);

    QVariantList columns() const { return m_columns; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void addColumn(const QString &title);
    Q_INVOKABLE void renameColumn(int colIndex, const QString &newTitle);
    Q_INVOKABLE void deleteColumn(int colIndex);
    Q_INVOKABLE void moveColumn(int fromCol, int toCol);
    Q_INVOKABLE void addCard(int colIndex, const QString &title,
                             const QString &priority = QString(),
                             const QStringList &tags = QStringList(),
                             const QString &dueDate = QString());
    Q_INVOKABLE void updateCard(int colIndex, int cardIndex, const QString &title,
                                const QString &priority, const QStringList &tags,
                                const QString &dueDate);
    Q_INVOKABLE void toggleCard(int colIndex, int cardIndex);
    Q_INVOKABLE void deleteCard(int colIndex, int cardIndex);
    Q_INVOKABLE void moveCard(int fromCol, int fromCard, int toCol, int toCard);

signals:
    void documentChanged();
    void blockIndexChanged();
    void columnsChanged();

private:
    QPointer<BlockDocument> m_doc;
    int m_blockIndex = -1;
    QVariantList m_columns;
};

} // namespace notes
