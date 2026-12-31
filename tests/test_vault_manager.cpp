#include "storage/FolderTreeModel.h"
#include "storage/NoteListModel.h"
#include "storage/TagTreeModel.h"
#include "storage/VaultManager.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace notes;

class TestVaultManager : public QObject
{
    Q_OBJECT

private slots:
    void testVaultInitializationHidesAssetsAndStartsEmpty()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        VaultManager vm;
        QVERIFY(vm.openVault(dir.path()));

        // Hidden .notes and assets directories created on disk
        QVERIFY(QDir(dir.path()).exists(QStringLiteral(".notes")));
        QVERIFY(QDir(dir.path()).exists(QStringLiteral("assets")));

        // Starts completely clean with zero sample notes
        QCOMPARE(vm.totalNotes(), 0);
        QCOMPARE(vm.pinnedNotes(), 0);

        // User-created folders appear, while .notes and assets remain hidden
        QVERIFY(!vm.createFolder(QString(), QStringLiteral("Projects")).isEmpty());
        QVERIFY(!vm.createFolder(QString(), QStringLiteral("Ideas")).isEmpty());

        const QStringList folders = vm.listFolders();
        QVERIFY(!folders.contains(QStringLiteral("assets")));
        QVERIFY(!folders.contains(QStringLiteral(".notes")));
        QVERIFY(folders.contains(QStringLiteral("Projects")));
        QVERIFY(folders.contains(QStringLiteral("Ideas")));

        FolderTreeModel folderModel(&vm);
        TagTreeModel tagModel(&vm);
        NoteListModel noteModel(&vm);

        QCOMPARE(folderModel.rowCount(), 2);
        QCOMPARE(tagModel.rowCount(), 0);
        QCOMPARE(noteModel.rowCount(), 0);
    }

    void testNoteAndFolderLifecycle()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        VaultManager vm;
        QVERIFY(vm.openVault(dir.path()));
        QCOMPARE(vm.totalNotes(), 0);

        const QString workFolder = vm.createFolder(QString(), QStringLiteral("Work"));
        QCOMPARE(workFolder, QStringLiteral("Work"));
        const QString subFolder = vm.createFolder(workFolder, QStringLiteral("Specs"));
        QCOMPARE(subFolder, QStringLiteral("Work/Specs"));

        // Reserved folder name rejected
        QVERIFY(vm.createFolder(QString(), QStringLiteral("assets")).isEmpty());

        const QString notePath = vm.createNote(subFolder, QStringLiteral("API Spec"));
        QCOMPARE(notePath, QStringLiteral("Work/Specs/API Spec.md"));
        QCOMPARE(vm.totalNotes(), 1);

        // Pin & tag mutations persist to plain-text Markdown
        QVERIFY(vm.togglePinNote(notePath));
        QCOMPARE(vm.pinnedNotes(), 1);

        QVERIFY(vm.addTagToNote(notePath, QStringLiteral("engineering/api")));
        const ParsedNote loaded = vm.loadNote(notePath);
        QVERIFY(loaded.metadata.pinned);
        QVERIFY(loaded.metadata.allTags().contains(QStringLiteral("engineering/api")));

        // Move note to another folder
        const QString archiveFolder = vm.createFolder(QString(), QStringLiteral("Archive"));
        const QString movedPath = vm.moveNote(notePath, archiveFolder);
        QCOMPARE(movedPath, QStringLiteral("Archive/API Spec.md"));
        QVERIFY(!QFile::exists(vm.absolutePathForNote(notePath)));
        QVERIFY(QFile::exists(vm.absolutePathForNote(movedPath)));

        // Rename folder
        QVERIFY(vm.renameFolder(archiveFolder, QStringLiteral("Completed")));
        QVERIFY(QFile::exists(vm.absolutePathForNote(QStringLiteral("Completed/API Spec.md"))));

        // Delete note
        QVERIFY(vm.deleteNote(QStringLiteral("Completed/API Spec.md")));
        QCOMPARE(vm.totalNotes(), 0);
    }

    void testExternalFileEditReloadsIndex()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        VaultManager vm;
        QVERIFY(vm.openVault(dir.path()));

        const QString relPath = vm.createNote(QString(), QStringLiteral("External Test"));
        QVERIFY(!relPath.isEmpty());

        // Simulate external editor writing directly to disk
        QFile f(vm.absolutePathForNote(relPath));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate));
        f.write("# Externally Updated Title\n\nBody with #externaltag and unique keyword xylophone.\n");
        f.close();

        // Trigger rescan (avoid flaky mtime granularity by nudging file or calling rescan)
        QTest::qWait(50);
        vm.rescanVault();

        NoteListModel list(&vm);
        list.setSearchQuery(QStringLiteral("xylophone"));
        QCOMPARE(list.rowCount(), 1);
        QCOMPARE(list.noteInfoAt(0).value(QStringLiteral("title")).toString(),
                 QStringLiteral("Externally Updated Title"));
    }

    void testImportExternalMarkdownAndMoveFolder()
    {
        QTemporaryDir dir;
        QTemporaryDir externalDir;
        QVERIFY(dir.isValid() && externalDir.isValid());

        VaultManager vm;
        QVERIFY(vm.openVault(dir.path()));

        const QString extMd = externalDir.filePath(QStringLiteral("Imported Ideas.md"));
        QFile f(extMd);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        f.write("# Imported Ideas\n\nDropped from desktop #imported\n");
        f.close();

        const QString inbox = vm.createFolder(QString(), QStringLiteral("Inbox"));
        const QString importedRel = vm.importExternalMarkdownFile(extMd, inbox);
        QCOMPARE(importedRel, QStringLiteral("Inbox/Imported Ideas.md"));
        QCOMPARE(vm.totalNotes(), 1);

        // Re-nest folder inside another folder
        const QString archive = vm.createFolder(QString(), QStringLiteral("Archive"));
        QVERIFY(vm.moveFolder(inbox, archive));
        QVERIFY(QFile::exists(vm.absolutePathForNote(QStringLiteral("Archive/Inbox/Imported Ideas.md"))));
    }
};

QTEST_MAIN(TestVaultManager)
#include "test_vault_manager.moc"
