#include "storage/ImageAssetManager.h"

#include "storage/VaultManager.h"

#include <QBuffer>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QMimeData>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QUrl>

namespace notes {

ImageAssetManager::ImageAssetManager(VaultManager *vault, QObject *parent)
    : QObject(parent)
    , m_vault(vault)
{
}

QString ImageAssetManager::localPathFromUrlOrString(const QString &input)
{
    const QString trimmed = input.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        return QUrl(trimmed).toLocalFile();
    }
    return trimmed;
}

QString ImageAssetManager::sanitizeSlug(const QString &stem)
{
    QString s = stem.toLower();
    static const QRegularExpression nonSlug(QStringLiteral(R"([^a-z0-9_-]+)"));
    s.replace(nonSlug, QStringLiteral("-"));
    s.remove(QRegularExpression(QStringLiteral(R"(^-+|-+$)")));
    if (s.isEmpty()) {
        return QStringLiteral("image");
    }
    return s.left(32);
}

QString ImageAssetManager::mimeTypeForExtension(const QString &ext)
{
    const QString e = ext.toLower();
    if (e == QLatin1String("png"))  return QStringLiteral("image/png");
    if (e == QLatin1String("jpg") || e == QLatin1String("jpeg")) return QStringLiteral("image/jpeg");
    if (e == QLatin1String("webp")) return QStringLiteral("image/webp");
    if (e == QLatin1String("gif"))  return QStringLiteral("image/gif");
    if (e == QLatin1String("svg"))  return QStringLiteral("image/svg+xml");
    if (e == QLatin1String("bmp"))  return QStringLiteral("image/bmp");
    return QStringLiteral("application/octet-stream");
}

QString ImageAssetManager::importImageFile(const QString &fileUrlOrPath) const
{
    if (!m_vault || m_vault->vaultPath().isEmpty()) {
        return {};
    }

    const QString srcPath = localPathFromUrlOrString(fileUrlOrPath);
    QFile srcFile(srcPath);
    if (!srcFile.exists() || !srcFile.open(QIODevice::ReadOnly)) {
        return {};
    }

    const QByteArray bytes = srcFile.readAll();
    if (bytes.isEmpty()) {
        return {};
    }

    const QFileInfo fi(srcPath);
    QString ext = fi.suffix().toLower();
    if (ext.isEmpty()) {
        ext = QStringLiteral("png");
    }

    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex().left(8));
    const QString fileName = QStringLiteral("%1-%2.%3").arg(sanitizeSlug(fi.completeBaseName()), hash, ext);

    QDir assetsDir(m_vault->assetsPath());
    if (!assetsDir.exists()) {
        QDir().mkpath(assetsDir.absolutePath());
    }

    const QString destAbs = assetsDir.filePath(fileName);
    if (!QFileInfo::exists(destAbs)) {
        QSaveFile out(destAbs);
        if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit()) {
            return {};
        }
    }

    return QStringLiteral("assets/") + fileName;
}

bool ImageAssetManager::clipboardHasImage() const
{
    const QClipboard *cb = QGuiApplication::clipboard();
    if (!cb) return false;
    const QMimeData *mime = cb->mimeData();
    return mime && mime->hasImage();
}

QString ImageAssetManager::importClipboardImage() const
{
    if (!m_vault || m_vault->vaultPath().isEmpty()) {
        return {};
    }

    const QClipboard *cb = QGuiApplication::clipboard();
    if (!cb) return {};

    const QImage img = cb->image();
    if (img.isNull()) {
        return {};
    }

    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    buffer.open(QIODevice::WriteOnly);
    if (!img.save(&buffer, "PNG")) {
        return {};
    }

    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(pngBytes, QCryptographicHash::Sha256).toHex().left(8));
    const QString fileName = QStringLiteral("paste-%1.png").arg(hash);

    QDir assetsDir(m_vault->assetsPath());
    if (!assetsDir.exists()) {
        QDir().mkpath(assetsDir.absolutePath());
    }

    const QString destAbs = assetsDir.filePath(fileName);
    if (!QFileInfo::exists(destAbs)) {
        QSaveFile out(destAbs);
        if (!out.open(QIODevice::WriteOnly) || out.write(pngBytes) != pngBytes.size() || !out.commit()) {
            return {};
        }
    }

    return QStringLiteral("assets/") + fileName;
}

