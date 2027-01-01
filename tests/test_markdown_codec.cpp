#include "core/MarkdownCodec.h"

#include <QtTest>

using namespace notes;

class TestMarkdownCodec : public QObject
{
    Q_OBJECT

private slots:
    void testFrontmatterAndBlocksRoundTrip()
    {
        const QString source = QStringLiteral(R"(---
title: Product Launch Notes
tags:
  - product/launch
  - design
pinned: true
created: 2026-12-31T10:15:00Z
updated: 2026-12-31T18:30:00Z
custom_key: preserve-me
---

<!-- dropcap -->
The best writing tools disappear when you think. Mention #inline/tag and **bold** plus *italic* and `code` and ==highlight== and ~~strike~~.

## Visual Direction

![Early desktop mockup](assets/mockup-8f2a9c.png)
<!-- image: width=75% align=left -->

> Simplicity is clarity.

- First bullet
  - Nested bullet
- [x] Done item
- [ ] Pending item

1. Step one
2. Step two

```cpp
int main() { return 0; }
```

---

```taskboard
## To Do
- [ ] Polish drag indicator #ux !high ^2027-01-15
- [ ] Write docs

## Done
- [x] Setup Qt 6 build #core
```
)");

        const ParsedNote parsed = MarkdownCodec::parse(source);

        QCOMPARE(parsed.metadata.title, QStringLiteral("Product Launch Notes"));
        QVERIFY(parsed.metadata.pinned);
        QVERIFY(parsed.metadata.tags.contains(QStringLiteral("product/launch")));
        QVERIFY(parsed.metadata.tags.contains(QStringLiteral("design")));
        QCOMPARE(parsed.metadata.extraFrontmatter.value(QStringLiteral("custom_key")), QStringLiteral("preserve-me"));

        const QStringList allTags = parsed.metadata.allTags();
        QVERIFY(allTags.contains(QStringLiteral("product/launch")));
        QVERIFY(allTags.contains(QStringLiteral("inline/tag")));
        QVERIFY(allTags.contains(QStringLiteral("ux")));
        QVERIFY(allTags.contains(QStringLiteral("core")));

        // Verify key blocks exist with expected properties
        QVERIFY(parsed.blocks.size() >= 11);
        QCOMPARE(parsed.blocks[0].type, BlockType::Paragraph);
        QVERIFY(parsed.blocks[0].dropCap);
        QVERIFY(parsed.blocks[0].markdownText.contains(QStringLiteral("**bold**")));
        QVERIFY(parsed.blocks[0].markdownText.contains(QStringLiteral("==highlight==")));

        QCOMPARE(parsed.blocks[1].type, BlockType::Heading2);
        QCOMPARE(parsed.blocks[1].markdownText, QStringLiteral("Visual Direction"));

        QCOMPARE(parsed.blocks[2].type, BlockType::Image);
        QCOMPARE(parsed.blocks[2].imagePath, QStringLiteral("assets/mockup-8f2a9c.png"));
        QCOMPARE(parsed.blocks[2].imageCaption, QStringLiteral("Early desktop mockup"));
        QCOMPARE(parsed.blocks[2].imageWidthPercent, 75);
        QCOMPARE(parsed.blocks[2].imageAlign, QStringLiteral("left"));

        // Find TaskBoard block
        const auto boardIt = std::find_if(parsed.blocks.cbegin(), parsed.blocks.cend(), [](const Block &b) {
            return b.type == BlockType::TaskBoard;
        });
        QVERIFY(boardIt != parsed.blocks.cend());
        QCOMPARE(boardIt->boardColumns.size(), 2);
        QCOMPARE(boardIt->boardColumns[0].title, QStringLiteral("To Do"));
        QCOMPARE(boardIt->boardColumns[0].cards.size(), 2);
        QCOMPARE(boardIt->boardColumns[0].cards[0].title, QStringLiteral("Polish drag indicator"));
        QCOMPARE(boardIt->boardColumns[0].cards[0].priority, QStringLiteral("high"));
        QCOMPARE(boardIt->boardColumns[0].cards[0].dueDate, QStringLiteral("2027-01-15"));
        QVERIFY(boardIt->boardColumns[0].cards[0].tags.contains(QStringLiteral("ux")));
        QVERIFY(boardIt->boardColumns[1].cards[0].completed);

        // Serialize and re-parse -> structural round-trip invariance
        const QString serialized = MarkdownCodec::serialize(parsed.metadata, parsed.blocks);
        const ParsedNote reparsed = MarkdownCodec::parse(serialized);

        QCOMPARE(reparsed.metadata.title, parsed.metadata.title);
        QCOMPARE(reparsed.metadata.pinned, parsed.metadata.pinned);
        QCOMPARE(reparsed.metadata.allTags(), parsed.metadata.allTags());
        QCOMPARE(reparsed.blocks.size(), parsed.blocks.size());

        for (int i = 0; i < parsed.blocks.size(); ++i) {
            QCOMPARE(reparsed.blocks[i].type, parsed.blocks[i].type);
            QCOMPARE(reparsed.blocks[i].dropCap, parsed.blocks[i].dropCap);
            QCOMPARE(reparsed.blocks[i].checked, parsed.blocks[i].checked);
            QCOMPARE(reparsed.blocks[i].indentLevel, parsed.blocks[i].indentLevel);
            QCOMPARE(reparsed.blocks[i].imagePath, parsed.blocks[i].imagePath);
            QCOMPARE(reparsed.blocks[i].imageWidthPercent, parsed.blocks[i].imageWidthPercent);
            QCOMPARE(reparsed.blocks[i].imageAlign, parsed.blocks[i].imageAlign);
            QCOMPARE(reparsed.blocks[i].codeLanguage, parsed.blocks[i].codeLanguage);
            if (parsed.blocks[i].type == BlockType::TaskBoard) {
                QCOMPARE(reparsed.blocks[i].boardColumns.size(), parsed.blocks[i].boardColumns.size());
                for (int c = 0; c < parsed.blocks[i].boardColumns.size(); ++c) {
                    QCOMPARE(reparsed.blocks[i].boardColumns[c].title, parsed.blocks[i].boardColumns[c].title);
                    QCOMPARE(reparsed.blocks[i].boardColumns[c].cards.size(), parsed.blocks[i].boardColumns[c].cards.size());
                }
            } else {
                QCOMPARE(reparsed.blocks[i].markdownText, parsed.blocks[i].markdownText);
            }
        }
    }

