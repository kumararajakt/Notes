#include "core/BlockDocument.h"
#include "core/InlineFormatController.h"

#include <QElapsedTimer>
#include <QSignalSpy>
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

        // Toggle bold on "Hello"
        ctrl.toggleBold(0, 5);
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
};

QTEST_MAIN(TestBlockDocument)
#include "test_block_document.moc"
