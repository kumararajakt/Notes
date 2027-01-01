#pragma once

#include <QFutureSynchronizer>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <atomic>

namespace notes {

class VaultManager;

class GitHistoryService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool gitAvailable READ gitAvailable CONSTANT)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(int autoSnapshotMinutes READ autoSnapshotMinutes WRITE setAutoSnapshotMinutes NOTIFY settingsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString lastSnapshotLabel READ lastSnapshotLabel NOTIFY lastSnapshotChanged)
    Q_PROPERTY(QVariantList noteHistory READ noteHistory NOTIFY noteHistoryChanged)
    Q_PROPERTY(QString selectedDiff READ selectedDiff NOTIFY selectedDiffChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorOccurred)

public:
    explicit GitHistoryService(VaultManager *vault, QObject *parent = nullptr);
    ~GitHistoryService() override;

    bool gitAvailable() const { return m_gitAvailable; }
    bool enabled() const { return m_enabled; }
    Q_INVOKABLE bool setEnabled(bool enable);

    int autoSnapshotMinutes() const { return m_autoSnapshotMinutes; }
    void setAutoSnapshotMinutes(int minutes);

    bool busy() const { return m_busy; }
    QString lastSnapshotLabel() const { return m_lastSnapshotLabel; }
    QVariantList noteHistory() const { return m_noteHistory; }
    QString selectedDiff() const { return m_selectedDiff; }
    QString lastError() const { return m_lastError; }

    // Async QML-facing operations
    Q_INVOKABLE void createSnapshot(const QString &label = QString());
    Q_INVOKABLE void loadHistoryForNote(const QString &relPath);
    Q_INVOKABLE void loadDiffForCommit(const QString &relPath, const QString &commitHash);
    Q_INVOKABLE bool restoreVersion(const QString &relPath, const QString &commitHash);
    Q_INVOKABLE QString duplicateVersionAsCopy(const QString &relPath, const QString &commitHash);
    Q_INVOKABLE void notifyNoteSaved(const QString &relPath);

    // Direct synchronous helpers (clean for unit tests & restore)
    bool createSnapshotSync(const QString &label = QString());
    QVariantList fetchHistorySync(const QString &relPath) const;
    QString fetchDiffSync(const QString &relPath, const QString &commitHash) const;
    QString fetchFileAtCommitSync(const QString &relPath, const QString &commitHash) const;

signals:
    void enabledChanged();
    void settingsChanged();
    void busyChanged();
    void lastSnapshotChanged();
    void noteHistoryChanged();
    void selectedDiffChanged();
    void snapshotCreated(const QString &summary);
    void versionRestored(const QString &relPath);
    void errorOccurred(const QString &message);

private:
    struct GitResult {
        int exitCode = -1;
        QString stdoutText;
        QString stderrText;
    };

    void syncVaultState();
    bool ensureGitRepoInitialized();
    bool ensureGitIgnore() const;
    GitResult runGit(const QStringList &args, bool withFallbackIdentity = false) const;
    void setBusy(bool b);
    static QString formatRelativeTimestamp(qint64 epochSecs);

    VaultManager *m_vault = nullptr;
    bool m_gitAvailable = false;
    bool m_enabled = false;
    int m_autoSnapshotMinutes = 5;
    bool m_busy = false;
    QString m_lastSnapshotLabel = QStringLiteral("History off");
    QString m_lastModifiedNoteRelPath;
    QVariantList m_noteHistory;
    QString m_selectedDiff;
    QString m_lastError;

    QTimer m_autoSnapshotTimer;
    mutable QMutex m_gitMutex;
    QFutureSynchronizer<void> m_futures;
    std::atomic<bool> m_shuttingDown{false};
};

} // namespace notes
