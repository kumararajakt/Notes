#include "storage/FolderTreeModel.h"

#include "storage/VaultManager.h"

#include <algorithm>
#include <map>
#include <memory>

namespace notes {

namespace {
struct FolderBuildNode {
    QString name;
    QString relPath;
    int directCount = 0;
    int totalCount = 0;
    std::map<QString, std::unique_ptr<FolderBuildNode>> children;
};

int computeTotals(FolderBuildNode &node)
{
    int sum = node.directCount;
    for (auto &[key, childPtr] : node.children) {
        sum += computeTotals(*childPtr);
    }
    node.totalCount = sum;
    return sum;
}

void flattenTree(const FolderBuildNode &node,
                 int depth,
                 const QSet<QString> &collapsed,
                 QVector<FolderTreeModel::Node> &out)
{
    QVector<const FolderBuildNode *> sortedChildren;
    sortedChildren.reserve(static_cast<qsizetype>(node.children.size()));
    for (const auto &[key, childPtr] : node.children) {
        sortedChildren.append(childPtr.get());
    }
    std::sort(sortedChildren.begin(), sortedChildren.end(),
              [](const FolderBuildNode *a, const FolderBuildNode *b) {
                  return a->name.compare(b->name, Qt::CaseInsensitive) < 0;
              });

    for (const FolderBuildNode *child : sortedChildren) {
        const bool hasChildren = !child->children.empty();
        const bool expanded = !collapsed.contains(child->relPath);

        FolderTreeModel::Node row;
        row.name = child->name;
        row.relPath = child->relPath;
        row.depth = depth;
        row.noteCount = child->totalCount;
        row.hasChildren = hasChildren;
        row.expanded = expanded;
        out.append(std::move(row));

        if (hasChildren && expanded) {
            flattenTree(*child, depth + 1, collapsed, out);
        }
    }
}
} // namespace

FolderTreeModel::FolderTreeModel(VaultManager *vault, QObject *parent)
    : QAbstractListModel(parent)
    , m_vault(vault)
{
    if (m_vault) {
        connect(m_vault, &VaultManager::indexUpdated, this, &FolderTreeModel::refresh);
        connect(m_vault, &VaultManager::vaultChanged, this, &FolderTreeModel::refresh);
    }
    refresh();
}

int FolderTreeModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_visibleNodes.size();
}

QVariant FolderTreeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleNodes.size()) {
        return {};
    }

    const Node &n = m_visibleNodes[index.row()];
    switch (role) {
    case NameRole:        return n.name;
    case RelPathRole:     return n.relPath;
    case DepthRole:       return n.depth;
    case NoteCountRole:   return n.noteCount;
    case HasChildrenRole: return n.hasChildren;
    case ExpandedRole:    return n.expanded;
    default:              return {};
    }
}

QHash<int, QByteArray> FolderTreeModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {RelPathRole, "relPath"},
        {DepthRole, "depth"},
        {NoteCountRole, "noteCount"},
        {HasChildrenRole, "hasChildren"},
        {ExpandedRole, "expanded"}
    };
}

void FolderTreeModel::refresh()
{
    beginResetModel();
    m_visibleNodes.clear();

    if (m_vault) {
        const QStringList allFolders = m_vault->listFolders();
        const QMap<QString, int> directCounts = m_vault->index().folderNoteCounts();

        FolderBuildNode root;

        auto ensurePath = [&](const QString &folderPath) -> FolderBuildNode * {
            const QStringList parts = folderPath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
            FolderBuildNode *curr = &root;
            QString accum;
            for (const QString &part : parts) {
                accum = accum.isEmpty() ? part : (accum + QLatin1Char('/') + part);
                auto &childPtr = curr->children[part];
                if (!childPtr) {
                    childPtr = std::make_unique<FolderBuildNode>();
                    childPtr->name = part;
                    childPtr->relPath = accum;
                }
                curr = childPtr.get();
            }
            return curr;
        };

        for (const QString &folder : allFolders) {
            ensurePath(folder);
        }
        for (auto it = directCounts.cbegin(); it != directCounts.cend(); ++it) {
            if (!it.key().isEmpty()) {
                FolderBuildNode *node = ensurePath(it.key());
                node->directCount = it.value();
            }
        }

        computeTotals(root);
        flattenTree(root, 0, m_collapsedPaths, m_visibleNodes);
    }

    endResetModel();
    emit countChanged();
}

void FolderTreeModel::toggleExpanded(const QString &relPath)
{
    if (m_collapsedPaths.contains(relPath)) {
        m_collapsedPaths.remove(relPath);
    } else {
        m_collapsedPaths.insert(relPath);
    }
    refresh();
}

} // namespace notes
