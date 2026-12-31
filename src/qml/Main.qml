import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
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

    property bool showSidebar: true
    property bool showNoteList: true
    property bool rawMarkdownMode: false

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
        sequence: "Ctrl+\\"
        onActivated: {
            const collapse = root.showSidebar || root.showNoteList
            root.showSidebar = !collapse
            root.showNoteList = !collapse
        }
    }
    Shortcut {
        sequence: "Ctrl+S"
        onActivated: {
            if (root.rawMarkdownMode) rawMarkdownView.commitToDocument()
            blockDocument.saveNow()
        }
    }
    Shortcut {
        sequence: "Ctrl+Shift+M"
        onActivated: root.toggleRawMarkdownMode()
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
                SplitView.preferredWidth: 230
                SplitView.minimumWidth: 180
                SplitView.maximumWidth: 360

                onRequestSwitchVault: vaultPickerDialog.open()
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
                            onLightboxRequested: function(url, cap) {
                                imageLightbox.open(url, cap)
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
        }
    }

    // Full-window Image Lightbox Overlay
    ImageLightbox {
        id: imageLightbox
    }
}
