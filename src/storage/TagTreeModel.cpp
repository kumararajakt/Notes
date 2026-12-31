#include "storage/TagTreeModel.h"

#include "storage/VaultManager.h"

#include <QMap>
#include <algorithm>
#include <map>
#include <memory>

namespace notes {

namespace {
struct TagBuildNode {
    QString name;
    QString fullTag;
    int directCount = 0;
    int totalCount = 0;
    std::map<QString, std::unique_ptr<TagBuildNode>> children;
};

int computeTotals(TagBuildNode &node)
{
    int sum = node.directCount;
    for (auto &[key, childPtr] : node.children) {
        sum += computeTotals(*childPtr);
    }
    node.totalCount = sum;
    return sum;
}

void flattenTags(const TagBuildNode &node,
                 int depth,
                 const QSet<QString> &collapsed,
                 QVector<TagTreeModel::Node> &out)
{
    QVector<const TagBuildNode *> sortedChildren;
    sortedChildren.reserve(static_cast<qsizetype>(node.children.size()));
    for (const auto &[key, childPtr] : node.children) {
        sortedChildren.append(childPtr.get());
    }
    std::sort(sortedChildren.begin(), sortedChildren.end(),
              [](const TagBuildNode *a, const TagBuildNode *b) {
                  return a->name.compare(b->name, Qt::CaseInsensitive) < 0;
              });

    for (const TagBuildNode *child : sortedChildren) {
        const bool hasChildren = !child->children.empty();
        const bool expanded = !collapsed.contains(child->fullTag);

        TagTreeModel::Node row;
        row.name = child->name;
        row.fullTag = child->fullTag;
        row.depth = depth;
        row.noteCount = child->totalCount;
        row.hasChildren = hasChildren;
        row.expanded = expanded;
        out.append(std::move(row));

        if (hasChildren && expanded) {
            flattenTags(*child, depth + 1, collapsed, out);
        }
    }
}
} // namespace

TagTreeModel::TagTreeModel(VaultManager *vault, QObject *parent)
    : QAbstractListModel(parent)
    , m_vault(vault)
{
    if (m_vault) {
        connect(m_vault, &VaultManager::indexUpdated, this, &TagTreeModel::refresh);
        connect(m_vault, &VaultManager::vaultChanged, this, &TagTreeModel::refresh);
    }
    refresh();
}

int TagTreeModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_visibleNodes.size();
}

QVariant TagTreeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleNodes.size()) {
        return {};
    }

    const Node &n = m_visibleNodes[index.row()];
    switch (role) {
    case NameRole:        return n.name;
    case FullTagRole:     return n.fullTag;
    case DepthRole:       return n.depth;
    case NoteCountRole:   return n.noteCount;
    case HasChildrenRole: return n.hasChildren;
    case ExpandedRole:    return n.expanded;
    default:              return {};
    }
}

QHash<int, QByteArray> TagTreeModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {FullTagRole, "fullTag"},
        {DepthRole, "depth"},
        {NoteCountRole, "noteCount"},
        {HasChildrenRole, "hasChildren"},
        {ExpandedRole, "expanded"}
    };
}

void TagTreeModel::refresh()
{
    beginResetModel();
    m_visibleNodes.clear();

    if (m_vault) {
        const QMap<QString, int> rawCounts = m_vault->index().tagNoteCounts();
        TagBuildNode root;

        for (auto it = rawCounts.cbegin(); it != rawCounts.cend(); ++it) {
            const QStringList parts = it.key().split(QLatin1Char('/'), Qt::SkipEmptyParts);
            TagBuildNode *curr = &root;
            QString accum;
            for (const QString &part : parts) {
                accum = accum.isEmpty() ? part : (accum + QLatin1Char('/') + part);
                auto &childPtr = curr->children[part];
                if (!childPtr) {
                    childPtr = std::make_unique<TagBuildNode>();
                    childPtr->name = part;
                    childPtr->fullTag = accum;
                }
                curr = childPtr.get();
            }
            if (curr != &root) {
                curr->directCount = it.value();
            }
        }

        computeTotals(root);
        flattenTags(root, 0, m_collapsedTags, m_visibleNodes);
    }

    endResetModel();
    emit countChanged();
}

void TagTreeModel::toggleExpanded(const QString &fullTag)
{
    if (m_collapsedTags.contains(fullTag)) {
        m_collapsedTags.remove(fullTag);
    } else {
        m_collapsedTags.insert(fullTag);
    }
    refresh();
}

} // namespace notes
