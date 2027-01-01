#include "history/GitHistoryService.h"

#include "storage/VaultManager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QtConcurrent/QtConcurrent>

namespace notes {

GitHistoryService::GitHistoryService(VaultManager *vault, QObject *parent)
    : QObject(parent)
    , m_vault(vault)
{
    // Probe git CLI once
    QProcess probe;
    probe.start(QStringLiteral("git"), {QStringLiteral("--version")});
    m_gitAvailable = probe.waitForFinished(2000) && probe.exitCode() == 0;

    QSettings settings;
    m_autoSnapshotMinutes = settings.value(QStringLiteral("history/autoSnapshotMinutes"), 5).toInt();

    m_autoSnapshotTimer.setSingleShot(true);
    connect(&m_autoSnapshotTimer, &QTimer::timeout, this, [this]() {
        if (m_enabled) {
            const QString noteTitle = m_lastModifiedNoteRelPath.isEmpty()
                ? QStringLiteral("Auto snapshot")
                : QStringLiteral("Update \"%1\"").arg(QFileInfo(m_lastModifiedNoteRelPath).completeBaseName());
            createSnapshot(noteTitle);
        }
    });

    if (m_vault) {
        connect(m_vault, &VaultManager::vaultChanged, this, &GitHistoryService::syncVaultState);
        syncVaultState();
    }
}

GitHistoryService::~GitHistoryService()
{
    m_shuttingDown.store(true, std::memory_order_relaxed);
    m_autoSnapshotTimer.stop();
    m_futures.waitForFinished();
}

void GitHistoryService::syncVaultState()
{
    m_autoSnapshotTimer.stop();
    m_noteHistory.clear();
    m_selectedDiff.clear();
    emit noteHistoryChanged();
    emit selectedDiffChanged();

    if (!m_vault || m_vault->vaultPath().isEmpty() || !m_gitAvailable) {
        if (m_enabled) {
            m_enabled = false;
            emit enabledChanged();
        }
        m_lastSnapshotLabel = m_gitAvailable ? QStringLiteral("History off") : QStringLiteral("Git unavailable");
        emit lastSnapshotChanged();
        return;
    }

    const bool hasGitDir = QDir(m_vault->vaultPath()).exists(QStringLiteral(".git"));
    QSettings s;
    const QString key = QStringLiteral("history/enabled/%1").arg(m_vault->vaultPath());
    const bool savedEnabled = s.value(key, hasGitDir).toBool() && hasGitDir;

    if (m_enabled != savedEnabled) {
        m_enabled = savedEnabled;
        emit enabledChanged();
    }

    m_lastSnapshotLabel = m_enabled ? QStringLiteral("History active") : QStringLiteral("History off");
    emit lastSnapshotChanged();
}

bool GitHistoryService::setEnabled(bool enable)
{
    if (!m_gitAvailable || !m_vault || m_vault->vaultPath().isEmpty()) {
        return false;
    }

    if (enable) {
        if (!ensureGitRepoInitialized()) {
            return false;
        }
        createSnapshotSync(QStringLiteral("Initial vault snapshot"));
    }

    QSettings s;
    const QString key = QStringLiteral("history/enabled/%1").arg(m_vault->vaultPath());
    s.setValue(key, enable);

    if (m_enabled != enable) {
        m_enabled = enable;
        emit enabledChanged();
    }

    m_lastSnapshotLabel = m_enabled ? QStringLiteral("History active") : QStringLiteral("History off");
    emit lastSnapshotChanged();
    return true;
}

void GitHistoryService::setAutoSnapshotMinutes(int minutes)
{
    const int clamped = std::clamp(minutes, 0, 120);
    if (m_autoSnapshotMinutes == clamped) return;
    m_autoSnapshotMinutes = clamped;
    QSettings s;
    s.setValue(QStringLiteral("history/autoSnapshotMinutes"), m_autoSnapshotMinutes);
    emit settingsChanged();
}

void GitHistoryService::setBusy(bool b)
{
    if (m_busy == b) return;
    m_busy = b;
    emit busyChanged();
}

GitHistoryService::GitResult GitHistoryService::runGit(const QStringList &args, bool withFallbackIdentity) const
{
    QMutexLocker lock(&m_gitMutex);
    GitResult res;
    if (!m_vault || m_vault->vaultPath().isEmpty()) {
        res.stderrText = QStringLiteral("No vault open");
        return res;
    }

    QStringList finalArgs;
    if (withFallbackIdentity) {
        finalArgs << QStringLiteral("-c") << QStringLiteral("user.name=Notes")
                  << QStringLiteral("-c") << QStringLiteral("user.email=notes@local");
    }
    finalArgs << args;

    QProcess proc;
    proc.setWorkingDirectory(m_vault->vaultPath());
    proc.start(QStringLiteral("git"), finalArgs);
    if (!proc.waitForFinished(15000)) {
        proc.kill();
        res.stderrText = QStringLiteral("Git command timed out");
        return res;
    }

    res.exitCode = proc.exitCode();
    res.stdoutText = QString::fromUtf8(proc.readAllStandardOutput());
    res.stderrText = QString::fromUtf8(proc.readAllStandardError());
    return res;
}

bool GitHistoryService::ensureGitIgnore() const
{
    if (!m_vault || m_vault->vaultPath().isEmpty()) return false;

    const QString ignorePath = QDir(m_vault->vaultPath()).filePath(QStringLiteral(".gitignore"));
    QString existing;
    if (QFile f(ignorePath); f.exists() && f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        existing = QString::fromUtf8(f.readAll());
    }

    const QStringList requiredRules = {
        QStringLiteral(".notes/"),
        QStringLiteral("*.sqlite*"),
        QStringLiteral(".DS_Store"),
        QStringLiteral("Thumbs.db"),
        QStringLiteral("*~")
    };

    bool changed = false;
    QString updated = existing;
    if (!updated.isEmpty() && !updated.endsWith(QLatin1Char('\n'))) {
        updated += QLatin1Char('\n');
    }

    for (const QString &rule : requiredRules) {
        if (!existing.contains(rule)) {
            updated += rule + QLatin1Char('\n');
            changed = true;
        }
    }

    if (!changed && QFileInfo::exists(ignorePath)) {
        return true;
    }

    QSaveFile out(ignorePath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    const QByteArray bytes = updated.toUtf8();
    return out.write(bytes) == bytes.size() && out.commit();
}

bool GitHistoryService::ensureGitRepoInitialized()
{
    if (!m_vault || m_vault->vaultPath().isEmpty()) return false;

    if (!QDir(m_vault->vaultPath()).exists(QStringLiteral(".git"))) {
        const GitResult initRes = runGit({QStringLiteral("init")});
        if (initRes.exitCode != 0) {
            m_lastError = initRes.stderrText.trimmed();
            emit errorOccurred(m_lastError);
            return false;
        }
    }

    return ensureGitIgnore();
}

bool GitHistoryService::createSnapshotSync(const QString &label)
{
    if (!m_gitAvailable || !m_vault || m_vault->vaultPath().isEmpty()) {
        return false;
    }
    if (!ensureGitRepoInitialized()) {
        return false;
    }

    const GitResult addRes = runGit({QStringLiteral("add"), QStringLiteral("-A")});
    if (addRes.exitCode != 0) {
        m_lastError = addRes.stderrText.trimmed();
        emit errorOccurred(m_lastError);
        return false;
    }

    const GitResult statusRes = runGit({QStringLiteral("status"), QStringLiteral("--porcelain")});
    if (statusRes.stdoutText.trimmed().isEmpty()) {
        // Nothing changed since last snapshot — clean no-op
        return true;
    }

    const QString msg = label.trimmed().isEmpty()
        ? QStringLiteral("Snapshot %1").arg(QDateTime::currentDateTime().toString(QStringLiteral("MMM d, hh:mm")))
        : label.trimmed();

    // Try with user's git identity first; fall back to local "Notes <notes@local>" so non-technical users never fail
    GitResult commitRes = runGit({QStringLiteral("commit"), QStringLiteral("-m"), msg}, false);
    if (commitRes.exitCode != 0) {
        commitRes = runGit({QStringLiteral("commit"), QStringLiteral("-m"), msg}, true);
    }

    if (commitRes.exitCode != 0) {
        m_lastError = commitRes.stderrText.trimmed();
        emit errorOccurred(m_lastError);
        return false;
    }

    m_lastSnapshotLabel = QStringLiteral("Saved just now");
    emit lastSnapshotChanged();
    emit snapshotCreated(msg);
    return true;
}

void GitHistoryService::createSnapshot(const QString &label)
{
    if (!m_enabled || !m_gitAvailable || !m_vault) {
        return;
    }
    setBusy(true);
    m_futures.addFuture(QtConcurrent::run([this, label]() {
        if (m_shuttingDown.load(std::memory_order_relaxed)) return;
        const bool ok = createSnapshotSync(label);
        if (m_shuttingDown.load(std::memory_order_relaxed)) return;
        QMetaObject::invokeMethod(this, [this, ok]() {
            if (m_shuttingDown.load(std::memory_order_relaxed)) return;
            setBusy(false);
            if (ok && !m_lastModifiedNoteRelPath.isEmpty()) {
                loadHistoryForNote(m_lastModifiedNoteRelPath);
            }
        }, Qt::QueuedConnection);
    }));
}

void GitHistoryService::notifyNoteSaved(const QString &relPath)
{
    m_lastModifiedNoteRelPath = relPath;
    if (m_enabled && m_autoSnapshotMinutes > 0) {
        m_autoSnapshotTimer.start(m_autoSnapshotMinutes * 60 * 1000);
    }
}

QString GitHistoryService::formatRelativeTimestamp(qint64 epochSecs)
{
    const QDateTime dt = QDateTime::fromSecsSinceEpoch(epochSecs).toLocalTime();
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 secs = dt.secsTo(now);

    if (secs < 60) return QStringLiteral("Just now");
    if (secs < 3600) return QStringLiteral("%1m ago").arg(secs / 60);
    if (secs < 86400) return QStringLiteral("%1h ago").arg(secs / 3600);
    if (dt.date() == now.date().addDays(-1)) return QStringLiteral("Yesterday, %1").arg(dt.toString(QStringLiteral("hh:mm")));
    return dt.toString(QStringLiteral("MMM d, yyyy · hh:mm"));
}

QVariantList GitHistoryService::fetchHistorySync(const QString &relPath) const
{
    QVariantList out;
    if (!m_gitAvailable || !m_vault || relPath.isEmpty() || !QDir(m_vault->vaultPath()).exists(QStringLiteral(".git"))) {
        return out;
    }

    const GitResult res = runGit({
        QStringLiteral("log"),
        QStringLiteral("--follow"),
        QStringLiteral("-n"), QStringLiteral("50"),
        QStringLiteral("--format=%H%x1f%h%x1f%ct%x1f%s"),
        QStringLiteral("--"),
        relPath
    });

    if (res.exitCode != 0 || res.stdoutText.trimmed().isEmpty()) {
        return out;
    }

    const QStringList lines = res.stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QStringList parts = line.split(QChar(0x1f));
        if (parts.size() < 4) continue;
        const qint64 epoch = parts[2].toLongLong();
        out.append(QVariantMap{
            {QStringLiteral("hash"), parts[0]},
            {QStringLiteral("shortHash"), parts[1]},
            {QStringLiteral("relativeTime"), formatRelativeTimestamp(epoch)},
            {QStringLiteral("isoDate"), QDateTime::fromSecsSinceEpoch(epoch).toString(Qt::ISODate)},
            {QStringLiteral("summary"), parts[3]}
        });
    }
    return out;
}

void GitHistoryService::loadHistoryForNote(const QString &relPath)
{
    m_lastModifiedNoteRelPath = relPath;
    if (!m_enabled || relPath.isEmpty()) {
        m_noteHistory.clear();
        m_selectedDiff.clear();
        emit noteHistoryChanged();
        emit selectedDiffChanged();
        return;
    }

    setBusy(true);
    m_futures.addFuture(QtConcurrent::run([this, relPath]() {
        if (m_shuttingDown.load(std::memory_order_relaxed)) return;
        const QVariantList list = fetchHistorySync(relPath);
        if (m_shuttingDown.load(std::memory_order_relaxed)) return;
        QMetaObject::invokeMethod(this, [this, list]() {
            if (m_shuttingDown.load(std::memory_order_relaxed)) return;
            m_noteHistory = list;
            emit noteHistoryChanged();
            setBusy(false);
        }, Qt::QueuedConnection);
    }));
}

QString GitHistoryService::fetchDiffSync(const QString &relPath, const QString &commitHash) const
{
    if (!m_gitAvailable || !m_vault || relPath.isEmpty() || commitHash.isEmpty()) {
        return {};
    }

    // Show what changed between that historical version and the current file on disk
    GitResult res = runGit({
        QStringLiteral("diff"),
        QStringLiteral("--no-color"),
        QStringLiteral("-U2"),
        commitHash,
        QStringLiteral("--"),
        relPath
    });

    if (res.exitCode == 0 && !res.stdoutText.trimmed().isEmpty()) {
        // Trim git header lines (diff --git, index, ---, +++) for non-technical readability
        QStringList clean;
        for (const QString &line : res.stdoutText.split(QLatin1Char('\n'))) {
            if (line.startsWith(QStringLiteral("diff --git"))
                || line.startsWith(QStringLiteral("index "))
                || line.startsWith(QStringLiteral("--- "))
                || line.startsWith(QStringLiteral("+++ "))) {
                continue;
            }
            clean.append(line);
        }
        return clean.join(QLatin1Char('\n')).trimmed();
    }

    return QStringLiteral("Identical to your current version.");
}

void GitHistoryService::loadDiffForCommit(const QString &relPath, const QString &commitHash)
{
    if (!m_enabled || relPath.isEmpty() || commitHash.isEmpty()) {
        m_selectedDiff.clear();
        emit selectedDiffChanged();
        return;
    }

    setBusy(true);
    m_futures.addFuture(QtConcurrent::run([this, relPath, commitHash]() {
        if (m_shuttingDown.load(std::memory_order_relaxed)) return;
        const QString diff = fetchDiffSync(relPath, commitHash);
        if (m_shuttingDown.load(std::memory_order_relaxed)) return;
        QMetaObject::invokeMethod(this, [this, diff]() {
            if (m_shuttingDown.load(std::memory_order_relaxed)) return;
            m_selectedDiff = diff;
            emit selectedDiffChanged();
            setBusy(false);
        }, Qt::QueuedConnection);
    }));
}

QString GitHistoryService::fetchFileAtCommitSync(const QString &relPath, const QString &commitHash) const
{
    if (!m_gitAvailable || !m_vault || relPath.isEmpty() || commitHash.isEmpty()) {
        return {};
    }
    const GitResult res = runGit({
        QStringLiteral("show"),
        QStringLiteral("%1:%2").arg(commitHash, relPath)
    });
    return (res.exitCode == 0) ? res.stdoutText : QString();
}

bool GitHistoryService::restoreVersion(const QString &relPath, const QString &commitHash)
{
    if (!m_vault || relPath.isEmpty() || commitHash.isEmpty()) {
        return false;
    }

    // Save a safety checkpoint of current state before restoring
    createSnapshotSync(QStringLiteral("Auto-backup before restoring \"%1\"").arg(QFileInfo(relPath).completeBaseName()));

    const QString historical = fetchFileAtCommitSync(relPath, commitHash);
    if (historical.isEmpty()) {
        return false;
    }

    if (!m_vault->saveRawMarkdown(relPath, historical)) {
        return false;
    }

    createSnapshotSync(QStringLiteral("Restored \"%1\" from %2").arg(QFileInfo(relPath).completeBaseName(), commitHash.left(7)));
    emit versionRestored(relPath);
    loadHistoryForNote(relPath);
    return true;
}

QString GitHistoryService::duplicateVersionAsCopy(const QString &relPath, const QString &commitHash)
{
    if (!m_vault || relPath.isEmpty() || commitHash.isEmpty()) {
        return {};
    }

    const QString historical = fetchFileAtCommitSync(relPath, commitHash);
    if (historical.isEmpty()) {
        return {};
    }

    const int slash = relPath.lastIndexOf(QLatin1Char('/'));
    const QString folder = (slash > 0) ? relPath.left(slash) : QString();
    const QString baseName = QFileInfo(relPath).completeBaseName() + QStringLiteral(" (Restored)");
    const QString copyPath = m_vault->createNote(folder, baseName);
    if (copyPath.isEmpty()) {
        return {};
    }
    if (!m_vault->saveRawMarkdown(copyPath, historical)) {
        return {};
    }
    return copyPath;
}

} // namespace notes
