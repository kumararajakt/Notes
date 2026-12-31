#pragma once

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QString>

namespace notes {

class VaultManager;

class AsyncImageProvider : public QQuickAsyncImageProvider
{
public:
    explicit AsyncImageProvider(VaultManager *vault);
    ~AsyncImageProvider() override = default;

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;
    void clearCache();

private:
    VaultManager *m_vault = nullptr;
    QMutex m_cacheMutex;
    QCache<QString, QImage> m_cache; // Cost measured in KB (up to 64 MB)
};

} // namespace notes
