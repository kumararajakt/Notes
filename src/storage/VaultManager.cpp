#include "storage/VaultManager.h"

#include "core/MarkdownCodec.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

namespace notes {

VaultManager::VaultManager(QObject *parent)
    : QObject(parent)
{
    m_syncDebounce.setSingleShot(true);
    m_syncDebounce.setInterval(250);
    connect(&m_syncDebounce, &QTimer::timeout, this, &VaultManager::performIncrementalSync);

    m_clearSuppressionTimer.setSingleShot(true);
    m_clearSuppressionTimer.setInterval(1200);
    connect(&m_clearSuppressionTimer, &QTimer::timeout, this, [this]() {
        m_recentlySavedAbsPaths.clear();
    });

    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &VaultManager::onWatchedPathChanged);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &VaultManager::onWatchedPathChanged);
}

QString VaultManager::defaultVaultPath()
{
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return QDir(docs.isEmpty() ? QDir::homePath() : docs).filePath(QStringLiteral("Notes"));
}

bool VaultManager::isIgnoredDirectoryName(const QString &dirName)
{
    return dirName.startsWith(QLatin1Char('.'))
        || dirName.compare(QLatin1String("assets"), Qt::CaseInsensitive) == 0;
}

QString VaultManager::vaultName() const
{
    if (m_vaultPath.isEmpty()) {
        return QStringLiteral("Notes");
    }
    return QFileInfo(m_vaultPath).fileName();
}

QString VaultManager::assetsPath() const
{
    return QDir(m_vaultPath).filePath(QStringLiteral("assets"));
}

QString VaultManager::absolutePathForNote(const QString &relPath) const
{
    return QDir(m_vaultPath).filePath(relPath);
}

bool VaultManager::openVault(const QString &path)
{
    const QString cleanPath = QDir::cleanPath(path);
    if (cleanPath.isEmpty()) {
        return false;
    }

    QDir rootDir(cleanPath);
    if (!rootDir.exists() && !QDir().mkpath(cleanPath)) {
        emit errorOccurred(QStringLiteral("Failed to create vault directory: %1").arg(cleanPath));
        return false;
    }

    // Ensure hidden metadata & assets directories exist
    rootDir.mkpath(QStringLiteral(".notes"));
    rootDir.mkpath(QStringLiteral("assets"));

    const QString dbPath = rootDir.filePath(QStringLiteral(".notes/index.sqlite"));
    if (!m_index.open(dbPath)) {
        emit errorOccurred(QStringLiteral("Failed to open index database: %1").arg(dbPath));
        return false;
    }

    m_vaultPath = cleanPath;

    rescanVault();
    rebuildWatcher();

    emit vaultChanged();
    return true;
}

QStringList VaultManager::listFolders() const
{
    QStringList folders;
    if (m_vaultPath.isEmpty()) {
        return folders;
    }

    QDir root(m_vaultPath);
    QDirIterator it(m_vaultPath, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString absDir = it.next();
        const QString rel = QDir::cleanPath(root.relativeFilePath(absDir));
        const QStringList parts = rel.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        bool ignored = false;
        for (const QString &p : parts) {
            if (isIgnoredDirectoryName(p)) {
                ignored = true;
                break;
            }
        }
        if (!ignored && !rel.isEmpty() && rel != QLatin1String(".")) {
            folders.append(rel);
        }
    }
    folders.sort(Qt::CaseInsensitive);
    return folders;
}

void VaultManager::rescanVault()
{
    if (m_vaultPath.isEmpty() || !m_index.isOpen()) {
        return;
    }

    performIncrementalSync();
}

