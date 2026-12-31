#pragma once

#include "storage/IndexDatabase.h"

#include <QAbstractListModel>
#include <QString>
#include <QVector>

namespace notes {

class VaultManager;

class NoteListModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int smartView READ smartView WRITE setSmartView NOTIFY filterChanged)
    Q_PROPERTY(QString selectedFolder READ selectedFolder WRITE setSelectedFolder NOTIFY filterChanged)
    Q_PROPERTY(QString selectedTag READ selectedTag WRITE setSelectedTag NOTIFY filterChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)
    Q_PROPERTY(int sortOrder READ sortOrder WRITE setSortOrder NOTIFY filterChanged)
    Q_PROPERTY(QString filterTitle READ filterTitle NOTIFY filterChanged)

public:
    enum Roles {
        RelPathRole = Qt::UserRole + 1,
        FolderRole,
        TitleRole,
        ExcerptRole,
        TagsRole,
        PinnedRole,
        UpdatedAtRole,
        UpdatedLabelRole,
        ThumbPathRole
    };

    explicit NoteListModel(VaultManager *vault, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int smartView() const { return static_cast<int>(m_filter.smartView); }
    void setSmartView(int view);

    QString selectedFolder() const { return m_filter.folder; }
    void setSelectedFolder(const QString &folder);

    QString selectedTag() const { return m_filter.tag; }
    void setSelectedTag(const QString &tag);

    QString searchQuery() const { return m_filter.searchQuery; }
    void setSearchQuery(const QString &query);

    int sortOrder() const { return static_cast<int>(m_filter.sortOrder); }
    void setSortOrder(int order);

    QString filterTitle() const;

    Q_INVOKABLE void selectSmartView(int view);
    Q_INVOKABLE void selectFolder(const QString &folder);
    Q_INVOKABLE void selectTag(const QString &tag);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE QString relPathAt(int row) const;
    Q_INVOKABLE QVariantMap noteInfoAt(int row) const;

signals:
    void countChanged();
    void filterChanged();

private:
    static QString formatRelativeDate(const QDateTime &dt);

    VaultManager *m_vault = nullptr;
    NoteFilter m_filter;
    QVector<IndexedNote> m_notes;
};

} // namespace notes
