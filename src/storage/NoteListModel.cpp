#include "storage/NoteListModel.h"

#include "storage/VaultManager.h"

#include <QDateTime>
#include <QFileInfo>

namespace notes {

NoteListModel::NoteListModel(VaultManager *vault, QObject *parent)
    : QAbstractListModel(parent)
    , m_vault(vault)
{
    if (m_vault) {
        connect(m_vault, &VaultManager::indexUpdated, this, &NoteListModel::refresh);
        connect(m_vault, &VaultManager::vaultChanged, this, &NoteListModel::refresh);
    }
    refresh();
}

int NoteListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_notes.size();
}

QVariant NoteListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_notes.size()) {
        return {};
    }

    const IndexedNote &n = m_notes[index.row()];
    switch (role) {
    case RelPathRole:      return n.relPath;
    case FolderRole:       return n.folder;
    case TitleRole:        return n.title;
    case ExcerptRole:      return n.excerpt;
    case TagsRole:         return n.tags;
    case PinnedRole:       return n.pinned;
    case UpdatedAtRole:    return n.updatedAt;
    case UpdatedLabelRole: return formatRelativeDate(n.updatedAt);
    case ThumbPathRole:    return n.thumbPath;
    default:               return {};
    }
}

QHash<int, QByteArray> NoteListModel::roleNames() const
{
    return {
        {RelPathRole, "relPath"},
        {FolderRole, "folder"},
        {TitleRole, "title"},
        {ExcerptRole, "excerpt"},
        {TagsRole, "tags"},
        {PinnedRole, "pinned"},
        {UpdatedAtRole, "updatedAt"},
        {UpdatedLabelRole, "updatedLabel"},
        {ThumbPathRole, "thumbPath"}
    };
}

void NoteListModel::setSmartView(int view)
{
    const auto sv = static_cast<SmartView>(view);
    if (m_filter.smartView == sv && m_filter.folder.isEmpty() && m_filter.tag.isEmpty()) {
        return;
    }
    m_filter.smartView = sv;
    m_filter.folder.clear();
    m_filter.tag.clear();
    emit filterChanged();
    refresh();
}

void NoteListModel::setSelectedFolder(const QString &folder)
{
    if (m_filter.folder == folder && m_filter.tag.isEmpty()) {
        return;
    }
    m_filter.folder = folder;
    m_filter.tag.clear();
    emit filterChanged();
    refresh();
}

void NoteListModel::setSelectedTag(const QString &tag)
{
    if (m_filter.tag == tag && m_filter.folder.isEmpty()) {
        return;
    }
    m_filter.tag = tag;
    m_filter.folder.clear();
    emit filterChanged();
    refresh();
}

void NoteListModel::setSearchQuery(const QString &query)
{
    if (m_filter.searchQuery == query) {
        return;
    }
    m_filter.searchQuery = query;
    emit filterChanged();
    refresh();
}

void NoteListModel::setSortOrder(int order)
{
    const auto so = static_cast<NoteSortOrder>(order);
    if (m_filter.sortOrder == so) {
        return;
    }
    m_filter.sortOrder = so;
    emit filterChanged();
    refresh();
}

QString NoteListModel::filterTitle() const
{
    if (!m_filter.folder.isEmpty()) {
        return QFileInfo(m_filter.folder).fileName();
    }
    if (!m_filter.tag.isEmpty()) {
        return QLatin1Char('#') + m_filter.tag;
    }
    switch (m_filter.smartView) {
    case SmartView::All:      return QStringLiteral("All Notes");
    case SmartView::Pinned:   return QStringLiteral("Pinned");
    case SmartView::Recent:   return QStringLiteral("Recent");
    case SmartView::Untagged: return QStringLiteral("Untagged");
    }
    return QStringLiteral("All Notes");
}

void NoteListModel::selectSmartView(int view)
{
    setSmartView(view);
}

void NoteListModel::selectFolder(const QString &folder)
{
    setSelectedFolder(folder);
}

void NoteListModel::selectTag(const QString &tag)
{
    setSelectedTag(tag);
}

void NoteListModel::refresh()
{
    beginResetModel();
    m_notes = m_vault ? m_vault->index().queryNotes(m_filter) : QVector<IndexedNote>{};
    endResetModel();
    emit countChanged();
}

QString NoteListModel::relPathAt(int row) const
{
    if (row < 0 || row >= m_notes.size()) {
        return {};
    }
    return m_notes[row].relPath;
}

QVariantMap NoteListModel::noteInfoAt(int row) const
{
    if (row < 0 || row >= m_notes.size()) {
        return {};
    }
    const IndexedNote &n = m_notes[row];
    return {
        {QStringLiteral("relPath"), n.relPath},
        {QStringLiteral("folder"), n.folder},
        {QStringLiteral("title"), n.title},
        {QStringLiteral("excerpt"), n.excerpt},
        {QStringLiteral("tags"), n.tags},
        {QStringLiteral("pinned"), n.pinned},
        {QStringLiteral("updatedLabel"), formatRelativeDate(n.updatedAt)}
    };
}

QString NoteListModel::formatRelativeDate(const QDateTime &dt)
{
    if (!dt.isValid()) {
        return {};
    }
    const QDateTime local = dt.toLocalTime();
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 secs = local.secsTo(now);

    if (secs < 60) {
        return QStringLiteral("Just now");
    }
    if (secs < 3600) {
        return QStringLiteral("%1m ago").arg(secs / 60);
    }
    if (local.date() == now.date()) {
        return local.toString(QStringLiteral("hh:mm"));
    }
    if (local.date() == now.date().addDays(-1)) {
        return QStringLiteral("Yesterday");
    }
    if (local.date().year() == now.date().year()) {
        return local.toString(QStringLiteral("MMM d"));
    }
    return local.toString(QStringLiteral("MMM d, yyyy"));
}

} // namespace notes
