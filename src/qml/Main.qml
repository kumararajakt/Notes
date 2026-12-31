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
    title: activeNoteTitle.length > 0 ? (activeNoteTitle + " — Notes") : "Notes"
    color: Theme.windowBg

    property bool showSidebar: true
    property bool showNoteList: true
    property string activeNotePath: ""
    property string activeNoteTitle: ""
    property string activeNoteFolder: ""
    property var activeNoteTags: []
    property bool activeNotePinned: false
    property string saveState: "Saved"
    property int wordCount: 0
    property bool isLoadingNote: false

    function openNote(relPath) {
        if (!relPath || relPath.length === 0) {
            activeNotePath = ""
            activeNoteTitle = ""
            activeNoteFolder = ""
            activeNoteTags = []
            activeNotePinned = false
            isLoadingNote = true
            rawEditor.text = ""
            isLoadingNote = false
            wordCount = 0
            return
        }

        flushPendingSave()

        activeNotePath = relPath
        syncActiveNoteMeta()

        isLoadingNote = true
        rawEditor.text = vaultManager.readRawMarkdown(relPath)
        isLoadingNote = false
        updateWordCount(rawEditor.text)
        saveState = "Saved"
    }

    function syncActiveNoteMeta() {
        if (!activeNotePath)
            return
        for (let i = 0; i < noteListModel.count; ++i) {
            const info = noteListModel.noteInfoAt(i)
            if (info.relPath === activeNotePath) {
                activeNoteTitle = info.title
                activeNoteFolder = info.folder
                activeNoteTags = info.tags
                activeNotePinned = info.pinned
                return
            }
        }
        const parts = activeNotePath.split("/")
        activeNoteFolder = parts.length > 1 ? parts.slice(0, -1).join("/") : ""
        activeNoteTitle = parts[parts.length - 1].replace(/\.md$/i, "")
    }

    function updateWordCount(text) {
        const trimmed = text.trim()
        wordCount = trimmed.length === 0 ? 0 : trimmed.split(/\s+/).length
    }

    function flushPendingSave() {
        if (saveTimer.running && activeNotePath.length > 0) {
            saveTimer.stop()
            vaultManager.saveRawMarkdown(activeNotePath, rawEditor.text)
            saveState = "Saved"
        }
    }

    function createNewNote() {
        const targetFolder = noteListModel.selectedFolder
        const newPath = vaultManager.createNote(targetFolder, "Untitled Note")
        if (newPath.length > 0) {
            openNote(newPath)
            rawEditor.forceActiveFocus()
        }
    }

    Timer {
        id: saveTimer
        interval: 400
        repeat: false
        onTriggered: {
            if (root.activeNotePath.length > 0) {
                vaultManager.saveRawMarkdown(root.activeNotePath, rawEditor.text)
                root.saveState = "Saved"
                root.syncActiveNoteMeta()
            }
        }
    }

    Connections {
        target: vaultManager
        function onIndexUpdated() {
            root.syncActiveNoteMeta()
        }
        function onNoteDeleted(relPath) {
            if (relPath === root.activeNotePath) {
                if (noteListModel.count > 0)
                    root.openNote(noteListModel.relPathAt(0))
                else
                    root.openNote("")
            }
        }
        function onNoteMoved(oldPath, newPath) {
            if (oldPath === root.activeNotePath) {
                root.activeNotePath = newPath
                root.syncActiveNoteMeta()
            }
        }
        function onNoteExternallyModified(relPath) {
            if (relPath === root.activeNotePath && !saveTimer.running) {
                root.isLoadingNote = true
                rawEditor.text = vaultManager.readRawMarkdown(relPath)
                root.isLoadingNote = false
                root.updateWordCount(rawEditor.text)
            }
        }
    }

    Component.onCompleted: {
        if (noteListModel.count > 0) {
            openNote(noteListModel.relPathAt(0))
        }
    }

    onClosing: flushPendingSave()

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
        onActivated: root.flushPendingSave()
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
                activeNotePath: root.activeNotePath
                SplitView.preferredWidth: 280
                SplitView.minimumWidth: 220
                SplitView.maximumWidth: 440

                onNoteSelected: function(relPath) {
                    root.openNote(relPath)
                }
                onRequestNewNote: root.createNewNote()
            }

            // Pane 3: Editor Canvas Shell
            Rectangle {
                id: editorPane
                SplitView.fillWidth: true
                SplitView.minimumWidth: 360
                color: Theme.canvasBg

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    EditorHeader {
                        Layout.fillWidth: true
                        visible: root.activeNotePath.length > 0
                        noteTitle: root.activeNoteTitle
                        noteFolder: root.activeNoteFolder
                        noteTags: root.activeNoteTags
                        pinned: root.activeNotePinned

                        onTogglePinRequested: {
                            vaultManager.togglePinNote(root.activeNotePath)
                            root.syncActiveNoteMeta()
                        }
                        onAddTagRequested: function(tag) {
                            vaultManager.addTagToNote(root.activeNotePath, tag)
                            root.isLoadingNote = true
                            rawEditor.text = vaultManager.readRawMarkdown(root.activeNotePath)
                            root.isLoadingNote = false
                            root.syncActiveNoteMeta()
                        }
                        onRemoveTagRequested: function(tag) {
                            vaultManager.removeTagFromNote(root.activeNotePath, tag)
                            root.isLoadingNote = true
                            rawEditor.text = vaultManager.readRawMarkdown(root.activeNotePath)
                            root.isLoadingNote = false
                            root.syncActiveNoteMeta()
                        }
                        onTagClicked: function(tag) {
                            noteListModel.selectTag(tag)
                        }
                    }

                    // Phase 1 editor surface (replaced by virtualized WYSIWYG BlockCanvas in Phase 2)
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        // Empty state when no note selected
                        ColumnLayout {
                            anchors.centerIn: parent
                            visible: root.activeNotePath.length === 0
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
                                text: "Choose a note from the list or start a fresh one."
                                font.pixelSize: 13
                                color: Theme.textMuted
                            }
                            Button {
                                Layout.alignment: Qt.AlignHCenter
                                text: "New Note"
                                highlighted: true
                                onClicked: root.createNewNote()
                            }
                        }

                        ScrollView {
                            anchors.fill: parent
                            visible: root.activeNotePath.length > 0
                            clip: true
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                            Item {
                                width: Math.max(editorPane.width, 400)
                                implicitHeight: Math.max(editorPane.height - 60, rawEditor.implicitHeight + 96)

                                TextArea {
                                    id: rawEditor
                                    width: Math.min(parent.width - 72, 760)
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    anchors.top: parent.top
                                    anchors.topMargin: 28
                                    wrapMode: TextEdit.Wrap
                                    font.family: Theme.fontUi
                                    font.pixelSize: 15
                                    color: Theme.textPrimary
                                    selectionColor: Theme.accentSoft
                                    selectedTextColor: Theme.textPrimary
                                    placeholderText: "Start writing in plain-text Markdown..."
                                    placeholderTextColor: Theme.textMuted
                                    background: null

                                    onTextChanged: {
                                        if (!root.isLoadingNote && root.activeNotePath.length > 0) {
                                            root.saveState = "Unsaved..."
                                            root.updateWordCount(text)
                                            saveTimer.restart()
                                        }
                                    }
                                }
                            }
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
            saveState: root.saveState
            wordCount: root.wordCount
            hasActiveNote: root.activeNotePath.length > 0

            onToggleSidebar: root.showSidebar = !root.showSidebar
            onToggleNoteList: root.showNoteList = !root.showNoteList
        }
    }
}
