import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Qt.labs.platform as Platform
import Notes 1.0

ApplicationWindow {
    id: root

    width: 1280
    height: 820
    minimumWidth: 820
    minimumHeight: 540
    visible: true
    title: blockDocument.hasNote && blockDocument.title.length > 0 ? (blockDocument.title + " — Notes") : "Notes"
    color: Theme.windowBg

    Platform.MenuBar {
        id: nativeMenuBar

        Platform.Menu {
            title: qsTr("&File")

            Platform.MenuItem {
                text: qsTr("&New Note")
                shortcut: "Ctrl+N"
                onTriggered: root.createNewNote()
            }
            Platform.MenuItem {
                text: qsTr("New &Folder...")
                onTriggered: {
                    newFolderDialog.parentFolder = ""
                    newFolderDialog.open()
                }
            }
            Platform.MenuSeparator {}
            Platform.MenuItem {
                text: qsTr("&Open Vault...")
                shortcut: "Ctrl+O"
                onTriggered: vaultPickerDialog.open()
            }
            Platform.MenuSeparator {}
            Platform.MenuItem {
                text: qsTr("&Save")
                shortcut: "Ctrl+S"
                enabled: blockDocument.hasNote
                onTriggered: {
                    if (root.rawMarkdownMode) rawMarkdownView.commitToDocument()
                    blockDocument.saveNow()
                }
            }
            Platform.MenuItem {
                text: qsTr("Save Version &Checkpoint")
                shortcut: "Ctrl+Shift+S"
                enabled: blockDocument.hasNote
                onTriggered: root.saveVersionCheckpoint()
            }
            Platform.MenuItem {
                text: qsTr("&Export Self-Contained Markdown...")
                enabled: blockDocument.hasNote
                onTriggered: root.openSelfContainedExport()
            }
            Platform.MenuSeparator {}
            Platform.MenuItem {
                text: qsTr("&Settings...")
                shortcut: "Ctrl+,"
                role: Platform.MenuItem.PreferencesRole
                onTriggered: settingsDialog.open()
            }
            Platform.MenuSeparator {}
            Platform.MenuItem {
                text: qsTr("&Quit")
                shortcut: "Ctrl+Q"
                role: Platform.MenuItem.QuitRole
                onTriggered: Qt.quit()
            }
        }

        Platform.Menu {
            title: qsTr("&Edit")

            Platform.MenuItem {
                text: qsTr("&Undo")
                enabled: blockDocument.canUndo && !root.rawMarkdownMode
                onTriggered: blockDocument.undo()
            }
            Platform.MenuItem {
                text: qsTr("&Redo")
                enabled: blockDocument.canRedo && !root.rawMarkdownMode
                onTriggered: blockDocument.redo()
            }
        }

        Platform.Menu {
            title: qsTr("&View")

            Platform.MenuItem {
                text: qsTr("&Quick Switcher...")
                shortcut: "Ctrl+K"
                onTriggered: quickSwitcher.open()
            }
            Platform.MenuSeparator {}
            Platform.MenuItem {
                text: qsTr("Show &Sidebar")
                checkable: true
                checked: root.showSidebar
                onTriggered: root.showSidebar = !root.showSidebar
            }
            Platform.MenuItem {
                text: qsTr("Show Note &List")
                checkable: true
                checked: root.showNoteList
                onTriggered: root.showNoteList = !root.showNoteList
            }
            Platform.MenuItem {
                text: qsTr("&Focus Mode")
                shortcut: "F11"
                onTriggered: root.toggleFocusMode()
            }
            Platform.MenuSeparator {}
            Platform.MenuItem {
                text: qsTr("Raw &Markdown Source")
                shortcut: "Ctrl+Shift+M"
                checkable: true
                checked: root.rawMarkdownMode
                enabled: blockDocument.hasNote
                onTriggered: root.toggleRawMarkdownMode()
            }
            Platform.MenuItem {
                text: qsTr("Version &History")
                enabled: blockDocument.hasNote
                onTriggered: root.openVersionHistory()
            }
        }
    }

    property bool showSidebar: true
    property bool showNoteList: true
    property bool rawMarkdownMode: false
    property int readingWidth: 740
    property int bodyFontSize: 15
    property string dropCapSerif: "DejaVu Serif"

    function toggleFocusMode() {
        const collapse = showSidebar || showNoteList
        showSidebar = !collapse
        showNoteList = !collapse
    }

    function openVersionHistory() {
        if (!blockDocument.hasNote) return
        if (historyDrawer.opened) {
            historyDrawer.close()
        } else {
            historyDrawer.openForNote(blockDocument.relPath)
        }
    }

    function saveVersionCheckpoint() {
        if (!blockDocument.hasNote) return
        if (rawMarkdownMode) rawMarkdownView.commitToDocument()
        blockDocument.saveNow()
        if (!gitHistory.enabled) {
            historyDrawer.openForNote(blockDocument.relPath)
        } else {
            gitHistory.createSnapshot("Checkpoint: " + blockDocument.title)
        }
    }

    function openSelfContainedExport() {
        if (!blockDocument.hasNote) return
        if (rawMarkdownMode) rawMarkdownView.commitToDocument()
        blockDocument.saveNow()
        exportMdDialog.open()
    }

    // Shared sidebar/note-list drag coordinator (note -> folder/tag, folder -> folder/root)
    QtObject {
        id: orgDrag
        property bool active: false
        property string kind: ""       // "note" | "folder"
        property string sourcePath: ""
        property string label: ""
        property real x: 0
        property real y: 0
        property string dropKind: ""   // "folder" | "vaultRoot" | "tag"
        property string dropTarget: ""

        function start(dragKind, srcPath, title, wx, wy) {
            kind = dragKind
            sourcePath = srcPath
            label = title
            x = wx
            y = wy
            dropKind = ""
            dropTarget = ""
            active = true
        }

        function move(wx, wy) {
            dropKind = ""
            dropTarget = ""
            x = wx
            y = wy
        }

        function setDropTarget(dKind, dTarget) {
            dropKind = dKind
            dropTarget = dTarget
        }

        function finish() {
            if (!active) return
            if (kind === "note") {
                if (dropKind === "folder" || dropKind === "vaultRoot") {
                    vaultManager.moveNote(sourcePath, dropTarget)
                } else if (dropKind === "tag" && dropTarget.length > 0) {
                    if (sourcePath === blockDocument.relPath) {
                        blockDocument.addTag(dropTarget)
                    } else {
                        vaultManager.addTagToNote(sourcePath, dropTarget)
                    }
                }
            } else if (kind === "folder") {
                if (dropKind === "folder" || dropKind === "vaultRoot") {
                    vaultManager.moveFolder(sourcePath, dropTarget)
                }
            }
            cancel()
        }

        function cancel() {
            active = false
            kind = ""
            sourcePath = ""
            label = ""
            dropKind = ""
            dropTarget = ""
        }
    }

    function openNote(relPath) {
        if (rawMarkdownMode && blockDocument.hasNote) {
            rawMarkdownView.commitToDocument()
        }
        if (!relPath || relPath.length === 0) {
            blockDocument.clear()
            rawMarkdownMode = false
            return
        }
        blockDocument.loadNote(relPath)
        if (rawMarkdownMode) {
            rawMarkdownView.loadFromDocument()
        }
    }

    function createNewNote() {
        const targetFolder = noteListModel.selectedFolder
        const newPath = vaultManager.createNote(targetFolder, "Untitled Note")
        if (newPath.length > 0) {
            rawMarkdownMode = false
            openNote(newPath)
            blockCanvas.focusBlock(0, 0)
        }
    }

    function toggleRawMarkdownMode() {
        if (!blockDocument.hasNote) return
        rawMarkdownMode = !rawMarkdownMode
    }

    Connections {
        target: vaultManager
        function onNoteDeleted(relPath) {
            if (relPath === blockDocument.relPath) {
                if (noteListModel.count > 0)
                    root.openNote(noteListModel.relPathAt(0))
                else
                    root.openNote("")
            }
        }
        function onNoteMoved(oldPath, newPath) {
            if (oldPath === blockDocument.relPath) {
                blockDocument.loadNote(newPath)
            }
        }
        function onNoteExternallyModified(relPath) {
            if (relPath === blockDocument.relPath && !blockDocument.dirty) {
                blockDocument.loadNote(relPath)
                if (root.rawMarkdownMode) {
                    rawMarkdownView.loadFromDocument()
                }
            }
        }
    }

    Component.onCompleted: {
        if (noteListModel.count > 0) {
            openNote(noteListModel.relPathAt(0))
        }
    }

    onClosing: {
        if (rawMarkdownMode && blockDocument.hasNote) {
            rawMarkdownView.commitToDocument()
        }
        blockDocument.saveNow()
    }

    // Global keyboard shortcuts
    Shortcut {
        sequences: [StandardKey.New]
        onActivated: root.createNewNote()
    }
    Shortcut {
        sequences: [StandardKey.Open]
        onActivated: vaultPickerDialog.open()
    }
    Shortcut {
        sequences: [StandardKey.Quit]
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "Ctrl+\\"
        onActivated: root.toggleFocusMode()
    }
    Shortcut {
        sequence: "F11"
        onActivated: root.toggleFocusMode()
    }
    Shortcut {
        sequence: "Ctrl+K"
        onActivated: quickSwitcher.open()
    }
    Shortcut {
        sequence: "Ctrl+,"
        onActivated: settingsDialog.open()
    }
    Shortcut {
        sequence: "Ctrl+S"
        onActivated: {
            if (root.rawMarkdownMode) rawMarkdownView.commitToDocument()
            blockDocument.saveNow()
        }
    }
    Shortcut {
        sequence: "Ctrl+Shift+S"
        onActivated: root.saveVersionCheckpoint()
    }
    Shortcut {
        sequence: "Ctrl+Shift+M"
        onActivated: root.toggleRawMarkdownMode()
    }

    FileDialog {
        id: exportMdDialog
        title: "Export Self-Contained Markdown"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "md"
        nameFilters: ["Markdown files (*.md)"]
        onAccepted: {
            imageAssetManager.exportNoteSelfContained(blockDocument.relPath, selectedFile.toString())
        }
    }

    FolderDialog {
        id: vaultPickerDialog
        title: "Choose Notes Vault Folder"
        onAccepted: {
            const localPath = selectedFolder.toString().replace(/^file:\/\//, "")
            if (vaultManager.openVault(localPath)) {
                root.openNote(noteListModel.count > 0 ? noteListModel.relPathAt(0) : "")
            }
        }
    }

    Dialog {
        id: newFolderDialog
        title: parentFolder.length > 0 ? ("New Subfolder in " + parentFolder) : "New Folder"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        property string parentFolder: ""

        onOpened: {
            folderNameField.text = ""
            folderNameField.forceActiveFocus()
        }

        onAccepted: {
            const created = vaultManager.createFolder(parentFolder, folderNameField.text)
            if (created.length > 0) {
                noteListModel.selectFolder(created)
            }
        }

        ColumnLayout {
            width: 300
            spacing: 8
            Label {
                text: "Folder name"
                color: Theme.textSecondary
                font.pixelSize: 12
            }
            TextField {
                id: folderNameField
                Layout.fillWidth: true
                placeholderText: "e.g. Work, Journal, Research"
                onAccepted: newFolderDialog.accept()
            }
        }
    }

    Dialog {
        id: renameFolderDialog
        title: "Rename Folder"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        property string targetFolder: ""

        onOpened: {
            const parts = targetFolder.split("/")
            renameFolderField.text = parts[parts.length - 1]
            renameFolderField.selectAll()
            renameFolderField.forceActiveFocus()
        }

        onAccepted: {
            vaultManager.renameFolder(targetFolder, renameFolderField.text)
        }

        ColumnLayout {
            width: 300
            spacing: 8
            TextField {
                id: renameFolderField
                Layout.fillWidth: true
                onAccepted: renameFolderDialog.accept()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        SplitView {
            id: mainSplit
            Layout.fillWidth: true
            Layout.fillHeight: true
            orientation: Qt.Horizontal

            handle: Rectangle {
                implicitWidth: 1
                color: SplitHandle.hovered || SplitHandle.pressed ? Theme.accent : Theme.borderSubtle
            }

            // Pane 1: Sidebar (Smart Views, Nested Folders, Tags)
            Sidebar {
                id: sidebarPane
                visible: root.showSidebar
                orgDrag: orgDrag
                SplitView.preferredWidth: 230
                SplitView.minimumWidth: 180
                SplitView.maximumWidth: 360

                onRequestQuickSwitcher: quickSwitcher.open()
                onRequestSettings: settingsDialog.open()
                onRequestNewFolder: function(parentFolder) {
                    newFolderDialog.parentFolder = parentFolder
                    newFolderDialog.open()
                }
                onRequestRenameFolder: function(relFolder) {
                    renameFolderDialog.targetFolder = relFolder
                    renameFolderDialog.open()
                }
            }

            // Pane 2: Note List & Live Search
            NoteListPane {
                id: noteListPane
                visible: root.showNoteList
                activeNotePath: blockDocument.relPath
                orgDrag: orgDrag
                SplitView.preferredWidth: 280
                SplitView.minimumWidth: 220
                SplitView.maximumWidth: 440

                onNoteSelected: function(relPath) {
                    root.openNote(relPath)
                }
                onRequestNewNote: root.createNewNote()
            }

            // Pane 3: WYSIWYG Block Editor Canvas (with optional Raw Markdown view)
            Rectangle {
                id: editorPane
                SplitView.fillWidth: true
                SplitView.minimumWidth: 380
                color: Theme.canvasBg

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    EditorHeader {
                        Layout.fillWidth: true
                        visible: blockDocument.hasNote
                        noteTitle: blockDocument.title
                        noteFolder: blockDocument.folder
                        noteTags: blockDocument.tags
                        pinned: blockDocument.pinned
                        canUndo: blockDocument.canUndo
                        canRedo: blockDocument.canRedo
                        rawMarkdownMode: root.rawMarkdownMode

                        onTogglePinRequested: blockDocument.togglePin()
                        onAddTagRequested: function(tag) { blockDocument.addTag(tag) }
                        onRemoveTagRequested: function(tag) { blockDocument.removeTag(tag) }
                        onTagClicked: function(tag) { noteListModel.selectTag(tag) }
                        onUndoRequested: blockDocument.undo()
                        onRedoRequested: blockDocument.redo()
                        onToggleRawModeRequested: root.toggleRawMarkdownMode()
                        onHistoryRequested: root.openVersionHistory()
                        onCheckpointRequested: root.saveVersionCheckpoint()
                        onExportSelfContainedRequested: root.openSelfContainedExport()
                        onDeleteNoteRequested: vaultManager.deleteNote(blockDocument.relPath)
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        // Empty state when no note selected
                        ColumnLayout {
                            anchors.centerIn: parent
                            visible: !blockDocument.hasNote
                            spacing: 12

                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                text: "No note selected"
                                font.pixelSize: 18
                                font.weight: Font.DemiBold
                                color: Theme.textSecondary
                            }
                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                text: "Create a new note or choose one from the list."
                                font.pixelSize: 13
                                color: Theme.textMuted
                            }
                            Button {
                                Layout.alignment: Qt.AlignHCenter
                                text: "New Note (Ctrl+N)"
                                highlighted: true
                                onClicked: root.createNewNote()
                            }
                        }

                        // Primary WYSIWYG Block Editor Canvas
                        BlockCanvas {
                            id: blockCanvas
                            anchors.fill: parent
                            visible: blockDocument.hasNote && !root.rawMarkdownMode
                            maxPageWidth: root.readingWidth
                            bodyFontSize: root.bodyFontSize
                            dropCapSerif: root.dropCapSerif
                            onLightboxRequested: function(url, cap) {
                                imageLightbox.open(url, cap)
                            }
                            onExternalMarkdownImported: function(relPath) {
                                root.openNote(relPath)
                            }
                        }

                        // Optional Raw Markdown Source View (Ctrl+Shift+M)
                        RawMarkdownView {
                            id: rawMarkdownView
                            anchors.fill: parent
                            visible: blockDocument.hasNote && root.rawMarkdownMode
                            onRequestVisualMode: root.rawMarkdownMode = false
                        }
                    }
                }
            }
        }

        // Bottom Status Bar
        StatusBar {
            Layout.fillWidth: true
            showSidebar: root.showSidebar
            showNoteList: root.showNoteList
            vaultName: vaultManager.vaultName
            saveState: blockDocument.dirty ? "Saving..." : "Saved"
            wordCount: blockDocument.wordCount
            hasActiveNote: blockDocument.hasNote
            rawMarkdownMode: root.rawMarkdownMode

            onToggleSidebar: root.showSidebar = !root.showSidebar
            onToggleNoteList: root.showNoteList = !root.showNoteList
            onToggleRawMode: root.toggleRawMarkdownMode()
            onHistoryRequested: root.openVersionHistory()
            onSettingsRequested: settingsDialog.open()
        }
    }

    // Slide-over Private Version History Drawer
    VersionHistoryDrawer {
        id: historyDrawer
        onNoteRestored: function(relPath) {
            blockDocument.loadNote(relPath)
            if (root.rawMarkdownMode) rawMarkdownView.loadFromDocument()
        }
        onCopyCreated: function(newRelPath) {
            root.openNote(newRelPath)
        }
    }

    // Ctrl+K Quick Switcher & Command Palette
    QuickSwitcherDialog {
        id: quickSwitcher
        onNoteChosen: function(relPath) {
            root.openNote(relPath)
        }
        onCommandTriggered: function(cmdId) {
            if (cmdId === "newNote") root.createNewNote()
            else if (cmdId === "focusMode") root.toggleFocusMode()
            else if (cmdId === "rawMode") root.toggleRawMarkdownMode()
            else if (cmdId === "history") root.openVersionHistory()
            else if (cmdId === "checkpoint") root.saveVersionCheckpoint()
            else if (cmdId === "exportMd") root.openSelfContainedExport()
            else if (cmdId === "settings") settingsDialog.open()
        }
    }

    // Settings Dialog (Ctrl+,)
    SettingsDialog {
        id: settingsDialog
        readingWidth: root.readingWidth
        bodyFontSize: root.bodyFontSize
        dropCapSerif: root.dropCapSerif

        onRequestSwitchVault: vaultPickerDialog.open()
        onReadingWidthUpdated: function(px) { root.readingWidth = px }
        onBodyFontSizeUpdated: function(px) { root.bodyFontSize = px }
        onDropCapSerifUpdated: function(family) { root.dropCapSerif = family }
    }

    // Floating Sidebar Organization Drag Ghost
    Rectangle {
        visible: orgDrag.active
        x: Math.max(8, Math.min(orgDrag.x + 14, root.width - width - 8))
        y: Math.max(8, Math.min(orgDrag.y - height / 2, root.height - height - 8))
        width: Math.min(260, orgGhostRow.implicitWidth + 20)
        height: 30
        radius: Theme.radiusSmall
        color: Theme.elevatedBg
        border.width: 1.5
        border.color: Theme.accent
        opacity: 0.94
        z: 850

        Row {
            id: orgGhostRow
            anchors.centerIn: parent
            spacing: 6

            Label {
                visible: orgDrag.dropKind.length > 0
                text: orgDrag.dropKind === "tag" ? ("+#" + orgDrag.dropTarget)
                    : (orgDrag.dropKind === "vaultRoot" ? "→ Root" : ("→ " + orgDrag.dropTarget))
                font.pixelSize: 11
                font.weight: Font.DemiBold
                color: Theme.accent
            }
            Label {
                text: orgDrag.label
                font.family: Theme.fontUi
                font.pixelSize: 12
                color: Theme.textPrimary
                elide: Text.ElideRight
            }
        }
    }

    // Full-window Image Lightbox Overlay
    ImageLightbox {
        id: imageLightbox
    }
}
