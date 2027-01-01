#include "core/BlockDocument.h"
#include "core/InlineFormatController.h"
#include "core/MarkdownCodec.h"
#include "core/TaskBoardModel.h"
#include "storage/ImageAssetManager.h"
#include "storage/VaultManager.h"

#include <QElapsedTimer>
#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QTextDocument>
#include <QtTest>

using namespace notes;

class TestBlockDocument : public QObject
{
    Q_OBJECT

private slots:
    void testSplitMergeAndUndoRedo()
    {
        BlockDocument doc;
        doc.loadFromMarkdown(QStringLiteral("# Intro\n\nHello world from Notes.\n"));

        QCOMPARE(doc.rowCount(), 2);
        QCOMPARE(doc.blockAt(0).type, BlockType::Heading1);
        QCOMPARE(doc.blockAt(1).type, BlockType::Paragraph);
        QCOMPARE(doc.wordCount(), 5);

        // Split paragraph in the middle
        doc.splitBlock(1, QStringLiteral("Hello "), QStringLiteral("world from Notes."));
        QCOMPARE(doc.rowCount(), 3);
        QCOMPARE(doc.blockAt(1).markdownText, QStringLiteral("Hello "));
        QCOMPARE(doc.blockAt(2).markdownText, QStringLiteral("world from Notes."));

        // Undo restores original single paragraph
        QVERIFY(doc.canUndo());
        doc.undo();
        QCOMPARE(doc.rowCount(), 2);
        QCOMPARE(doc.blockAt(1).markdownText, QStringLiteral("Hello world from Notes."));

        // Redo re-splits cleanly
        QVERIFY(doc.canRedo());
        doc.redo();
        QCOMPARE(doc.rowCount(), 3);

        // Backspace at start of block 2 merges back into block 1
        doc.handleBackspaceAtStart(2);
        QCOMPARE(doc.rowCount(), 2);
        QCOMPARE(doc.blockAt(1).markdownText, QStringLiteral("Hello world from Notes."));

        // Undo restores split again
        doc.undo();
        QCOMPARE(doc.rowCount(), 3);
    }

    void testListContinuationIndentAndOrderedRenumbering()
    {
        BlockDocument doc;
        doc.loadFromMarkdown(QStringLiteral("1. First\n2. Second\n3. Third\n"));

        QCOMPARE(doc.rowCount(), 3);
        QCOMPARE(doc.blockAt(0).listIndex, 1);
        QCOMPARE(doc.blockAt(1).listIndex, 2);
        QCOMPARE(doc.blockAt(2).listIndex, 3);

        // Indent item 1 -> sub-list starts at 1, item 2 renumbers to 2
        doc.indentBlock(1);
        QCOMPARE(doc.blockAt(1).indentLevel, 1);
        QCOMPARE(doc.blockAt(1).listIndex, 1);
        QCOMPARE(doc.blockAt(2).listIndex, 2);

        // Splitting an empty list item exits list to paragraph
        doc.splitBlock(2, QStringLiteral("Third"), QString());
        QCOMPARE(doc.rowCount(), 4);
        QCOMPARE(doc.blockAt(3).type, BlockType::NumberedList);

        doc.splitBlock(3, QString(), QString());
        QCOMPARE(doc.blockAt(3).type, BlockType::Paragraph);
    }

    void testMoveBlockAndRangeUndoRedo()
    {
        BlockDocument doc;
        doc.loadFromMarkdown(QStringLiteral("One\n\nTwo\n\nThree\n\nFour\n"));
        QCOMPARE(doc.rowCount(), 4);

        // Move "Four" (row 3) to row 0
        doc.moveBlock(3, 0);
        QCOMPARE(doc.blockAt(0).markdownText, QStringLiteral("Four"));
        QCOMPARE(doc.blockAt(1).markdownText, QStringLiteral("One"));

        // Move range [1..2] ("One", "Two") to end (targetRow 4)
        doc.moveBlockRange(1, 2, 4);
        QCOMPARE(doc.blockAt(0).markdownText, QStringLiteral("Four"));
        QCOMPARE(doc.blockAt(1).markdownText, QStringLiteral("Three"));
        QCOMPARE(doc.blockAt(2).markdownText, QStringLiteral("One"));
        QCOMPARE(doc.blockAt(3).markdownText, QStringLiteral("Two"));

        // Undo range move
        doc.undo();
        QCOMPARE(doc.blockAt(0).markdownText, QStringLiteral("Four"));
        QCOMPARE(doc.blockAt(1).markdownText, QStringLiteral("One"));
        QCOMPARE(doc.blockAt(2).markdownText, QStringLiteral("Two"));
        QCOMPARE(doc.blockAt(3).markdownText, QStringLiteral("Three"));

        // Undo single move
        doc.undo();
        QCOMPARE(doc.blockAt(0).markdownText, QStringLiteral("One"));
        QCOMPARE(doc.blockAt(3).markdownText, QStringLiteral("Four"));
    }

