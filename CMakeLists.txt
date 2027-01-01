cmake_minimum_required(VERSION 3.22)

project(Notes VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    QuickLayouts
    QuickDialogs2
    Sql
    Concurrent
    Widgets
)

find_package(PkgConfig REQUIRED)
pkg_check_modules(MD4C REQUIRED IMPORTED_TARGET md4c)

qt_standard_project_setup(REQUIRES 6.5)
if(COMMAND qt_policy)
    qt_policy(SET QTP0004 NEW)
endif()

# Core C++ engine & storage static library (shared between app and tests)
add_library(notes_core STATIC
    src/core/Block.h
    src/core/Block.cpp
    src/core/BlockDocument.h
    src/core/BlockDocument.cpp
    src/core/DocumentCommands.h
    src/core/DocumentCommands.cpp
    src/core/InlineFormatController.h
    src/core/InlineFormatController.cpp
    src/core/MarkdownCodec.h
    src/core/MarkdownCodec.cpp
    src/core/TaskBoardModel.h
    src/core/TaskBoardModel.cpp
    src/history/GitHistoryService.h
    src/history/GitHistoryService.cpp
    src/items/DropCapParagraphItem.h
    src/items/DropCapParagraphItem.cpp
    src/storage/AsyncImageProvider.h
    src/storage/AsyncImageProvider.cpp
    src/storage/ImageAssetManager.h
    src/storage/ImageAssetManager.cpp
    src/storage/IndexDatabase.h
    src/storage/IndexDatabase.cpp
    src/storage/VaultManager.h
    src/storage/VaultManager.cpp
    src/storage/FolderTreeModel.h
    src/storage/FolderTreeModel.cpp
    src/storage/TagTreeModel.h
    src/storage/TagTreeModel.cpp
    src/storage/NoteListModel.h
    src/storage/NoteListModel.cpp
)

