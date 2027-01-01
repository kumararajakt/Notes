#include "core/BlockDocument.h"
#include "core/InlineFormatController.h"
#include "core/TaskBoardModel.h"
#include "history/GitHistoryService.h"
#include "items/DropCapParagraphItem.h"
#include "storage/AsyncImageProvider.h"
#include "storage/FolderTreeModel.h"
#include "storage/ImageAssetManager.h"
#include "storage/NoteListModel.h"
#include "storage/TagTreeModel.h"
#include "storage/VaultManager.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QSettings>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Notes"));
    app.setApplicationName(QStringLiteral("Notes"));
    app.setApplicationDisplayName(QStringLiteral("Notes"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setDesktopFileName(QStringLiteral("notes"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/notes.svg")));

    // Respect user override if set; otherwise use Fusion so native OS palette is honored cleanly.
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("Fusion"));
    }

    QSettings settings;
    const QString savedVault = settings.value(QStringLiteral("vault/path")).toString();
    const QString vaultPath = savedVault.isEmpty() ? notes::VaultManager::defaultVaultPath() : savedVault;

    notes::VaultManager vaultManager;
    vaultManager.openVault(vaultPath);

    QObject::connect(&vaultManager, &notes::VaultManager::vaultChanged, [&vaultManager]() {
        QSettings s;
        s.setValue(QStringLiteral("vault/path"), vaultManager.vaultPath());
    });

    qmlRegisterType<notes::InlineFormatController>("Notes", 1, 0, "InlineFormatController");
    qmlRegisterType<notes::DropCapParagraphItem>("Notes", 1, 0, "DropCapParagraphItem");
    qmlRegisterType<notes::TaskBoardModel>("Notes", 1, 0, "TaskBoardModel");

    notes::FolderTreeModel folderTreeModel(&vaultManager);
    notes::TagTreeModel tagTreeModel(&vaultManager);
    notes::NoteListModel noteListModel(&vaultManager);
    notes::BlockDocument blockDocument(&vaultManager);
    notes::ImageAssetManager imageAssetManager(&vaultManager);
    notes::GitHistoryService gitHistory(&vaultManager);

    QObject::connect(&blockDocument, &notes::BlockDocument::saved, &gitHistory, &notes::GitHistoryService::notifyNoteSaved);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("notes-asset"), new notes::AsyncImageProvider(&vaultManager));
    engine.rootContext()->setContextProperty(QStringLiteral("vaultManager"), &vaultManager);
    engine.rootContext()->setContextProperty(QStringLiteral("folderTreeModel"), &folderTreeModel);
    engine.rootContext()->setContextProperty(QStringLiteral("tagTreeModel"), &tagTreeModel);
    engine.rootContext()->setContextProperty(QStringLiteral("noteListModel"), &noteListModel);
    engine.rootContext()->setContextProperty(QStringLiteral("blockDocument"), &blockDocument);
    engine.rootContext()->setContextProperty(QStringLiteral("imageAssetManager"), &imageAssetManager);
    engine.rootContext()->setContextProperty(QStringLiteral("gitHistory"), &gitHistory);
    engine.rootContext()->setContextProperty(
        QStringLiteral("systemUiFontFamily"),
        QFontDatabase::systemFont(QFontDatabase::GeneralFont).family());
    engine.rootContext()->setContextProperty(
        QStringLiteral("systemMonoFontFamily"),
        QFontDatabase::systemFont(QFontDatabase::FixedFont).family());

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Notes"), QStringLiteral("Main"));

    return app.exec();
}