    void testInlineFormatControllerWysiwygAndShortcuts()
    {
        QTextDocument qdoc;
        InlineFormatController ctrl;
        ctrl.setMarkdownText(QStringLiteral("Hello **bold** *italic* `code` ==mark== ~~old~~ [Qt](https://qt.io)"));
        ctrl.attachQTextDocument(&qdoc);

        // Plain text inside QTextDocument must have ZERO raw Markdown punctuation
        QCOMPARE(qdoc.toPlainText(), QStringLiteral("Hello bold italic code mark old Qt"));

        // Serialize back produces exact clean Markdown
        QCOMPARE(ctrl.serializeMarkdown(),
                 QStringLiteral("Hello **bold** *italic* `code` ==mark== ~~old~~ [Qt](https://qt.io)"));

        // Splitting mid-paragraph preserves inline spans on both halves
        const QVariantMap split = ctrl.splitMarkdownAt(11); // right after "Hello bold "
        QCOMPARE(split.value(QStringLiteral("before")).toString(), QStringLiteral("Hello **bold** "));
        QCOMPARE(split.value(QStringLiteral("after")).toString(),
                 QStringLiteral("*italic* `code` ==mark== ~~old~~ [Qt](https://qt.io)"));

        // Toggle bold & underline on "Hello"
        ctrl.toggleBold(0, 5);
        QVERIFY(ctrl.serializeMarkdown().startsWith(QStringLiteral("**Hello** **bold**")));
        ctrl.toggleUnderline(0, 5);
        QVERIFY(ctrl.serializeMarkdown().startsWith(QStringLiteral("<u>**Hello**</u> **bold**")));
        ctrl.toggleUnderline(0, 5);
        QVERIFY(ctrl.serializeMarkdown().startsWith(QStringLiteral("**Hello** **bold**")));

        // Apply link to "Hello"
        ctrl.applyLink(0, 5, QStringLiteral("https://example.com"));
        QCOMPARE(ctrl.linkAtPosition(2), QStringLiteral("https://example.com"));

        // Live block prefix shortcut: typing "## " in an empty paragraph triggers heading2
        QTextDocument qdoc2;
        InlineFormatController ctrl2;
        ctrl2.setBlockType(QStringLiteral("paragraph"));
        ctrl2.attachQTextDocument(&qdoc2);

        QSignalSpy triggerSpy(&ctrl2, &InlineFormatController::blockTypeTriggered);
        QTextCursor c(&qdoc2);
        c.insertText(QStringLiteral("##"));
        c.insertText(QStringLiteral(" "));
        QCOMPARE(triggerSpy.count(), 1);
        QCOMPARE(triggerSpy.at(0).at(0).toString(), QStringLiteral("heading2"));

        // Live inline shortcut: typing "**fast** " converts to bold "fast "
        QTextDocument qdoc3;
        InlineFormatController ctrl3;
        ctrl3.setBlockType(QStringLiteral("paragraph"));
        ctrl3.attachQTextDocument(&qdoc3);

        QTextCursor c3(&qdoc3);
        c3.insertText(QStringLiteral("Really **fast**"));
        c3.insertText(QStringLiteral(" "));
        QCOMPARE(qdoc3.toPlainText(), QStringLiteral("Really fast "));
        QCOMPARE(ctrl3.serializeMarkdown(), QStringLiteral("Really **fast** "));
    }