    void testReferenceBase64ImageSupport()
    {
        const QString source = QStringLiteral(R"(
![Tiny Pixel][img-1]

[img-1]: data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==
)");

        const ParsedNote parsed = MarkdownCodec::parse(source, QStringLiteral("Embedded"));
        QCOMPARE(parsed.blocks.size(), 1);
        QCOMPARE(parsed.blocks[0].type, BlockType::Image);
        QCOMPARE(parsed.blocks[0].imageCaption, QStringLiteral("Tiny Pixel"));
        QVERIFY(parsed.blocks[0].imagePath.startsWith(QStringLiteral("data:image/png;base64,")));
    }

    void testInlineTagExtractionSkipsCodeAndUrls()
    {
        const QString text = QStringLiteral(
            "Check #work/q4 and `#not-a-tag` and [link](https://example.com/#anchor) plus #Design!");
        const QStringList tags = MarkdownCodec::extractInlineTags(text);
        QCOMPARE(tags, QStringList({QStringLiteral("work/q4"), QStringLiteral("design")}));
    }

    void testEmptyDocumentProducesSingleParagraph()
    {
        const ParsedNote parsed = MarkdownCodec::parse(QString(), QStringLiteral("Blank"));
        QCOMPARE(parsed.metadata.title, QStringLiteral("Blank"));
        QCOMPARE(parsed.blocks.size(), 1);
        QCOMPARE(parsed.blocks[0].type, BlockType::Paragraph);
    }

    void testTableRoundTrip()
    {
        const QString source = QStringLiteral(
            "| Name | Role |\n"
            "| --- | --- |\n"
            "| Alice | Engineer |\n"
            "| Bob | Designer |\n");

        const ParsedNote parsed = MarkdownCodec::parse(source, QStringLiteral("Team"));
        QCOMPARE(parsed.blocks.size(), 1);
        QCOMPARE(parsed.blocks[0].type, BlockType::Table);
        QCOMPARE(parsed.blocks[0].tableRows.size(), 3);
        QCOMPARE(parsed.blocks[0].tableRows[0], QStringList({QStringLiteral("Name"), QStringLiteral("Role")}));
        QCOMPARE(parsed.blocks[0].tableRows[2], QStringList({QStringLiteral("Bob"), QStringLiteral("Designer")}));

        const QString serialized = MarkdownCodec::serialize(parsed.metadata, parsed.blocks);
        const ParsedNote reparsed = MarkdownCodec::parse(serialized, QStringLiteral("Team"));
        QCOMPARE(reparsed.blocks.size(), 1);
        QCOMPARE(reparsed.blocks[0].type, BlockType::Table);
        QCOMPARE(reparsed.blocks[0].tableRows, parsed.blocks[0].tableRows);
    }
};

QTEST_MAIN(TestMarkdownCodec)
#include "test_markdown_codec.moc"
