#pragma once

#include "core/Block.h"

#include <QString>
#include <QStringList>
#include <QStringView>

namespace notes {

class MarkdownCodec
{
public:
    // Parse a full Markdown document (optional YAML frontmatter + body) into blocks & metadata.
    static ParsedNote parse(QStringView markdown, const QString &fallbackTitle = QString());

    // Serialize NoteMetadata and Blocks back into clean, deterministic plain-text Markdown.
    static QString serialize(const NoteMetadata &metadata, const QVector<Block> &blocks);

    // Parse & serialize TaskBoard fenced content ("## Column\n- [ ] Card #tag !high ^2026-01-10").
    static QVector<TaskColumn> parseTaskBoard(QStringView content);
    static QString serializeTaskBoard(const QVector<TaskColumn> &columns);

    // Extract inline #tags and #nested/tags from a markdown string (skipping inline code & URLs).
    static QStringList extractInlineTags(QStringView text);

    // Build a clean short excerpt (single line, no Markdown markers) from parsed blocks.
    static QString buildExcerpt(const QVector<Block> &blocks, int maxChars = 160);

    // Strip basic inline Markdown markers for plain-text search indexing.
    static QString stripInlineMarkdown(QStringView markdown);
};

} // namespace notes
