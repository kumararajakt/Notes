#include "storage/IndexDatabase.h"

#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QtTest>

using namespace notes;

class TestIndexDatabase : public QObject
{
    Q_OBJECT

private slots:
    void testCrudFilteringAndNestedQueries()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        IndexDatabase db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("index.sqlite"))));

        const QDateTime now = QDateTime::currentDateTimeUtc();

        IndexedNote n1;
        n1.relPath = QStringLiteral("Projects/Notes/Architecture.md");
        n1.folder = QStringLiteral("Projects/Notes");
        n1.title = QStringLiteral("Architecture Blueprint");
        n1.excerpt = QStringLiteral("Qt 6 QML block editor design");
        n1.body = QStringLiteral("Qt 6 QML block editor design with Drop Cap typography");
        n1.tags = {QStringLiteral("projects/notes"), QStringLiteral("design")};
        n1.pinned = true;
        n1.createdAt = now.addDays(-2);
        n1.updatedAt = now.addSecs(-120);
        n1.mtimeMs = 1001;

        IndexedNote n2;
        n2.relPath = QStringLiteral("Projects/Roadmap.md");
        n2.folder = QStringLiteral("Projects");
        n2.title = QStringLiteral("Roadmap");
        n2.excerpt = QStringLiteral("Milestones for the year");
        n2.body = QStringLiteral("Milestones and task board deliverables");
        n2.tags = {QStringLiteral("projects/planning")};
        n2.pinned = false;
        n2.createdAt = now.addDays(-1);
        n2.updatedAt = now.addSecs(-60);
        n2.mtimeMs = 1002;

        IndexedNote n3;
        n3.relPath = QStringLiteral("Scratchpad.md");
        n3.folder = QString();
        n3.title = QStringLiteral("Quick Scratchpad");
        n3.excerpt = QStringLiteral("Untagged plain note");
        n3.body = QStringLiteral("Untagged plain note");
        n3.tags = {};
        n3.pinned = false;
        n3.createdAt = now;
        n3.updatedAt = now;
        n3.mtimeMs = 1003;

        QVERIFY(db.beginTransaction());
        QVERIFY(db.upsertNote(n1));
        QVERIFY(db.upsertNote(n2));
        QVERIFY(db.upsertNote(n3));
        QVERIFY(db.commitTransaction());

        const VaultStats st = db.stats();
        QCOMPARE(st.totalNotes, 3);
        QCOMPARE(st.pinnedNotes, 1);
        QCOMPARE(st.untaggedNotes, 1);

        // Nested folder filter includes subfolder notes
        NoteFilter folderFilter;
        folderFilter.folder = QStringLiteral("Projects");
        const auto projectNotes = db.queryNotes(folderFilter);
        QCOMPARE(projectNotes.size(), 2);
        QCOMPARE(projectNotes[0].relPath, n1.relPath); // Pinned floats to top

        // Nested tag filter includes subtag notes
        NoteFilter tagFilter;
        tagFilter.tag = QStringLiteral("projects");
        const auto taggedNotes = db.queryNotes(tagFilter);
        QCOMPARE(taggedNotes.size(), 2);

        // FTS5 prefix search
        NoteFilter searchFilter;
        searchFilter.searchQuery = QStringLiteral("typograph");
        const auto found = db.queryNotes(searchFilter);
        QCOMPARE(found.size(), 1);
        QCOMPARE(found[0].relPath, n1.relPath);

        // Untagged smart view
        NoteFilter untaggedFilter;
        untaggedFilter.smartView = SmartView::Untagged;
        const auto untagged = db.queryNotes(untaggedFilter);
        QCOMPARE(untagged.size(), 1);
        QCOMPARE(untagged[0].relPath, n3.relPath);

        // Remove note
        QVERIFY(db.removeNote(n2.relPath));
        QCOMPARE(db.stats().totalNotes, 2);
    }

    void testFts5BenchmarkOn1000Notes()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        IndexDatabase db;
        QVERIFY(db.open(dir.filePath(QStringLiteral("bench.sqlite"))));

        const QDateTime base = QDateTime::currentDateTimeUtc();
        QVERIFY(db.beginTransaction());
        for (int i = 0; i < 1000; ++i) {
            IndexedNote n;
            n.relPath = QStringLiteral("Folder%1/Note_%2.md").arg(i % 10).arg(i);
            n.folder = QStringLiteral("Folder%1").arg(i % 10);
            n.title = (i == 777)
                ? QStringLiteral("Zephyr Quantum Architecture")
                : QStringLiteral("Synthetic Note Number %1").arg(i);
            n.excerpt = QStringLiteral("Excerpt for note %1").arg(i);
            n.body = QStringLiteral("Lorem ipsum dolor sit amet note body %1 with markdown blocks and tags").arg(i);
            n.tags = {QStringLiteral("group/g%1").arg(i % 20)};
            n.createdAt = base.addSecs(-i);
            n.updatedAt = base.addSecs(-i);
            n.mtimeMs = 1000 + i;
            QVERIFY(db.upsertNote(n));
        }
        QVERIFY(db.commitTransaction());

        NoteFilter f;
        f.searchQuery = QStringLiteral("zeph quant");

        QElapsedTimer timer;
        timer.start();
        const auto results = db.queryNotes(f);
        const qint64 elapsedMs = timer.elapsed();

        QCOMPARE(results.size(), 1);
        QCOMPARE(results[0].relPath, QStringLiteral("Folder7/Note_777.md"));
        QVERIFY2(elapsedMs < 50, qPrintable(QStringLiteral("FTS5 search took %1 ms").arg(elapsedMs)));
    }
};

QTEST_MAIN(TestIndexDatabase)
#include "test_index_database.moc"