QString ImageAssetManager::resolveImageUrl(const QString &imagePath) const
{
    const QString trimmed = imagePath.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    if (trimmed.startsWith(QStringLiteral("data:image/"), Qt::CaseInsensitive)
        || trimmed.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive)
        || trimmed.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)
        || trimmed.startsWith(QStringLiteral("image://"), Qt::CaseInsensitive)) {
        return trimmed;
    }
    return QStringLiteral("image://notes-asset/") + trimmed;
}

QString ImageAssetManager::exportSelfContainedMarkdown(const QString &markdown) const
{
    if (!m_vault || m_vault->vaultPath().isEmpty()) {
        return markdown;
    }

    static const QRegularExpression imgRe(QStringLiteral(R"(!\[([^\]]*)\]\(([^)\s]+)\))"));

    QString out;
    QStringList refDefs;
    QMap<QString, QString> pathToRefId;
    int nextId = 1;
    qsizetype lastPos = 0;

    auto it = imgRe.globalMatch(markdown);
    while (it.hasNext()) {
        const auto m = it.next();
        out += markdown.mid(lastPos, m.capturedStart(0) - lastPos);
        lastPos = m.capturedEnd(0);

        const QString caption = m.captured(1);
        const QString target = m.captured(2);

        if (target.startsWith(QStringLiteral("data:"), Qt::CaseInsensitive)
            || target.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive)
            || target.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
            out += m.captured(0);
            continue;
        }

        const QString absPath = QDir(m_vault->vaultPath()).filePath(target);
        QFile f(absPath);
        if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
            out += m.captured(0);
            continue;
        }

        QString refId = pathToRefId.value(target);
        if (refId.isEmpty()) {
            refId = QStringLiteral("img-%1").arg(nextId++);
            pathToRefId.insert(target, refId);
            const QByteArray bytes = f.readAll();
            const QString mime = mimeTypeForExtension(QFileInfo(absPath).suffix());
            refDefs.append(QStringLiteral("[%1]: data:%2;base64,%3")
                               .arg(refId, mime, QString::fromLatin1(bytes.toBase64())));
        }

        out += QStringLiteral("![%1][%2]").arg(caption, refId);
    }

    out += markdown.mid(lastPos);

    if (!refDefs.isEmpty()) {
        if (!out.endsWith(QLatin1Char('\n'))) {
            out += QLatin1Char('\n');
        }
        out += QLatin1Char('\n') + refDefs.join(QLatin1Char('\n')) + QLatin1Char('\n');
    }

    return out;
}

bool ImageAssetManager::exportNoteSelfContained(const QString &relPath, const QString &destinationUrlOrPath) const
{
    if (!m_vault || relPath.isEmpty()) {
        return false;
    }

    const QString destPath = localPathFromUrlOrString(destinationUrlOrPath);
    if (destPath.isEmpty()) {
        return false;
    }

    const QString raw = m_vault->readRawMarkdown(relPath);
    const QString exported = exportSelfContainedMarkdown(raw);

    QSaveFile out(destPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    const QByteArray bytes = exported.toUtf8();
    return out.write(bytes) == bytes.size() && out.commit();
}

int ImageAssetManager::removeOrphanAssets() const
{
    if (!m_vault || m_vault->vaultPath().isEmpty()) {
        return 0;
    }

    QSet<QString> referencedFiles;
    static const QRegularExpression assetRefRe(QStringLiteral(R"(assets/([^)\s"'<>]+))"));

    QDirIterator mdIt(m_vault->vaultPath(), QStringList{QStringLiteral("*.md")}, QDir::Files, QDirIterator::Subdirectories);
    while (mdIt.hasNext()) {
        QFile f(mdIt.next());
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QString content = QString::fromUtf8(f.readAll());
            auto mIt = assetRefRe.globalMatch(content);
            while (mIt.hasNext()) {
                referencedFiles.insert(mIt.next().captured(1));
            }
        }
    }

    int removed = 0;
    QDir assetsDir(m_vault->assetsPath());
    for (const QFileInfo &fi : assetsDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot)) {
        if (!referencedFiles.contains(fi.fileName())) {
            bool ok = QFile::moveToTrash(fi.absoluteFilePath());
            if (!ok) ok = QFile::remove(fi.absoluteFilePath());
            if (ok) ++removed;
        }
    }
    return removed;
}

} // namespace notes
