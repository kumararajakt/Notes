#pragma once

#include <QDateTime>
#include <QMap>
#include <QSet>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <QVector>

namespace notes {

enum class SmartView {
    All = 0,
    Pinned,
    Recent,
    Untagged
};

enum class NoteSortOrder {
    UpdatedDesc = 0,
    CreatedDesc,
    TitleAsc
};

struct IndexedNote {
    QString relPath;     // Relative to vault root, forward slashes (e.g. "Projects/Roadmap.md")
    QString folder;      // Relative folder path ("" for vault root, e.g. "Projects/Work")
    QString title;
    QString excerpt;
    QString body;        // Stripped plain text for FTS5
    QStringList tags;    // Normalized lowercase tags
    bool pinned = false;
    QDateTime createdAt;
    QDateTime updatedAt;
    qint64 mtimeMs = 0;
    qint64 sizeBytes = 0;
    QString thumbPath;
};

struct FileStamp {
    qint64 mtimeMs = 0;
    qint64 sizeBytes = 0;
    bool operator==(const FileStamp &other) const = default;
};

struct NoteFilter {
    SmartView smartView = SmartView::All;
    QString folder;      // Non-empty filters by folder (and descendants)
    QString tag;         // Non-empty filters by tag (and subtags)
    QString searchQuery; // FTS5 full-text query
    NoteSortOrder sortOrder = NoteSortOrder::UpdatedDesc;
};

struct VaultStats {
    int totalNotes = 0;
    int pinnedNotes = 0;
    int untaggedNotes = 0;
};

class IndexDatabase
{
public:
    IndexDatabase();
    ~IndexDatabase();

    IndexDatabase(const IndexDatabase &) = delete;
    IndexDatabase &operator=(const IndexDatabase &) = delete;

    bool open(const QString &dbPath);
    void close();
    bool isOpen() const;

    bool beginTransaction();
    bool commitTransaction();
    bool rollbackTransaction();

    bool upsertNote(const IndexedNote &note);
    bool removeNote(const QString &relPath);
    bool removeMissingNotes(const QSet<QString> &existingRelPaths);
    bool clearAll();

    QHash<QString, FileStamp> storedStamps() const;
    QVector<IndexedNote> queryNotes(const NoteFilter &filter) const;
    QMap<QString, int> folderNoteCounts() const;
    QMap<QString, int> tagNoteCounts() const;
    VaultStats stats() const;

private:
    bool ensureSchema();
    static QString buildFtsQuery(const QString &rawInput);

    QString m_connectionName;
    bool m_isOpen = false;
};

} // namespace notes
