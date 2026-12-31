#include "storage/IndexDatabase.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace notes {

namespace {
inline QString nonNull(const QString &s)
{
    return s.isNull() ? QStringLiteral("") : s;
}
} // namespace

IndexDatabase::IndexDatabase()
    : m_connectionName(QStringLiteral("notes_idx_") + QUuid::createUuid().toString(QUuid::Id128))
{
}

IndexDatabase::~IndexDatabase()
{
    close();
}

bool IndexDatabase::open(const QString &dbPath)
{
    close();

    const QFileInfo fi(dbPath);
    if (!fi.dir().exists() && !QDir().mkpath(fi.dir().absolutePath())) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(dbPath);
    if (!db.open()) {
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }

    m_isOpen = true;

    QSqlQuery q(db);
    q.exec(QStringLiteral("PRAGMA journal_mode=WAL;"));
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL;"));
    q.exec(QStringLiteral("PRAGMA foreign_keys=ON;"));

    if (!ensureSchema()) {
        close();
        return false;
    }

    return true;
}

void IndexDatabase::close()
{
    if (!m_isOpen) {
        return;
    }
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
        if (db.isOpen()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(m_connectionName);
    m_isOpen = false;
}

bool IndexDatabase::isOpen() const
{
    return m_isOpen;
}

bool IndexDatabase::ensureSchema()
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);

    const QStringList ddl = {
        QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS notes (
                rel_path   TEXT PRIMARY KEY,
                folder     TEXT NOT NULL DEFAULT '',
                title      TEXT NOT NULL DEFAULT '',
                excerpt    TEXT NOT NULL DEFAULT '',
                body       TEXT NOT NULL DEFAULT '',
                pinned     INTEGER NOT NULL DEFAULT 0,
                created_at TEXT NOT NULL DEFAULT '',
                updated_at TEXT NOT NULL DEFAULT '',
                mtime_ms   INTEGER NOT NULL DEFAULT 0,
                size_bytes INTEGER NOT NULL DEFAULT 0,
                thumb_path TEXT NOT NULL DEFAULT ''
            );
        )"),
        QStringLiteral(R"(
            CREATE INDEX IF NOT EXISTS idx_notes_folder ON notes(folder);
        )"),
        QStringLiteral(R"(
            CREATE INDEX IF NOT EXISTS idx_notes_updated ON notes(updated_at DESC);
        )"),
        QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS note_tags (
                rel_path TEXT NOT NULL,
                tag      TEXT NOT NULL,
                PRIMARY KEY (rel_path, tag),
                FOREIGN KEY (rel_path) REFERENCES notes(rel_path) ON DELETE CASCADE
            );
        )"),
        QStringLiteral(R"(
            CREATE INDEX IF NOT EXISTS idx_note_tags_tag ON note_tags(tag);
        )"),
        QStringLiteral(R"(
            CREATE VIRTUAL TABLE IF NOT EXISTS notes_fts USING fts5(
                rel_path UNINDEXED,
                title,
                body,
                tags,
                tokenize='unicode61 remove_diacritics 2'
            );
        )")
    };

    for (const QString &stmt : ddl) {
        if (!q.exec(stmt)) {
            return false;
        }
    }
    return true;
}

bool IndexDatabase::beginTransaction()
{
    return m_isOpen && QSqlDatabase::database(m_connectionName).transaction();
}

bool IndexDatabase::commitTransaction()
{
    return m_isOpen && QSqlDatabase::database(m_connectionName).commit();
}

bool IndexDatabase::rollbackTransaction()
{
    return m_isOpen && QSqlDatabase::database(m_connectionName).rollback();
}