target_include_directories(notes_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(notes_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::Sql
    Qt6::Concurrent
    PkgConfig::MD4C
)

# Main Qt Quick Application
qt_add_executable(NotesApp
    src/main.cpp
)

qt_add_resources(NotesApp "notes_assets"
    PREFIX "/"
    BASE "resources"
    FILES
        resources/icons/notes.svg
)

set_target_properties(NotesApp PROPERTIES
    OUTPUT_NAME "notes"
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

set_source_files_properties(src/qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
set_source_files_properties(src/qml/theme/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS Theme.qml
)
set_source_files_properties(src/qml/chrome/Sidebar.qml PROPERTIES QT_RESOURCE_ALIAS Sidebar.qml)
set_source_files_properties(src/qml/chrome/FolderTreeView.qml PROPERTIES QT_RESOURCE_ALIAS FolderTreeView.qml)
set_source_files_properties(src/qml/chrome/TagTreeView.qml PROPERTIES QT_RESOURCE_ALIAS TagTreeView.qml)
set_source_files_properties(src/qml/chrome/NoteListPane.qml PROPERTIES QT_RESOURCE_ALIAS NoteListPane.qml)
set_source_files_properties(src/qml/chrome/EditorHeader.qml PROPERTIES QT_RESOURCE_ALIAS EditorHeader.qml)
set_source_files_properties(src/qml/editor/BlockCanvas.qml PROPERTIES QT_RESOURCE_ALIAS BlockCanvas.qml)
set_source_files_properties(src/qml/editor/DragCoordinator.qml PROPERTIES QT_RESOURCE_ALIAS DragCoordinator.qml)
set_source_files_properties(src/qml/editor/BlockWrapper.qml PROPERTIES QT_RESOURCE_ALIAS BlockWrapper.qml)
set_source_files_properties(src/qml/editor/SlashCommandMenu.qml PROPERTIES QT_RESOURCE_ALIAS SlashCommandMenu.qml)
set_source_files_properties(src/qml/editor/FloatingFormatBar.qml PROPERTIES QT_RESOURCE_ALIAS FloatingFormatBar.qml)
set_source_files_properties(src/qml/editor/FloatingFootbar.qml PROPERTIES QT_RESOURCE_ALIAS FloatingFootbar.qml)
set_source_files_properties(src/qml/editor/RawMarkdownView.qml PROPERTIES QT_RESOURCE_ALIAS RawMarkdownView.qml)
set_source_files_properties(src/qml/editor/blocks/TextBlockDelegate.qml PROPERTIES QT_RESOURCE_ALIAS TextBlockDelegate.qml)
set_source_files_properties(src/qml/editor/blocks/DropCapBlockDelegate.qml PROPERTIES QT_RESOURCE_ALIAS DropCapBlockDelegate.qml)
set_source_files_properties(src/qml/editor/blocks/ImageBlockDelegate.qml PROPERTIES QT_RESOURCE_ALIAS ImageBlockDelegate.qml)
set_source_files_properties(src/qml/editor/blocks/TaskBoardBlockDelegate.qml PROPERTIES QT_RESOURCE_ALIAS TaskBoardBlockDelegate.qml)
set_source_files_properties(src/qml/editor/blocks/TableBlockDelegate.qml PROPERTIES QT_RESOURCE_ALIAS TableBlockDelegate.qml)
set_source_files_properties(src/qml/editor/blocks/QuoteBlockDelegate.qml PROPERTIES QT_RESOURCE_ALIAS QuoteBlockDelegate.qml)
set_source_files_properties(src/qml/editor/blocks/CodeBlockDelegate.qml PROPERTIES QT_RESOURCE_ALIAS CodeBlockDelegate.qml)
set_source_files_properties(src/qml/editor/blocks/DividerBlockDelegate.qml PROPERTIES QT_RESOURCE_ALIAS DividerBlockDelegate.qml)
set_source_files_properties(src/qml/overlays/ImageLightbox.qml PROPERTIES QT_RESOURCE_ALIAS ImageLightbox.qml)
set_source_files_properties(src/qml/overlays/VersionHistoryDrawer.qml PROPERTIES QT_RESOURCE_ALIAS VersionHistoryDrawer.qml)
set_source_files_properties(src/qml/overlays/QuickSwitcherDialog.qml PROPERTIES QT_RESOURCE_ALIAS QuickSwitcherDialog.qml)
set_source_files_properties(src/qml/overlays/SettingsDialog.qml PROPERTIES QT_RESOURCE_ALIAS SettingsDialog.qml)
set_source_files_properties(src/qml/overlays/AboutDialog.qml PROPERTIES QT_RESOURCE_ALIAS AboutDialog.qml)

qt_add_qml_module(NotesApp
    URI Notes
    VERSION 1.0
    RESOURCE_PREFIX /
    QML_FILES
        src/qml/Main.qml
        src/qml/theme/Theme.qml
        src/qml/chrome/Sidebar.qml
        src/qml/chrome/FolderTreeView.qml
        src/qml/chrome/TagTreeView.qml
        src/qml/chrome/NoteListPane.qml
        src/qml/chrome/EditorHeader.qml
        src/qml/editor/BlockCanvas.qml
        src/qml/editor/DragCoordinator.qml
        src/qml/editor/BlockWrapper.qml
        src/qml/editor/SlashCommandMenu.qml
        src/qml/editor/FloatingFormatBar.qml
        src/qml/editor/FloatingFootbar.qml
        src/qml/editor/RawMarkdownView.qml
        src/qml/editor/blocks/TextBlockDelegate.qml
        src/qml/editor/blocks/DropCapBlockDelegate.qml
        src/qml/editor/blocks/ImageBlockDelegate.qml
        src/qml/editor/blocks/TaskBoardBlockDelegate.qml
        src/qml/editor/blocks/TableBlockDelegate.qml
        src/qml/editor/blocks/QuoteBlockDelegate.qml
        src/qml/editor/blocks/CodeBlockDelegate.qml
        src/qml/editor/blocks/DividerBlockDelegate.qml
        src/qml/overlays/ImageLightbox.qml
        src/qml/overlays/VersionHistoryDrawer.qml
        src/qml/overlays/QuickSwitcherDialog.qml
        src/qml/overlays/SettingsDialog.qml
        src/qml/overlays/AboutDialog.qml
)

target_link_libraries(NotesApp PRIVATE
    notes_core
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickLayouts
    Qt6::QuickDialogs2
    Qt6::Widgets
)

# Automated Testing
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# Desktop & Icon install rules
include(GNUInstallDirs)
install(TARGETS NotesApp
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
if(UNIX AND NOT APPLE)
    install(FILES resources/notes.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )
    install(FILES resources/icons/notes.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    )
endif()

# CPack configuration (Debian .deb & tarballs)
set(CPACK_PACKAGE_NAME "notes")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Private plain-text Markdown notes with a WYSIWYG block editor")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/kumararajakt/Notes")
set(CPACK_PACKAGE_CONTACT "kumararajakt <https://github.com/kumararajakt/Notes>")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "kumararajakt <https://github.com/kumararajakt/Notes>")
set(CPACK_DEBIAN_PACKAGE_SECTION "editors")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-dialogs, qml6-module-qt-labs-platform, libqt6sql6-sqlite"
)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
include(CPack)
