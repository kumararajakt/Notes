import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Notes 1.0

Item {
    id: rootCanvas

    signal lightboxRequested(string imageUrl, string caption)
    signal externalMarkdownImported(string relPath)

    property int maxPageWidth: 740
    property int bodyFontSize: 15
    property string dropCapSerif: "DejaVu Serif"
    readonly property alias dragCoordinator: dragCoord
    readonly property int gutterWidth: 52

    property int activeBlockIndex: -1
    property string activeBlockType: "paragraph"
    property bool activeDropCap: false
    property var activeTextEdit: null
    property var activeInlineCtrl: null

    function syncActiveBlockMeta() {
        if (activeBlockIndex >= 0 && activeBlockIndex < blockDocument.count) {
            const item = listView.itemAtIndex(activeBlockIndex)
            if (item) {
                activeBlockType = item.blockType
                activeDropCap = item.dropCap
                return
            }
        }
        activeBlockType = "paragraph"
        activeDropCap = false
    }

    // Slash menu coordination
    property bool slashMenuOpen: slashMenu.visible
    property int slashBlockIndex: -1

    // Floating format bar coordination
    property var floatingTargetEdit: floatingBar.targetEdit
    property bool floatingBarFocused: floatingBar.hasInputFocus

    property int pendingFocusRow: -1
    property int pendingFocusCursor: 0
    property int imagePickerInsertAfterRow: -1
    property int imagePickerReplaceRow: -1

    function openLightbox(imageUrl, caption) {
        lightboxRequested(imageUrl, caption)
    }

    function openImagePicker(afterRow, replaceRow) {
        imagePickerInsertAfterRow = afterRow
        imagePickerReplaceRow = (replaceRow !== undefined) ? replaceRow : -1
        imagePickerDialog.open()
    }

    function pasteClipboardImage(afterRow) {
        const rel = imageAssetManager.importClipboardImage()
        if (rel.length > 0) {
            blockDocument.insertImageAfter(afterRow, rel, "")
            return true
        }
        return false
    }

    FileDialog {
        id: imagePickerDialog
        title: "Choose Image"
        nameFilters: ["Image files (*.png *.jpg *.jpeg *.webp *.gif *.svg *.bmp)"]
        onAccepted: {
            const rel = imageAssetManager.importImageFile(selectedFile.toString())
            if (rel.length === 0) return
            if (rootCanvas.imagePickerReplaceRow >= 0) {
                blockDocument.replaceImage(rootCanvas.imagePickerReplaceRow, rel)
            } else {
                blockDocument.insertImageAfter(rootCanvas.imagePickerInsertAfterRow, rel, "")
            }
        }
    }

    function setActiveBlock(row) {
        if (activeBlockIndex !== row) {
            activeBlockIndex = row
            syncActiveBlockMeta()
        }
    }

    function setActiveEditor(row, edit, ctrl) {
        activeBlockIndex = row
        activeTextEdit = edit
        activeInlineCtrl = ctrl
        syncActiveBlockMeta()
    }

    function openSlashMenu(blockIndex, query, px, py, replaceCurrent) {
        slashBlockIndex = blockIndex
        slashMenu.query = query
        slashMenu.replaceCurrentBlock = replaceCurrent
        slashMenu.currentIndex = 0
        slashMenu.x = Math.max(12, Math.min(px, rootCanvas.width - slashMenu.width - 12))
        const fitsBelow = (py + slashMenu.height + 12) <= rootCanvas.height
        slashMenu.y = fitsBelow ? py : Math.max(12, py - slashMenu.height - 32)
        slashMenu.visible = true
    }

    function closeSlashMenu() {
        slashMenu.visible = false
        slashBlockIndex = -1
    }

    function slashMenuMove(delta) {
        slashMenu.moveSelection(delta)
    }

    function slashMenuAccept() {
        slashMenu.acceptCurrent()
    }

    function showFloatingBar(blockIndex, edit, ctrl, midX, topY) {
        floatingBar.targetBlockIndex = blockIndex
        floatingBar.targetEdit = edit
        floatingBar.targetController = ctrl
        floatingBar.x = Math.max(12, Math.min(midX - floatingBar.width / 2, rootCanvas.width - floatingBar.width - 12))
        floatingBar.y = Math.max(8, topY - floatingBar.height - 8)
        floatingBar.visible = true
    }

    function hideFloatingBar() {
        floatingBar.visible = false
    }

    function openLinkEditor() {
        if (!floatingBar.visible && activeTextEdit && activeInlineCtrl) {
            const s = activeTextEdit.positionToRectangle(activeTextEdit.selectionStart)
            const pt = activeTextEdit.mapToItem(rootCanvas, s.x, s.y)
            showFloatingBar(activeBlockIndex, activeTextEdit, activeInlineCtrl, pt.x, pt.y)
        }
        floatingBar.openLinkMode()
    }

    function focusBlock(row, cursorPos) {
        if (row < 0 || row >= blockDocument.count) return
        listView.forceLayout()
        listView.positionViewAtIndex(row, ListView.Contain)
        const item = listView.itemAtIndex(row)
        if (item && typeof item.focusAt === "function") {
            pendingFocusRow = -1
            item.focusAt(cursorPos)
        } else {
            pendingFocusRow = row
            pendingFocusCursor = cursorPos
            deferredFocusTimer.restart()
        }
    }

    function focusAdjacentBlock(fromRow, delta) {
        const target = fromRow + delta
        if (target < 0) {
            if (listView.headerItem && typeof listView.headerItem.focusTitle === "function") {
                listView.headerItem.focusTitle()
            }
            return
        }
        if (target >= blockDocument.count) return
        focusBlock(target, delta < 0 ? -1 : 0)
    }

    Timer {
        id: deferredFocusTimer
        interval: 25
        repeat: false
        onTriggered: {
            if (rootCanvas.pendingFocusRow >= 0 && rootCanvas.pendingFocusRow < blockDocument.count) {
                listView.forceLayout()
                listView.positionViewAtIndex(rootCanvas.pendingFocusRow, ListView.Contain)
                const item = listView.itemAtIndex(rootCanvas.pendingFocusRow)
                if (item && typeof item.focusAt === "function") {
                    item.focusAt(rootCanvas.pendingFocusCursor)
                }
                rootCanvas.pendingFocusRow = -1
            }
        }
    }

    Connections {
        target: blockDocument
        function onFocusBlockRequested(row, cursorPos) {
            rootCanvas.focusBlock(row, cursorPos)
        }
        function onDataChanged() {
            rootCanvas.syncActiveBlockMeta()
        }
        function onModelReset() {
            rootCanvas.syncActiveBlockMeta()
        }
        function onNoteLoaded() {
            rootCanvas.closeSlashMenu()
            rootCanvas.hideFloatingBar()
            dragCoord.clearSelection()
            dragCoord.cancelDrag()
            listView.contentY = 0
            rootCanvas.activeBlockIndex = 0
            rootCanvas.syncActiveBlockMeta()
        }
    }

    // External OS File Drop Area (drop images or .md files right onto any slot!)
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]

        function isImageUrl(u) {
            return /\.(png|jpe?g|webp|gif|svg|bmp)$/i.test(u)
        }
        function isMarkdownUrl(u) {
            return /\.(md|markdown)$/i.test(u)
        }

        onEntered: function(drag) {
            if (!drag.hasUrls || drag.urls.length === 0) {
                drag.accepted = false
                return
            }
            const first = drag.urls[0].toString()
            if (isImageUrl(first) || isMarkdownUrl(first)) {
                drag.accepted = true
                const lbl = isImageUrl(first) ? "Drop image here" : "Import Markdown note"
                dragCoord.updateExternalDrop(drag.x, drag.y, lbl)
            } else {
                drag.accepted = false
            }
        }
        onPositionChanged: function(drag) {
            dragCoord.updatePointer(drag.x, drag.y)
        }
        onExited: {
            dragCoord.cancelDrag()
        }
        onDropped: function(drop) {
            const insertAt = Math.max(0, dragCoord.dropInsertRow)
            dragCoord.cancelDrag()
            if (!drop.hasUrls) return

            let afterRow = insertAt - 1
            let lastImportedNote = ""
            for (let i = 0; i < drop.urls.length; ++i) {
                const u = drop.urls[i].toString()
                if (isImageUrl(u)) {
                    const rel = imageAssetManager.importImageFile(u)
                    if (rel.length > 0) {
                        afterRow = blockDocument.insertImageAfter(afterRow, rel, "")
                    }
                } else if (isMarkdownUrl(u)) {
                    const imported = vaultManager.importExternalMarkdownFile(u, noteListModel.selectedFolder)
                    if (imported.length > 0) {
                        lastImportedNote = imported
                    }
                }
            }
            if (lastImportedNote.length > 0) {
                rootCanvas.externalMarkdownImported(lastImportedNote)
            }
        }
    }

    // Virtualized High-Speed Block ListView
    ListView {
        id: listView
        anchors.fill: parent
        clip: true
        cacheBuffer: 1400
        boundsBehavior: Flickable.StopAtBounds
        spacing: 2
        model: blockDocument

        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        readonly property real contentColumnWidth: Math.min(width - 48, rootCanvas.maxPageWidth + rootCanvas.gutterWidth)
        readonly property real contentColumnX: Math.max(12, (width - contentColumnWidth) / 2 - rootCanvas.gutterWidth / 2)
        readonly property int bodyFontSize: rootCanvas.bodyFontSize
        readonly property string dropCapSerif: rootCanvas.dropCapSerif

        // Editable Note Title directly at top of page
        header: Item {
            width: listView.width
            height: titleField.implicitHeight + 44

            function focusTitle() {
                titleField.forceActiveFocus()
                titleField.cursorPosition = titleField.length
            }

            TextEdit {
                id: titleField
                x: listView.contentColumnX + rootCanvas.gutterWidth
                y: 26
                width: listView.contentColumnWidth - rootCanvas.gutterWidth
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                font.family: Theme.fontUi
                font.pixelSize: 30
                font.weight: Font.Bold
                color: Theme.textPrimary
                selectionColor: Theme.accentSoft
                selectedTextColor: Theme.textPrimary

                property bool syncingTitle: false

                function refreshFromModel() {
                    if (text !== blockDocument.title && !activeFocus) {
                        syncingTitle = true
                        text = blockDocument.title
                        syncingTitle = false
                    }
                }

                Component.onCompleted: {
                    syncingTitle = true
                    text = blockDocument.title
                    syncingTitle = false
                }

                Connections {
                    target: blockDocument
                    function onNoteLoaded() {
                        titleField.syncingTitle = true
                        titleField.text = blockDocument.title
                        titleField.syncingTitle = false
                    }
                    function onMetadataChanged() {
                        titleField.refreshFromModel()
                    }
                }

                onTextChanged: {
                    if (!syncingTitle) {
                        blockDocument.title = text
                    }
                }

                Label {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    visible: titleField.length === 0
                    text: "Untitled Note"
                    font: titleField.font
                    color: Theme.textMuted
                    opacity: 0.65
                }

                Keys.onPressed: function(event) {
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Down) {
                        rootCanvas.focusBlock(0, 0)
                        event.accepted = true
                    }
                }
            }
        }

        // Clickable empty canvas bottom area to focus/append a new paragraph effortlessly
        footer: Item {
            width: listView.width
            height: Math.max(180, listView.height * 0.35)

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    rootCanvas.closeSlashMenu()
                    const last = blockDocument.count - 1
                    if (last >= 0) {
                        const item = listView.itemAtIndex(last)
                        if (item && item.blockType === "paragraph" && item.markdownText.length === 0) {
                            rootCanvas.focusBlock(last, 0)
                            return
                        }
                    }
                    blockDocument.appendBlock("paragraph")
                }
            }
        }

        delegate: Item {
            id: slot
            required property int index
            required property var blockId
            required property string blockType
            required property string markdownText
            required property int revision
            required property int indentLevel
            required property int listIndex
            required property bool checked
            required property bool dropCap
            required property string codeLanguage
            required property string imagePath
            required property string imageCaption
            required property int imageWidthPercent
            required property string imageAlign
            required property string taskBoardSummary

            width: listView.width
            height: wrapperItem.implicitHeight

            function focusAt(cursorPos) {
                wrapperItem.focusAt(cursorPos)
            }

            BlockWrapper {
                id: wrapperItem
                x: listView.contentColumnX
                width: listView.contentColumnWidth
                blockIndex: slot.index
                blockType: slot.blockType
                markdownText: slot.markdownText
                revision: slot.revision
                indentLevel: slot.indentLevel
                listIndex: slot.listIndex
                checked: slot.checked
                dropCap: slot.dropCap
                codeLanguage: slot.codeLanguage
                imagePath: slot.imagePath
                imageCaption: slot.imageCaption
                imageWidthPercent: slot.imageWidthPercent
                imageAlign: slot.imageAlign
                taskBoardSummary: slot.taskBoardSummary
                canvas: rootCanvas
                dragCoordinator: dragCoord
                bodyFontSize: listView.bodyFontSize
                dropCapSerif: listView.dropCapSerif
            }
        }
    }

    // Unified Drag-and-Drop Coordinator (Blocks, Multi-Block, Cross-Board, OS Files)
    DragCoordinator {
        id: dragCoord
        listView: listView
        canvas: rootCanvas
    }

    // Slash Command & "+" Block Inserter Overlay
    SlashCommandMenu {
        id: slashMenu

        onCommandChosen: function(blockType, shouldDropCap) {
            const targetIdx = rootCanvas.slashBlockIndex
            const replace = slashMenu.replaceCurrentBlock
            rootCanvas.closeSlashMenu()

            if (targetIdx < 0) return

            if (blockType === "image") {
                if (replace) {
                    blockDocument.updateBlockText(targetIdx, "", false)
                }
                rootCanvas.openImagePicker(targetIdx, -1)
                return
            }

            if (replace) {
                blockDocument.convertBlockType(targetIdx, blockType, "", true)
                if (shouldDropCap) {
                    blockDocument.toggleDropCap(targetIdx)
                }
            } else {
                const insertedRow = blockDocument.insertBlockAfter(targetIdx, blockType)
                if (shouldDropCap) {
                    blockDocument.toggleDropCap(insertedRow)
                }
            }
        }

        onDismissed: rootCanvas.closeSlashMenu()
    }

    // Floating Selection Format Toolbar
    FloatingFormatBar {
        id: floatingBar
    }

    // Floating Bottom Formatting & Insert Footbar
    FloatingFootbar {
        id: floatingFootbar
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
        anchors.horizontalCenter: parent.horizontalCenter
        canvas: rootCanvas
        activeEdit: rootCanvas.activeTextEdit
        activeController: rootCanvas.activeInlineCtrl
        activeBlockIndex: rootCanvas.activeBlockIndex
        activeBlockType: rootCanvas.activeBlockType
        activeDropCap: rootCanvas.activeDropCap
    }
}