    void test1000BlockPerformanceBenchmark()
    {
        QStringList paragraphs;
        paragraphs.reserve(1000);
        for (int i = 0; i < 1000; ++i) {
            paragraphs.append(QStringLiteral("Paragraph **#%1** with *inline* formatting and #tag%2.")
                                  .arg(i)
                                  .arg(i % 25));
        }
        const QString bigMarkdown = paragraphs.join(QStringLiteral("\n\n"));

        BlockDocument doc;
        QElapsedTimer timer;
        timer.start();
        doc.loadFromMarkdown(bigMarkdown);
        const qint64 loadMs = timer.elapsed();

        QCOMPARE(doc.rowCount(), 1000);

        timer.restart();
        doc.updateBlockText(500, QStringLiteral("Edited paragraph 500"), true);
        doc.moveBlock(900, 10);
        doc.splitBlock(250, QStringLiteral("Left"), QStringLiteral("Right"));
        doc.undo();
        doc.undo();
        const qint64 editMs = timer.elapsed();

        QVERIFY2(loadMs < 250, qPrintable(QStringLiteral("1000-block load took %1 ms").arg(loadMs)));
        QVERIFY2(editMs < 50, qPrintable(QStringLiteral("1000-block edits/reorders took %1 ms").arg(editMs)));
    }

    void testTaskBoardMutationsAndUndoRedo()
    {
        BlockDocument doc;
        doc.loadFromMarkdown(QStringLiteral("Intro\n"));
        const int boardRow = doc.insertBlockAfter(0, QStringLiteral("taskBoard"));
        QCOMPARE(doc.blockAt(boardRow).type, BlockType::TaskBoard);

        TaskBoardModel board;
        board.setDocument(&doc);
        board.setBlockIndex(boardRow);
        QCOMPARE(board.columns().size(), 3); // To Do, In Progress, Done

        board.addCard(0, QStringLiteral("Build Kanban"), QStringLiteral("high"), {QStringLiteral("ui")}, QStringLiteral("2027-02-01"));
        board.addCard(0, QStringLiteral("Write tests"));
        QCOMPARE(doc.blockAt(boardRow).boardColumns[0].cards.size(), 2);

        // Move card 0 from "To Do" (col 0) to "Done" (col 2) and check it off
        board.moveCard(0, 0, 2, 0);
        QCOMPARE(doc.blockAt(boardRow).boardColumns[0].cards.size(), 1);
        QCOMPARE(doc.blockAt(boardRow).boardColumns[2].cards.size(), 1);
        board.toggleCard(2, 0);
        QVERIFY(doc.blockAt(boardRow).boardColumns[2].cards[0].completed);

        // Markdown serialization stays crisp and human-readable
        const QString md = doc.toRawMarkdown();
        QVERIFY(md.contains(QStringLiteral("```taskboard")));
        QVERIFY(md.contains(QStringLiteral("- [x] Build Kanban #ui !high ^2027-02-01")));

        // Undo unchecks and moves card back
        doc.undo();
        QVERIFY(!doc.blockAt(boardRow).boardColumns[2].cards[0].completed);
        doc.undo();
        QCOMPARE(doc.blockAt(boardRow).boardColumns[0].cards.size(), 2);
        QCOMPARE(doc.blockAt(boardRow).boardColumns[2].cards.size(), 0);
    }

    void testImageImportDeduplicationResizeAndSelfContainedExport()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        VaultManager vm;
        QVERIFY(vm.openVault(dir.path()));

        // Create a real tiny 4x4 PNG outside the vault to import
        const QString srcPng = dir.filePath(QStringLiteral("sample-photo.png"));
        QImage img(4, 4, QImage::Format_ARGB32);
        img.fill(Qt::blue);
        QVERIFY(img.save(srcPng, "PNG"));

        ImageAssetManager assets(&vm);
        const QString rel1 = assets.importImageFile(srcPng);
        const QString rel2 = assets.importImageFile(srcPng);
        QVERIFY(rel1.startsWith(QStringLiteral("assets/sample-photo-")));
        QCOMPARE(rel1, rel2); // SHA-256 deduplication avoids duplicate files

        // Insert & resize image inside BlockDocument
        BlockDocument doc(&vm);
        const QString notePath = vm.createNote(QString(), QStringLiteral("Photo Note"));
        QVERIFY(doc.loadNote(notePath));
        const int imgRow = doc.insertImageAfter(0, rel1, QStringLiteral("Blue square"));
        doc.updateImageProperties(imgRow, QStringLiteral("Blue square"), 75, QStringLiteral("left"), true);
        QVERIFY(doc.saveNow());

        const QString raw = doc.toRawMarkdown();
        QVERIFY(raw.contains(QStringLiteral("![Blue square](%1)").arg(rel1)));
        QVERIFY(raw.contains(QStringLiteral("<!-- image: width=75% align=left -->")));