bool IndexDatabase::upsertNote(const IndexedNote &note)
{
    if (!m_isOpen) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);

    q.prepare(QStringLiteral(R"(
        INSERT INTO notes (rel_path, folder, title, excerpt, body, pinned, created_at, updated_at, mtime_ms, size_bytes, thumb_path)
        VALUES (:rel_path, :folder, :title, :excerpt, :body, :pinned, :created_at, :updated_at, :mtime_ms, :size_bytes, :thumb_path)
        ON CONFLICT(rel_path) DO UPDATE SET
            folder = excluded.folder,
            title = excluded.title,
            excerpt = excluded.excerpt,
            body = excluded.body,
            pinned = excluded.pinned,
            created_at = excluded.created_at,
            updated_at = excluded.updated_at,
            mtime_ms = excluded.mtime_ms,
            size_bytes = excluded.size_bytes,
            thumb_path = excluded.thumb_path;
    )"));

    q.bindValue(QStringLiteral(":rel_path"), nonNull(note.relPath));
    q.bindValue(QStringLiteral(":folder"), nonNull(note.folder));
    q.bindValue(QStringLiteral(":title"), nonNull(note.title));
    q.bindValue(QStringLiteral(":excerpt"), nonNull(note.excerpt));
    q.bindValue(QStringLiteral(":body"), nonNull(note.body));
    q.bindValue(QStringLiteral(":pinned"), note.pinned ? 1 : 0);
    q.bindValue(QStringLiteral(":created_at"), note.createdAt.isValid() ? note.createdAt.toUTC().toString(Qt::ISODate) : QStringLiteral(""));
    q.bindValue(QStringLiteral(":updated_at"), note.updatedAt.isValid() ? note.updatedAt.toUTC().toString(Qt::ISODate) : QStringLiteral(""));
    q.bindValue(QStringLiteral(":mtime_ms"), note.mtimeMs);
    q.bindValue(QStringLiteral(":size_bytes"), note.sizeBytes);
    q.bindValue(QStringLiteral(":thumb_path"), nonNull(note.thumbPath));

    if (!q.exec()) {
        qWarning() << "IndexDatabase::upsertNote notes failed:" << q.lastError().text();
        return false;
    }

    // Refresh tags
    QSqlQuery delTags(db);
    delTags.prepare(QStringLiteral("DELETE FROM note_tags WHERE rel_path = :rel_path;"));
    delTags.bindValue(QStringLiteral(":rel_path"), note.relPath);
    if (!delTags.exec()) {
        return false;
    }

    if (!note.tags.isEmpty()) {
        QSqlQuery insTag(db);
        insTag.prepare(QStringLiteral("INSERT OR IGNORE INTO note_tags (rel_path, tag) VALUES (:rel_path, :tag);"));
        for (const QString &t : note.tags) {
            insTag.bindValue(QStringLiteral(":rel_path"), note.relPath);
            insTag.bindValue(QStringLiteral(":tag"), t);
            if (!insTag.exec()) {
                return false;
            }
        }
    }

    // Refresh FTS5 row
    QSqlQuery delFts(db);
    delFts.prepare(QStringLiteral("DELETE FROM notes_fts WHERE rel_path = :rel_path;"));
    delFts.bindValue(QStringLiteral(":rel_path"), note.relPath);
    if (!delFts.exec()) {
        return false;
    }

    QSqlQuery insFts(db);
    insFts.prepare(QStringLiteral(R"(
        INSERT INTO notes_fts (rel_path, title, body, tags)
        VALUES (:rel_path, :title, :body, :tags);
    )"));
    insFts.bindValue(QStringLiteral(":rel_path"), nonNull(note.relPath));
    insFts.bindValue(QStringLiteral(":title"), nonNull(note.title));
    insFts.bindValue(QStringLiteral(":body"), nonNull(note.body));
    insFts.bindValue(QStringLiteral(":tags"), nonNull(note.tags.join(QLatin1Char(' '))));

    if (!insFts.exec()) {
        qWarning() << "IndexDatabase::upsertNote fts failed:" << insFts.lastError().text();
        return false;
    }
    return true;
}

bool IndexDatabase::removeNote(const QString &relPath)
{
    if (!m_isOpen) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q1(db);
    q1.prepare(QStringLiteral("DELETE FROM notes_fts WHERE rel_path = :rel_path;"));
    q1.bindValue(QStringLiteral(":rel_path"), relPath);
    if (!q1.exec()) {
        return false;
    }

    QSqlQuery q2(db);
    q2.prepare(QStringLiteral("DELETE FROM notes WHERE rel_path = :rel_path;"));
    q2.bindValue(QStringLiteral(":rel_path"), relPath);
    return q2.exec();
}

bool IndexDatabase::removeMissingNotes(const QSet<QString> &existingRelPaths)
{
    if (!m_isOpen) {
        return false;
    }

    const QHash<QString, FileStamp> stored = storedStamps();
    for (auto it = stored.cbegin(); it != stored.cend(); ++it) {
        if (!existingRelPaths.contains(it.key())) {
            if (!removeNote(it.key())) {
                return false;
            }
        }
    }
    return true;
}

bool IndexDatabase::clearAll()
{
    if (!m_isOpen) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    return q.exec(QStringLiteral("DELETE FROM notes_fts;"))
        && q.exec(QStringLiteral("DELETE FROM note_tags;"))
        && q.exec(QStringLiteral("DELETE FROM notes;"));
}

QHash<QString, FileStamp> IndexDatabase::storedStamps() const
{
    QHash<QString, FileStamp> out;
    if (!m_isOpen) {
        return out;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT rel_path, mtime_ms, size_bytes FROM notes;"))) {
        while (q.next()) {
            out.insert(q.value(0).toString(), FileStamp{q.value(1).toLongLong(), q.value(2).toLongLong()});
        }
    }
    return out;
}

QString IndexDatabase::buildFtsQuery(const QString &rawInput)
{
    static const QRegularExpression nonToken(QStringLiteral(R"([^\p{L}\p{N}_/-]+)"));
    const QStringList rawTokens = rawInput.trimmed().split(nonToken, Qt::SkipEmptyParts);
    QStringList ftsTerms;
    for (const QString &tok : rawTokens) {
        QString escaped = tok;
        escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        ftsTerms.append(QLatin1Char('"') + escaped + QStringLiteral("\"*"));
    }
    return ftsTerms.join(QStringLiteral(" AND "));
}

QVector<IndexedNote> IndexDatabase::queryNotes(const NoteFilter &filter) const
{
    QVector<IndexedNote> results;
    if (!m_isOpen) {
        return results;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    const QString ftsExpr = buildFtsQuery(filter.searchQuery);
    const bool hasSearch = !ftsExpr.isEmpty();

    QString sql = QStringLiteral(R"(
        SELECT n.rel_path, n.folder, n.title, n.excerpt, n.pinned, n.created_at, n.updated_at, n.mtime_ms, n.thumb_path,
               COALESCE((SELECT GROUP_CONCAT(nt.tag, ',') FROM note_tags nt WHERE nt.rel_path = n.rel_path), '')
        FROM notes n
    )");

    QStringList whereClauses;
    if (hasSearch) {
        sql += QStringLiteral(" JOIN notes_fts f ON f.rel_path = n.rel_path ");
        whereClauses.append(QStringLiteral("notes_fts MATCH :fts"));
    }

    if (!filter.folder.isEmpty()) {
        whereClauses.append(QStringLiteral("(n.folder = :folder OR n.folder LIKE :folder_prefix)"));
    } else if (!filter.tag.isEmpty()) {
        whereClauses.append(QStringLiteral(
            "EXISTS (SELECT 1 FROM note_tags t WHERE t.rel_path = n.rel_path AND (t.tag = :tag OR t.tag LIKE :tag_prefix))"));
    } else {
        switch (filter.smartView) {
        case SmartView::All:
            break;
        case SmartView::Pinned:
            whereClauses.append(QStringLiteral("n.pinned = 1"));
            break;
        case SmartView::Recent:
            break;
        case SmartView::Untagged:
            whereClauses.append(QStringLiteral(
                "NOT EXISTS (SELECT 1 FROM note_tags t WHERE t.rel_path = n.rel_path)"));
            break;
        }
    }

    if (!whereClauses.isEmpty()) {
        sql += QStringLiteral(" WHERE ") + whereClauses.join(QStringLiteral(" AND "));
    }

    if (hasSearch) {
        sql += QStringLiteral(" ORDER BY bm25(notes_fts, 10.0, 1.0, 5.0), n.updated_at DESC");
    } else if (filter.smartView == SmartView::Recent && filter.folder.isEmpty() && filter.tag.isEmpty()) {
        sql += QStringLiteral(" ORDER BY n.updated_at DESC, n.mtime_ms DESC LIMIT 25");
    } else {
        switch (filter.sortOrder) {
        case NoteSortOrder::UpdatedDesc:
            sql += QStringLiteral(" ORDER BY n.pinned DESC, n.updated_at DESC, n.mtime_ms DESC, n.title COLLATE NOCASE ASC");
            break;
        case NoteSortOrder::CreatedDesc:
            sql += QStringLiteral(" ORDER BY n.pinned DESC, n.created_at DESC, n.title COLLATE NOCASE ASC");
            break;
        case NoteSortOrder::TitleAsc:
            sql += QStringLiteral(" ORDER BY n.pinned DESC, n.title COLLATE NOCASE ASC");
            break;
        }
    }

    QSqlQuery q(db);
    q.prepare(sql);
    if (hasSearch) {
        q.bindValue(QStringLiteral(":fts"), ftsExpr);
    }
    if (!filter.folder.isEmpty()) {
        q.bindValue(QStringLiteral(":folder"), filter.folder);
        q.bindValue(QStringLiteral(":folder_prefix"), filter.folder + QStringLiteral("/%"));
    } else if (!filter.tag.isEmpty()) {
        const QString lowerTag = filter.tag.toLower();
        q.bindValue(QStringLiteral(":tag"), lowerTag);
        q.bindValue(QStringLiteral(":tag_prefix"), lowerTag + QStringLiteral("/%"));
    }

    if (!q.exec()) {
        return results;
    }

    while (q.next()) {
        IndexedNote note;
        note.relPath = q.value(0).toString();
        note.folder = q.value(1).toString();
        note.title = q.value(2).toString();
        note.excerpt = q.value(3).toString();
        note.pinned = (q.value(4).toInt() != 0);
        note.createdAt = QDateTime::fromString(q.value(5).toString(), Qt::ISODate);
        note.updatedAt = QDateTime::fromString(q.value(6).toString(), Qt::ISODate);
        note.mtimeMs = q.value(7).toLongLong();
        note.thumbPath = q.value(8).toString();
        const QString tagCsv = q.value(9).toString();
        if (!tagCsv.isEmpty()) {
            note.tags = tagCsv.split(QLatin1Char(','), Qt::SkipEmptyParts);
            note.tags.sort();
        }
        results.append(std::move(note));
    }

    return results;
}

QMap<QString, int> IndexDatabase::folderNoteCounts() const
{
    QMap<QString, int> counts;
    if (!m_isOpen) {
        return counts;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT folder, COUNT(*) FROM notes GROUP BY folder;"))) {
        while (q.next()) {
            counts.insert(q.value(0).toString(), q.value(1).toInt());
        }
    }
    return counts;
}

QMap<QString, int> IndexDatabase::tagNoteCounts() const
{
    QMap<QString, int> counts;
    if (!m_isOpen) {
        return counts;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT tag, COUNT(DISTINCT rel_path) FROM note_tags GROUP BY tag ORDER BY tag ASC;"))) {
        while (q.next()) {
            counts.insert(q.value(0).toString(), q.value(1).toInt());
        }
    }
    return counts;
}

VaultStats IndexDatabase::stats() const
{
    VaultStats s;
    if (!m_isOpen) {
        return s;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT COUNT(*), COALESCE(SUM(pinned), 0) FROM notes;")) && q.next()) {
        s.totalNotes = q.value(0).toInt();
        s.pinnedNotes = q.value(1).toInt();
    }
    if (q.exec(QStringLiteral(
            "SELECT COUNT(*) FROM notes n WHERE NOT EXISTS (SELECT 1 FROM note_tags t WHERE t.rel_path = n.rel_path);"))
        && q.next()) {
        s.untaggedNotes = q.value(0).toInt();
    }
    return s;
}

} // namespace notes
