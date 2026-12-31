#pragma once

#include <QAbstractListModel>
#include <QSet>
#include <QString>
#include <QVector>

namespace notes {

class VaultManager;

class TagTreeModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        FullTagRole,
        DepthRole,
        NoteCountRole,
        HasChildrenRole,
        ExpandedRole
    };

    struct Node {
        QString name;
        QString fullTag;
        int depth = 0;
        int noteCount = 0;
        bool hasChildren = false;
        bool expanded = true;
    };

    explicit TagTreeModel(VaultManager *vault, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void toggleExpanded(const QString &fullTag);

signals:
    void countChanged();

private:
    VaultManager *m_vault = nullptr;
    QVector<Node> m_visibleNodes;
    QSet<QString> m_collapsedTags;
};

} // namespace notes
