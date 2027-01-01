#include "core/Block.h"

#include <QSet>
#include <QUuid>
#include <atomic>

namespace notes {

namespace {
std::atomic<uint64_t> g_blockIdCounter{1};
}

bool Block::isTextBlock() const
{
    switch (type) {
    case BlockType::Paragraph:
    case BlockType::Heading1:
    case BlockType::Heading2:
    case BlockType::Heading3:
    case BlockType::BulletList:
    case BlockType::NumberedList:
    case BlockType::Checklist:
    case BlockType::Quote:
    case BlockType::Code:
        return true;
    case BlockType::Divider:
    case BlockType::Image:
    case BlockType::TaskBoard:
    case BlockType::Table:
        return false;
    }
    return false;
}

bool Block::isListBlock() const
{
    return type == BlockType::BulletList
        || type == BlockType::NumberedList
        || type == BlockType::Checklist;
}

uint64_t Block::nextBlockId()
{
    return g_blockIdCounter.fetch_add(1, std::memory_order_relaxed);
}

Block Block::makeDefault(BlockType type)
{
    Block block;
    block.id = nextBlockId();
    block.type = type;

    if (type == BlockType::TaskBoard) {
        auto makeCol = [](const QString &title) {
            TaskColumn col;
            col.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            col.title = title;
            return col;
        };
        block.boardColumns = {
            makeCol(QStringLiteral("To Do")),
            makeCol(QStringLiteral("In Progress")),
            makeCol(QStringLiteral("Done"))
        };
    } else if (type == BlockType::Table) {
        block.tableRows = {
            {QStringLiteral("Column 1"), QStringLiteral("Column 2")},
            {QStringLiteral(""), QStringLiteral("")}
        };
    }

    return block;
}

QStringList NoteMetadata::allTags() const
{
    QStringList merged;
    QSet<QString> seen;

    auto addNormalized = [&](const QString &raw) {
        QString cleaned = raw.trimmed();
        while (cleaned.startsWith(QLatin1Char('#'))) {
            cleaned.remove(0, 1);
        }
        while (cleaned.startsWith(QLatin1Char('/'))) {
            cleaned.remove(0, 1);
        }
        while (cleaned.endsWith(QLatin1Char('/'))) {
            cleaned.chop(1);
        }
        cleaned = cleaned.toLower();
        if (!cleaned.isEmpty() && !seen.contains(cleaned)) {
            seen.insert(cleaned);
            merged.append(cleaned);
        }
    };

    for (const QString &t : tags) {
        addNormalized(t);
    }
    for (const QString &t : inlineTags) {
        addNormalized(t);
    }
    return merged;
}

bool NoteMetadata::hasFrontmatterData() const
{
    return !title.trimmed().isEmpty()
        || !tags.isEmpty()
        || pinned
        || createdAt.isValid()
        || updatedAt.isValid()
        || !extraFrontmatter.isEmpty();
}

QString blockTypeToString(BlockType type)
{
    switch (type) {
    case BlockType::Paragraph:    return QStringLiteral("paragraph");
    case BlockType::Heading1:     return QStringLiteral("heading1");
    case BlockType::Heading2:     return QStringLiteral("heading2");
    case BlockType::Heading3:     return QStringLiteral("heading3");
    case BlockType::BulletList:   return QStringLiteral("bulletList");
    case BlockType::NumberedList: return QStringLiteral("numberedList");
    case BlockType::Checklist:    return QStringLiteral("checklist");
    case BlockType::Quote:        return QStringLiteral("quote");
    case BlockType::Code:         return QStringLiteral("code");
    case BlockType::Divider:      return QStringLiteral("divider");
    case BlockType::Image:        return QStringLiteral("image");
    case BlockType::TaskBoard:    return QStringLiteral("taskBoard");
    case BlockType::Table:        return QStringLiteral("table");
    }
    return QStringLiteral("paragraph");
}

BlockType blockTypeFromString(const QString &str)
{
    if (str == QLatin1String("heading1"))     return BlockType::Heading1;
    if (str == QLatin1String("heading2"))     return BlockType::Heading2;
    if (str == QLatin1String("heading3"))     return BlockType::Heading3;
    if (str == QLatin1String("bulletList"))   return BlockType::BulletList;
    if (str == QLatin1String("numberedList")) return BlockType::NumberedList;
    if (str == QLatin1String("checklist"))    return BlockType::Checklist;
    if (str == QLatin1String("quote"))        return BlockType::Quote;
    if (str == QLatin1String("code"))         return BlockType::Code;
    if (str == QLatin1String("divider"))      return BlockType::Divider;
    if (str == QLatin1String("image"))        return BlockType::Image;
    if (str == QLatin1String("taskBoard"))    return BlockType::TaskBoard;
    if (str == QLatin1String("table"))        return BlockType::Table;
    return BlockType::Paragraph;
}

} // namespace notes