void VaultManager::performIncrementalSync()
{
    if (m_vaultPath.isEmpty() || !m_index.isOpen()) {
        return;
    }

    const QHash<QString, FileStamp> knownStamps = m_index.storedStamps();
    QSet<QString> existingRelPaths;
    QStringList changedRelPaths;

    QDir root(m_vaultPath);
    QDirIterator it(m_vaultPath, QStringList{QStringLiteral("*.md")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString absPath = it.next();
        const QString rel = QDir::cleanPath(root.relativeFilePath(absPath));
        const QStringList parts = rel.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        bool ignored = false;
        for (int i = 0; i + 1 < parts.size(); ++i) {
            if (isIgnoredDirectoryName(parts[i])) {
                ignored = true;
                break;
            }
        }
        if (ignored) {
            continue;
        }

        existingRelPaths.insert(rel);
        const QFileInfo fi(absPath);
        const FileStamp currentStamp{fi.lastModified().toMSecsSinceEpoch(), fi.size()};
        if (!knownStamps.contains(rel) || knownStamps.value(rel) != currentStamp) {
            changedRelPaths.append(rel);
        }
    }

    m_index.beginTransaction();
    for (const QString &rel : changedRelPaths) {
        indexSingleFile(rel);
    }
    m_index.removeMissingNotes(existingRelPaths);
    m_index.commitTransaction();

    m_stats = m_index.stats();
    rebuildWatcher();
    emit indexUpdated();

    for (const QString &rel : changedRelPaths) {
        const QString abs = absolutePathForNote(rel);
        if (!m_recentlySavedAbsPaths.contains(abs)) {
            emit noteExternallyModified(rel);
        }
    }
}

bool VaultManager::indexSingleFile(const QString &relPath)
{
    const QString absPath = absolutePathForNote(relPath);
    QFile file(absPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    const QFileInfo fi(absPath);
    const QString content = QString::fromUtf8(file.readAll());
    const ParsedNote parsed = MarkdownCodec::parse(content, fi.completeBaseName());

    IndexedNote row;
    row.relPath = relPath;
    const int slash = relPath.lastIndexOf(QLatin1Char('/'));
    row.folder = (slash > 0) ? relPath.left(slash) : QString();
    row.title = parsed.metadata.title;
    row.excerpt = MarkdownCodec::buildExcerpt(parsed.blocks);
    row.body = parsed.plainText;
    row.tags = parsed.metadata.allTags();
    row.pinned = parsed.metadata.pinned;
    row.createdAt = parsed.metadata.createdAt.isValid() ? parsed.metadata.createdAt : fi.birthTime().toUTC();
    if (!row.createdAt.isValid()) {
        row.createdAt = fi.lastModified().toUTC();
    }
    row.updatedAt = parsed.metadata.updatedAt.isValid() ? parsed.metadata.updatedAt : fi.lastModified().toUTC();
    row.mtimeMs = fi.lastModified().toMSecsSinceEpoch();
    row.sizeBytes = fi.size();
    row.thumbPath = parsed.firstImagePath;

    return m_index.upsertNote(row);
}

void VaultManager::rebuildWatcher()
{
    if (!m_watcher.directories().isEmpty()) {
        m_watcher.removePaths(m_watcher.directories());
    }
    if (!m_watcher.files().isEmpty()) {
        m_watcher.removePaths(m_watcher.files());
    }
    if (m_vaultPath.isEmpty()) {
        return;
    }

    QStringList dirsToWatch;
    dirsToWatch.append(m_vaultPath);
    for (const QString &relFolder : listFolders()) {
        dirsToWatch.append(QDir(m_vaultPath).filePath(relFolder));
    }
    m_watcher.addPaths(dirsToWatch);
}

void VaultManager::onWatchedPathChanged(const QString &path)
{
    if (m_recentlySavedAbsPaths.contains(path)) {
        return;
    }
    m_syncDebounce.start();
}

QString VaultManager::sanitizeFilename(const QString &name)
{
    QString clean = name.trimmed();
    static const QRegularExpression invalidChars(QStringLiteral(R"([\\/:*?"<>|\x00-\x1F])"));
    clean.replace(invalidChars, QStringLiteral("-"));
    clean = clean.simplified();
    if (clean.isEmpty() || clean == QLatin1String(".") || clean == QLatin1String("..")) {
        return QStringLiteral("Untitled");
    }
    return clean;
}

QString VaultManager::uniqueNoteRelPath(const QString &folder, const QString &baseTitle) const
{
    const QString stem = sanitizeFilename(baseTitle.isEmpty() ? QStringLiteral("Untitled Note") : baseTitle);
    const QString prefix = folder.isEmpty() ? QString() : (folder + QLatin1Char('/'));

    QString candidate = prefix + stem + QStringLiteral(".md");
    int suffix = 2;
    while (QFileInfo::exists(absolutePathForNote(candidate))) {
        candidate = prefix + stem + QStringLiteral(" %1.md").arg(suffix++);
    }
    return candidate;
}

QString VaultManager::createFolder(const QString &parentFolder, const QString &name)
{
    if (m_vaultPath.isEmpty()) {
        return {};
    }

    const QString safeName = sanitizeFilename(name);
    if (isIgnoredDirectoryName(safeName)) {
        emit errorOccurred(QStringLiteral("Folder name '%1' is reserved.").arg(safeName));
        return {};
    }

    const QString relPath = parentFolder.isEmpty() ? safeName : (parentFolder + QLatin1Char('/') + safeName);
    if (!QDir(m_vaultPath).mkpath(relPath)) {
        emit errorOccurred(QStringLiteral("Could not create folder '%1'.").arg(relPath));
        return {};
    }

    rebuildWatcher();
    emit indexUpdated();
    return relPath;
}

bool VaultManager::renameFolder(const QString &relFolderPath, const QString &newName)
{
    if (m_vaultPath.isEmpty() || relFolderPath.isEmpty()) {
        return false;
    }

    const QString safeName = sanitizeFilename(newName);
    if (isIgnoredDirectoryName(safeName)) {
        emit errorOccurred(QStringLiteral("Folder name '%1' is reserved.").arg(safeName));
        return false;
    }

    const int slash = relFolderPath.lastIndexOf(QLatin1Char('/'));
    const QString parent = (slash > 0) ? relFolderPath.left(slash) : QString();
    const QString newRelPath = parent.isEmpty() ? safeName : (parent + QLatin1Char('/') + safeName);
    if (newRelPath == relFolderPath) {
        return true;
    }

    QDir root(m_vaultPath);
    if (QFileInfo::exists(root.filePath(newRelPath))) {
        emit errorOccurred(QStringLiteral("A folder named '%1' already exists.").arg(safeName));
        return false;
    }

    if (!root.rename(relFolderPath, newRelPath)) {
        emit errorOccurred(QStringLiteral("Failed to rename folder '%1'.").arg(relFolderPath));
        return false;
    }

    performIncrementalSync();
    return true;
}

bool VaultManager::moveFolder(const QString &relFolderPath, const QString &targetParentFolder)
{
    if (m_vaultPath.isEmpty() || relFolderPath.isEmpty()) {
        return false;
    }
    if (targetParentFolder == relFolderPath
        || targetParentFolder.startsWith(relFolderPath + QLatin1Char('/'))) {
        return false; // Prevent moving a folder into itself
    }

    const QString leaf = QFileInfo(relFolderPath).fileName();
    const QString newRelPath = targetParentFolder.isEmpty() ? leaf : (targetParentFolder + QLatin1Char('/') + leaf);
    if (newRelPath == relFolderPath) {
        return true;
    }

    QDir root(m_vaultPath);
    if (!targetParentFolder.isEmpty()) {
        root.mkpath(targetParentFolder);
    }
    if (QFileInfo::exists(root.filePath(newRelPath))) {
        emit errorOccurred(QStringLiteral("Destination folder '%1' already exists.").arg(newRelPath));
        return false;
    }
    if (!root.rename(relFolderPath, newRelPath)) {
        return false;
    }

    performIncrementalSync();
    return true;
}

bool VaultManager::deleteFolder(const QString &relFolderPath)
{
    if (m_vaultPath.isEmpty() || relFolderPath.isEmpty()) {
        return false;
    }

    const QString absPath = QDir(m_vaultPath).filePath(relFolderPath);
    bool removed = QFile::moveToTrash(absPath);
    if (!removed) {
        removed = QDir(absPath).removeRecursively();
    }
    if (removed) {
        performIncrementalSync();
    }
    return removed;
}

QString VaultManager::createNote(const QString &folder, const QString &title)
{
    if (m_vaultPath.isEmpty()) {
        return {};
    }

    if (!folder.isEmpty()) {
        QDir(m_vaultPath).mkpath(folder);
    }

    const QString resolvedTitle = title.trimmed().isEmpty() ? QStringLiteral("Untitled Note") : title.trimmed();
    const QString relPath = uniqueNoteRelPath(folder, resolvedTitle);

    NoteMetadata meta;
    meta.title = resolvedTitle;
    meta.createdAt = QDateTime::currentDateTimeUtc();
    meta.updatedAt = meta.createdAt;

    QVector<Block> blocks;
    Block p = Block::makeDefault(BlockType::Paragraph);
    blocks.append(p);

    if (!saveNote(relPath, meta, blocks)) {
        return {};
    }

    emit noteCreated(relPath);
    return relPath;
}

QString VaultManager::importExternalMarkdownFile(const QString &fileUrlOrPath, const QString &targetFolder)
{
    if (m_vaultPath.isEmpty()) {
        return {};
    }

    QString srcPath = fileUrlOrPath.trimmed();
    if (srcPath.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        srcPath = QUrl(srcPath).toLocalFile();
    }

    QFile src(srcPath);
    if (!src.exists() || !src.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }

    const QString content = QString::fromUtf8(src.readAll());
    const QFileInfo fi(srcPath);
    if (!targetFolder.isEmpty()) {
        QDir(m_vaultPath).mkpath(targetFolder);
    }

    const QString relPath = uniqueNoteRelPath(targetFolder, fi.completeBaseName());
    if (!saveRawMarkdown(relPath, content)) {
        return {};
    }

    emit noteCreated(relPath);
    return relPath;
}

QString VaultManager::readRawMarkdown(const QString &relPath) const
{
    if (m_vaultPath.isEmpty() || relPath.isEmpty()) {
        return {};
    }
    QFile f(absolutePathForNote(relPath));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(f.readAll());
}

ParsedNote VaultManager::loadNote(const QString &relPath) const
{
    const QFileInfo fi(absolutePathForNote(relPath));
    return MarkdownCodec::parse(readRawMarkdown(relPath), fi.completeBaseName());
}

bool VaultManager::saveRawMarkdown(const QString &relPath, const QString &markdown)
{
    if (m_vaultPath.isEmpty() || relPath.isEmpty()) {
        return false;
    }

    const QString absPath = absolutePathForNote(relPath);
    const QFileInfo fi(absPath);
    if (!fi.dir().exists() && !QDir().mkpath(fi.dir().absolutePath())) {
        return false;
    }

    m_recentlySavedAbsPaths.insert(absPath);
    m_recentlySavedAbsPaths.insert(fi.dir().absolutePath());
    m_clearSuppressionTimer.start();

    QSaveFile file(absPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit errorOccurred(QStringLiteral("Unable to open '%1' for writing.").arg(relPath));
        return false;
    }

    const QByteArray bytes = markdown.toUtf8();
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        emit errorOccurred(QStringLiteral("Failed to save '%1'.").arg(relPath));
        return false;
    }

    m_index.beginTransaction();
    indexSingleFile(relPath);
    m_index.commitTransaction();
    m_stats = m_index.stats();
    emit indexUpdated();
    return true;
}

bool VaultManager::saveNote(const QString &relPath, const NoteMetadata &metadata, const QVector<Block> &blocks)
{
    NoteMetadata updatedMeta = metadata;
    if (!updatedMeta.createdAt.isValid()) {
        updatedMeta.createdAt = QDateTime::currentDateTimeUtc();
    }
    updatedMeta.updatedAt = QDateTime::currentDateTimeUtc();

    const QString markdown = MarkdownCodec::serialize(updatedMeta, blocks);
    return saveRawMarkdown(relPath, markdown);
}

QString VaultManager::moveNote(const QString &relPath, const QString &targetFolder)
{
    if (m_vaultPath.isEmpty() || relPath.isEmpty()) {
        return {};
    }

    const QFileInfo srcFi(absolutePathForNote(relPath));
    if (!srcFi.exists()) {
        return {};
    }

    const int slash = relPath.lastIndexOf(QLatin1Char('/'));
    const QString currentFolder = (slash > 0) ? relPath.left(slash) : QString();
    if (currentFolder == targetFolder) {
        return relPath;
    }

    if (!targetFolder.isEmpty()) {
        QDir(m_vaultPath).mkpath(targetFolder);
    }

    const QString newRelPath = uniqueNoteRelPath(targetFolder, srcFi.completeBaseName());
    const QString absSrc = absolutePathForNote(relPath);
    const QString absDst = absolutePathForNote(newRelPath);

    m_recentlySavedAbsPaths.insert(absSrc);
    m_recentlySavedAbsPaths.insert(absDst);
    m_clearSuppressionTimer.start();

    if (!QFile::rename(absSrc, absDst)) {
        emit errorOccurred(QStringLiteral("Failed to move note '%1'.").arg(relPath));
        return {};
    }

    m_index.beginTransaction();
    m_index.removeNote(relPath);
    indexSingleFile(newRelPath);
    m_index.commitTransaction();
    m_stats = m_index.stats();

    emit indexUpdated();
    emit noteMoved(relPath, newRelPath);
    return newRelPath;
}

bool VaultManager::deleteNote(const QString &relPath)
{
    if (m_vaultPath.isEmpty() || relPath.isEmpty()) {
        return false;
    }

    const QString absPath = absolutePathForNote(relPath);
    m_recentlySavedAbsPaths.insert(absPath);
    m_clearSuppressionTimer.start();

    bool ok = QFile::moveToTrash(absPath);
    if (!ok) {
        ok = QFile::remove(absPath);
    }
    if (!ok) {
        return false;
    }

    m_index.beginTransaction();
    m_index.removeNote(relPath);
    m_index.commitTransaction();
    m_stats = m_index.stats();

    emit indexUpdated();
    emit noteDeleted(relPath);
    return true;
}

bool VaultManager::togglePinNote(const QString &relPath)
{
    ParsedNote parsed = loadNote(relPath);
    parsed.metadata.pinned = !parsed.metadata.pinned;
    return saveNote(relPath, parsed.metadata, parsed.blocks);
}

bool VaultManager::addTagToNote(const QString &relPath, const QString &tag)
{
    QString clean = tag.trimmed();
    while (clean.startsWith(QLatin1Char('#'))) {
        clean.remove(0, 1);
    }
    clean = clean.toLower();
    if (clean.isEmpty()) {
        return false;
    }

    ParsedNote parsed = loadNote(relPath);
    for (const QString &existing : parsed.metadata.tags) {
        if (existing.compare(clean, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    parsed.metadata.tags.append(clean);
    return saveNote(relPath, parsed.metadata, parsed.blocks);
}

bool VaultManager::removeTagFromNote(const QString &relPath, const QString &tag)
{
    const QString clean = tag.trimmed().toLower();
    ParsedNote parsed = loadNote(relPath);

    bool changed = false;
    for (int i = parsed.metadata.tags.size() - 1; i >= 0; --i) {
        if (parsed.metadata.tags[i].compare(clean, Qt::CaseInsensitive) == 0) {
            parsed.metadata.tags.removeAt(i);
            changed = true;
        }
    }
    return changed ? saveNote(relPath, parsed.metadata, parsed.blocks) : true;
}

QVariantList VaultManager::searchQuick(const QString &query, int limit) const
{
    QVariantList out;
    if (!m_index.isOpen()) {
        return out;
    }

    NoteFilter filter;
    filter.searchQuery = query.trimmed();
    filter.sortOrder = NoteSortOrder::UpdatedDesc;

    const QVector<IndexedNote> found = m_index.queryNotes(filter);
    const int n = std::min(static_cast<int>(found.size()), std::max(1, limit));
    for (int i = 0; i < n; ++i) {
        const IndexedNote &item = found[i];
        out.append(QVariantMap{
            {QStringLiteral("relPath"), item.relPath},
            {QStringLiteral("folder"), item.folder},
            {QStringLiteral("title"), item.title},
            {QStringLiteral("excerpt"), item.excerpt},
            {QStringLiteral("tags"), item.tags},
            {QStringLiteral("pinned"), item.pinned}
        });
    }
    return out;
}

} // namespace notes
