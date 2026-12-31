#include "storage/AsyncImageProvider.h"

#include "storage/VaultManager.h"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QRunnable>
#include <QThreadPool>

namespace notes {

namespace {

class AssetImageResponse : public QQuickImageResponse, public QRunnable
{
public:
    AssetImageResponse(QString absPath,
                       QString cacheKey,
                       QSize requestedSize,
                       QMutex *cacheMutex,
                       QCache<QString, QImage> *cache)
        : m_absPath(std::move(absPath))
        , m_cacheKey(std::move(cacheKey))
        , m_requestedSize(requestedSize)
        , m_cacheMutex(cacheMutex)
        , m_cache(cache)
    {
        setAutoDelete(false);
    }

    void run() override
    {
        // Fast path: check LRU cache
        {
            QMutexLocker lock(m_cacheMutex);
            if (const QImage *cached = m_cache->object(m_cacheKey)) {
                m_image = *cached;
                emit finished();
                return;
            }
        }

        if (!QFileInfo::exists(m_absPath)) {
            m_error = QStringLiteral("Image file not found: %1").arg(m_absPath);
            emit finished();
            return;
        }

        QImageReader reader(m_absPath);
        reader.setAutoTransform(true);
        if (m_requestedSize.isValid() && m_requestedSize.width() > 0 && m_requestedSize.height() > 0) {
            const QSize orig = reader.size();
            if (orig.isValid() && (orig.width() > m_requestedSize.width() || orig.height() > m_requestedSize.height())) {
                reader.setScaledSize(orig.scaled(m_requestedSize, Qt::KeepAspectRatio));
            }
        }

        QImage decoded = reader.read();
        if (decoded.isNull()) {
            m_error = reader.errorString();
            emit finished();
            return;
        }

        m_image = decoded;
        const int costKb = std::max(1, static_cast<int>(decoded.sizeInBytes() / 1024));
        {
            QMutexLocker lock(m_cacheMutex);
            m_cache->insert(m_cacheKey, new QImage(decoded), costKb);
        }

        emit finished();
    }

    QQuickTextureFactory *textureFactory() const override
    {
        return m_image.isNull() ? nullptr : QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    QString errorString() const override { return m_error; }

private:
    QString m_absPath;
    QString m_cacheKey;
    QSize m_requestedSize;
    QMutex *m_cacheMutex;
    QCache<QString, QImage> *m_cache;
    QImage m_image;
    QString m_error;
};

} // namespace

AsyncImageProvider::AsyncImageProvider(VaultManager *vault)
    : m_vault(vault)
    , m_cache(64 * 1024) // 64 MB LRU cache
{
}

QQuickImageResponse *AsyncImageProvider::requestImageResponse(const QString &id, const QSize &requestedSize)
{
    QString absPath;
    if (m_vault && !m_vault->vaultPath().isEmpty()) {
        absPath = QDir(m_vault->vaultPath()).filePath(id);
    } else {
        absPath = id;
    }

    const QString cacheKey = QStringLiteral("%1@%2x%3")
                                 .arg(absPath)
                                 .arg(requestedSize.width())
                                 .arg(requestedSize.height());

    auto *response = new AssetImageResponse(absPath, cacheKey, requestedSize, &m_cacheMutex, &m_cache);
    QThreadPool::globalInstance()->start(response);
    return response;
}

void AsyncImageProvider::clearCache()
{
    QMutexLocker lock(&m_cacheMutex);
    m_cache.clear();
}

} // namespace notes
