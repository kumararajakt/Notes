#pragma once

#include "core/Block.h"
#include "storage/IndexDatabase.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

namespace notes {

class VaultManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString vaultPath READ vaultPath NOTIFY vaultChanged)
    Q_PROPERTY(QString vaultName READ vaultName NOTIFY vaultChanged)
    Q_PROPERTY(int totalNotes READ totalNotes NOTIFY indexUpdated)
    Q_PROPERTY(int pinnedNotes READ pinnedNotes NOTIFY indexUpdated)
    Q_PROPERTY(int untaggedNotes READ untaggedNotes NOTIFY indexUpdated)

public:
    explicit VaultManager(QObject *parent = nullptr);
    ~VaultManager() override = default;

    static QString defaultVaultPath();
    static bool isIgnoredDirectoryName(const QString &dirName);

    Q_INVOKABLE bool openVault(const QString &path);
    Q_INVOKABLE void rescanVault();

    QString vaultPath() const { return m_vaultPath; }
    QString vaultName() const;
    QString assetsPath() const;
    QString absolutePathForNote(const QString &relPath) const;

    int totalNotes() const { return m_stats.totalNotes; }
    int pinnedNotes() const { return m_stats.pinnedNotes; }
    int untaggedNotes() const { return m_stats.untaggedNotes; }

    IndexDatabase &index() { return m_index; }
    const IndexDatabase &index() const { return m_index; }

    // Folders (excludes hidden dirs like .notes/.git and hidden assets/)
    QStringList listFolders() const;
    Q_INVOKABLE QString createFolder(const QString &parentFolder, const QString &name);
    Q_INVOKABLE bool renameFolder(const QString &relFolderPath, const QString &newName);
    Q_INVOKABLE bool moveFolder(const QString &relFolderPath, const QString &targetParentFolder);
    Q_INVOKABLE bool deleteFolder(const QString &relFolderPath);

    // Notes
    Q_INVOKABLE QString createNote(const QString &folder = QString(), const QString &title = QString());
    Q_INVOKABLE QString importExternalMarkdownFile(const QString &fileUrlOrPath, const QString &targetFolder = QString());
    Q_INVOKABLE QString readRawMarkdown(const QString &relPath) const;
    ParsedNote loadNote(const QString &relPath) const;
    Q_INVOKABLE bool saveRawMarkdown(const QString &relPath, const QString &markdown);
    bool saveNote(const QString &relPath, const NoteMetadata &metadata, const QVector<Block> &blocks);

    Q_INVOKABLE QString moveNote(const QString &relPath, const QString &targetFolder);
    Q_INVOKABLE bool deleteNote(const QString &relPath);
    Q_INVOKABLE bool togglePinNote(const QString &relPath);
    Q_INVOKABLE bool addTagToNote(const QString &relPath, const QString &tag);
    Q_INVOKABLE bool removeTagFromNote(const QString &relPath, const QString &tag);
    Q_INVOKABLE QVariantList searchQuick(const QString &query, int limit = 15) const;

signals:
    void vaultChanged();
    void indexUpdated();
    void noteExternallyModified(const QString &relPath);
    void noteCreated(const QString &relPath);
    void noteDeleted(const QString &relPath);
    void noteMoved(const QString &oldRelPath, const QString &newRelPath);
    void errorOccurred(const QString &message);

private:
    void rebuildWatcher();
    bool indexSingleFile(const QString &relPath);
    QString uniqueNoteRelPath(const QString &folder, const QString &baseTitle) const;
    static QString sanitizeFilename(const QString &name);
    void onWatchedPathChanged(const QString &path);
    void performIncrementalSync();

    QString m_vaultPath;
    IndexDatabase m_index;
    VaultStats m_stats;
    QFileSystemWatcher m_watcher;
    QTimer m_syncDebounce;
    QSet<QString> m_recentlySavedAbsPaths;
    QTimer m_clearSuppressionTimer;
};

} // namespace notes
