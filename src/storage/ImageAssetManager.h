#pragma once

#include <QObject>
#include <QString>

namespace notes {

class VaultManager;

class ImageAssetManager : public QObject
{
    Q_OBJECT

public:
    explicit ImageAssetManager(VaultManager *vault, QObject *parent = nullptr);

    // Copy an image file (file:// URL or local path) into <vault>/assets/ with SHA-256 deduplication.
    Q_INVOKABLE QString importImageFile(const QString &fileUrlOrPath) const;

    // Save current clipboard image as PNG into <vault>/assets/ and return relative path ("assets/...").
    Q_INVOKABLE QString importClipboardImage() const;

    Q_INVOKABLE bool clipboardHasImage() const;

    // Resolve stored markdown image path ("assets/...", "data:image/...", or URL) into a QML Image source URL.
    Q_INVOKABLE QString resolveImageUrl(const QString &imagePath) const;

    // Convert all local assets/ image links in markdown into bottom reference-style Base64 Data URIs.
    Q_INVOKABLE QString exportSelfContainedMarkdown(const QString &markdown) const;

    // Export an existing note as a self-contained .md file to destinationUrlOrPath.
    Q_INVOKABLE bool exportNoteSelfContained(const QString &relPath, const QString &destinationUrlOrPath) const;

    // Remove unreferenced asset files inside <vault>/assets/. Returns count deleted.
    Q_INVOKABLE int removeOrphanAssets() const;

    static QString mimeTypeForExtension(const QString &ext);

private:
    static QString localPathFromUrlOrString(const QString &input);
    static QString sanitizeSlug(const QString &stem);

    VaultManager *m_vault = nullptr;
};

} // namespace notes
