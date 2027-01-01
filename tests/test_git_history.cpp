#include "history/GitHistoryService.h"
#include "storage/VaultManager.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace notes;

class TestGitHistory : public QObject
{
    Q_OBJECT

private slots:
    void testInitSnapshotsDiffRestoreAndDuplicate()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        VaultManager vm;
        QVERIFY(vm.openVault(dir.path()));

        const QString relPath = vm.createNote(QString(), QStringLiteral("Draft"));
        QVERIFY(!relPath.isEmpty());
        QVERIFY(vm.saveRawMarkdown(relPath, QStringLiteral("# Draft\n\nVersion one content.\n")));

        GitHistoryService history(&vm);
        QVERIFY(history.gitAvailable());

        // Enable private local Git history -> initializes .git + .gitignore + initial snapshot
        QVERIFY(history.setEnabled(true));
        QVERIFY(history.enabled());
        QVERIFY(QDir(dir.path()).exists(QStringLiteral(".git")));

        QFile gi(QDir(dir.path()).filePath(QStringLiteral(".gitignore")));
        QVERIFY(gi.exists());
        QVERIFY(gi.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString giText = QString::fromUtf8(gi.readAll());
        QVERIFY(giText.contains(QStringLiteral(".notes/")));
        QVERIFY(giText.contains(QStringLiteral("*.sqlite*")));

        // Edit note and record second snapshot
        QVERIFY(vm.saveRawMarkdown(relPath, QStringLiteral("# Draft\n\nVersion two with new paragraph.\n")));
        QVERIFY(history.createSnapshotSync(QStringLiteral("Second draft")));

        // Fetch per-note history log
        const QVariantList log = history.fetchHistorySync(relPath);
        QCOMPARE(log.size(), 2);
        const QString latestHash = log[0].toMap().value(QStringLiteral("hash")).toString();
        const QString firstHash = log[1].toMap().value(QStringLiteral("hash")).toString();
        QVERIFY(!latestHash.isEmpty());
        QVERIFY(!firstHash.isEmpty());
        QVERIFY(latestHash != firstHash);

        // Diff from first snapshot to current shows Version one removed & Version two added
        const QString diff = history.fetchDiffSync(relPath, firstHash);
        QVERIFY(diff.contains(QStringLiteral("-Version one content.")));
        QVERIFY(diff.contains(QStringLiteral("+Version two with new paragraph.")));

        // Duplicate historical version as a separate copy without altering current note
        const QString copyPath = history.duplicateVersionAsCopy(relPath, firstHash);
        QVERIFY(!copyPath.isEmpty());
        QVERIFY(vm.readRawMarkdown(copyPath).contains(QStringLiteral("Version one content.")));
        QVERIFY(vm.readRawMarkdown(relPath).contains(QStringLiteral("Version two with new paragraph.")));

        // Restore first version directly onto note
        QVERIFY(history.restoreVersion(relPath, firstHash));
        QVERIFY(vm.readRawMarkdown(relPath).contains(QStringLiteral("Version one content.")));

        // History now includes the restore snapshot
        const QVariantList afterLog = history.fetchHistorySync(relPath);
        QVERIFY(afterLog.size() >= 3);
    }
};

QTEST_MAIN(TestGitHistory)
#include "test_git_history.moc"
