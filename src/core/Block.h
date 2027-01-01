#pragma once

#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>
#include <cstdint>

namespace notes {

enum class BlockType {
    Paragraph = 0,
    Heading1,
    Heading2,
    Heading3,
    BulletList,
    NumberedList,
    Checklist,
    Quote,
    Code,
    Divider,
    Image,
    TaskBoard,
    Table
};

struct TaskCard {
    QString id;
    QString title;
    bool completed = false;
    QString priority; // "", "low", "medium", "high"
    QStringList tags;
    QString dueDate; // ISO YYYY-MM-DD (optional)

    bool operator==(const TaskCard &other) const = default;
};

struct TaskColumn {
    QString id;
    QString title;
    QVector<TaskCard> cards;

    bool operator==(const TaskColumn &other) const = default;
};

struct Block {
    uint64_t id = 0;
    BlockType type = BlockType::Paragraph;
    QString markdownText;

    // List & Checklist properties
    int indentLevel = 0; // 0..4
    int listIndex = 1;   // Display index for NumberedList
    bool checked = false;

    // Editorial Drop Cap (Paragraph only)
    bool dropCap = false;

    // Code block properties
    QString codeLanguage;

    // Image block properties
    QString imagePath;
    QString imageCaption;
    int imageWidthPercent = 100; // 20..100
    QString imageAlign = QStringLiteral("center"); // "left", "center", "wide", "full"

    // TaskBoard block payload
    QVector<TaskColumn> boardColumns;

    // Table block payload (row 0 = header row, rows 1..N = body rows)
    QVector<QStringList> tableRows;

    bool isTextBlock() const;
    bool isListBlock() const;

    static uint64_t nextBlockId();
    static Block makeDefault(BlockType type = BlockType::Paragraph);
};

struct NoteMetadata {
    QString title;
    QStringList tags;       // Tags declared in YAML frontmatter
    QStringList inlineTags; // Tags extracted from note body (#tag, #parent/child)
    bool pinned = false;
    QDateTime createdAt;
    QDateTime updatedAt;
    QMap<QString, QString> extraFrontmatter; // Preserve unknown YAML key/values

    QStringList allTags() const;
    bool hasFrontmatterData() const;
};

struct ParsedNote {
    NoteMetadata metadata;
    QVector<Block> blocks;
    QString plainText; // Stripped plain text for FTS5 indexing and excerpts
    QString firstImagePath;
};

QString blockTypeToString(BlockType type);
BlockType blockTypeFromString(const QString &str);

} // namespace notes