        // Export as self-contained Markdown and verify MarkdownCodec reads Base64 reference cleanly
        const QString selfContained = assets.exportSelfContainedMarkdown(raw);
        QVERIFY(selfContained.contains(QStringLiteral("![Blue square][img-1]")));
        QVERIFY(selfContained.contains(QStringLiteral("[img-1]: data:image/png;base64,")));

        const ParsedNote reparsed = MarkdownCodec::parse(selfContained);
        const auto it = std::find_if(reparsed.blocks.cbegin(), reparsed.blocks.cend(), [](const Block &b) {
            return b.type == BlockType::Image;
        });
        QVERIFY(it != reparsed.blocks.cend());
        QVERIFY(it->imagePath.startsWith(QStringLiteral("data:image/png;base64,")));
        QCOMPARE(it->imageWidthPercent, 75);
        QCOMPARE(it->imageAlign, QStringLiteral("left"));
    }

    void testCrossWidgetChecklistAndTaskBoardConversion()
    {
        BlockDocument doc;
        doc.loadFromMarkdown(QStringLiteral(R"(
- [ ] Ship drag and drop #ux

```taskboard
## To Do
- [ ] Existing card

## Done
```
)"));

        QCOMPARE(doc.rowCount(), 2);
        QCOMPARE(doc.blockAt(0).type, BlockType::Checklist);
        QCOMPARE(doc.blockAt(1).type, BlockType::TaskBoard);

        // Drag checklist block into Task Board column 0 -> removes checklist block, appends card
        QVERIFY(doc.moveChecklistBlockToTaskBoard(0, 1, 0));
        QCOMPARE(doc.rowCount(), 1);
        QCOMPARE(doc.blockAt(0).type, BlockType::TaskBoard);
        QCOMPARE(doc.blockAt(0).boardColumns[0].cards.size(), 2);
        QCOMPARE(doc.blockAt(0).boardColumns[0].cards[1].title, QStringLiteral("Ship drag and drop"));
        QVERIFY(doc.blockAt(0).boardColumns[0].cards[1].tags.contains(QStringLiteral("ux")));

        // Single Undo restores both blocks atomically
        doc.undo();
        QCOMPARE(doc.rowCount(), 2);
        QCOMPARE(doc.blockAt(0).type, BlockType::Checklist);
        QCOMPARE(doc.blockAt(1).boardColumns[0].cards.size(), 1);

        // Extract card 0 from Task Board out onto canvas at row 0 -> inserts checklist block
        QVERIFY(doc.extractTaskCardToCanvas(1, 0, 0, 0));
        QCOMPARE(doc.rowCount(), 3);
        QCOMPARE(doc.blockAt(0).type, BlockType::Checklist);
        QCOMPARE(doc.blockAt(0).markdownText, QStringLiteral("Existing card"));
        QCOMPARE(doc.blockAt(2).boardColumns[0].cards.size(), 0);

        // Undo restores card into board
        doc.undo();
        QCOMPARE(doc.rowCount(), 2);
        QCOMPARE(doc.blockAt(1).boardColumns[0].cards.size(), 1);
    }

    void testTableMutationsAndUndoRedo()
    {
        BlockDocument doc;
        doc.loadFromMarkdown(QStringLiteral("Intro\n"));
        const int tblRow = doc.insertBlockAfter(0, QStringLiteral("table"));
        QCOMPARE(doc.blockAt(tblRow).type, BlockType::Table);
        QCOMPARE(doc.blockAt(tblRow).tableRows.size(), 2);

        doc.setTableCell(tblRow, 1, 0, QStringLiteral("Item A"));
        doc.addTableRow(tblRow);
        doc.addTableColumn(tblRow);
        QCOMPARE(doc.blockAt(tblRow).tableRows.size(), 3);
        QCOMPARE(doc.blockAt(tblRow).tableRows[0].size(), 3);
        QCOMPARE(doc.blockAt(tblRow).tableRows[1][0], QStringLiteral("Item A"));

        const QString md = doc.toRawMarkdown();
        QVERIFY(md.contains(QStringLiteral("| Column 1 | Column 2 | Column 3 |")));
        QVERIFY(md.contains(QStringLiteral("| Item A |")));

        doc.undo(); // undo add column
        QCOMPARE(doc.blockAt(tblRow).tableRows[0].size(), 2);
        doc.undo(); // undo add row
        QCOMPARE(doc.blockAt(tblRow).tableRows.size(), 2);
    }
};

QTEST_MAIN(TestBlockDocument)
#include "test_block_document.moc"
