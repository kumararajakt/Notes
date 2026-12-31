#include "items/DropCapParagraphItem.h"

#include <QKeyEvent>
#include <QtTest>

using namespace notes;

class TestDropCapLayout : public QObject
{
    Q_OBJECT

private slots:
    void testLinesWrapBesideDropCapThenReturnToFullWidth()
    {
        DropCapParagraphItem item;
        item.setWidth(460.0);
        item.setFontSize(15);
        item.setMarkdownText(QStringLiteral(
            "Typography matters deeply in long-form writing. When an opening paragraph begins with a "
            "classic Drop Cap, the first three lines nestle gracefully beside the oversized serif letter, "
            "and every line after the third expands seamlessly back to the full column width so the "
            "reader flows naturally through the rest of the page without visual interruption."));
        item.relayoutNow();

        QCOMPARE(item.dropCapGlyph(), QStringLiteral("T"));
        QVERIFY(item.dropCapAdvance() > 20.0);
        QVERIFY(item.wrappedLineCount() >= 5);

        // Lines 0, 1, 2 must sit beside the Drop Cap (indented by dropCapAdvance, narrowed width)
        const qreal advance = item.dropCapAdvance();
        for (int i = 0; i < 3; ++i) {
            QVERIFY2(item.wrappedLineX(i) >= advance - 1.0,
                     qPrintable(QStringLiteral("Line %1 x=%2 expected >= %3").arg(i).arg(item.wrappedLineX(i)).arg(advance)));
            QVERIFY2(item.wrappedLineWidth(i) < 460.0 - 15.0,
                     qPrintable(QStringLiteral("Line %1 width=%2 expected narrowed").arg(i).arg(item.wrappedLineWidth(i))));
        }

        // Line 3+ (4th line onward) must return to x=0 and full width (460.0)
        QCOMPARE(item.wrappedLineX(3), 0.0);
        QCOMPARE(item.wrappedLineWidth(3), 460.0);
    }

    void testHitTestingAndFirstCharacterDeletionPromotion()
    {
        DropCapParagraphItem item;
        item.setWidth(420.0);
        item.setMarkdownText(QStringLiteral("Hello **world** from Drop Cap."));
        item.relayoutNow();

        QCOMPARE(item.dropCapGlyph(), QStringLiteral("H"));
        QCOMPARE(item.length(), 26); // "Hello world from Drop Cap." (no raw **)

        // Clicking left edge of Drop Cap places cursor at 0; right edge at 1
        QCOMPARE(item.hitTest(QPointF(2.0, 10.0)), 0);
        QCOMPARE(item.hitTest(QPointF(item.dropCapAdvance() - 6.0, 10.0)), 1);

        // Deleting the first character promotes 'e' into the Drop Cap immediately!
        item.setCursorPosition(1);
        QKeyEvent bs(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
        QCoreApplication::sendEvent(&item, &bs);

        QCOMPARE(item.dropCapGlyph(), QStringLiteral("e"));
        QVERIFY(item.markdownText().startsWith(QStringLiteral("ello **world**")));
    }
};

QTEST_MAIN(TestDropCapLayout)
#include "test_dropcap_layout.moc"
