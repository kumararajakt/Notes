import QtQuick
import Notes 1.0

Item {
    id: root

    property int blockIndex: -1
    onBlockIndexChanged: {
        if (dropCapItem.activeFocus && root.canvas) {
            root.canvas.setActiveEditor(root.blockIndex, dropCapItem, dropCapItem.formatController)
        }
    }
    property string markdownText: ""
    property int revision: 0
    property int bodyFontSize: 15
    property string dropCapSerif: "DejaVu Serif"
    property var canvas: null

    implicitHeight: dropCapItem.implicitHeight + 12

    function focusAt(cursorPos) {
        dropCapItem.focusAt(cursorPos)
    }

    DropCapParagraphItem {
        id: dropCapItem
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 6
        height: implicitHeight

        markdownText: root.markdownText
        revision: root.revision
        fontFamily: Theme.fontUi
        serifFontFamily: root.dropCapSerif
        monoFontFamily: Theme.fontMono
        fontSize: root.bodyFontSize
        textColor: Theme.textPrimary
        accentColor: Theme.accent
        selectionColor: Theme.accentSoft
        codeBackground: Theme.isDark ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(0, 0, 0, 0.065)
        highlightBackground: Theme.isDark ? Qt.rgba(0.95, 0.78, 0.25, 0.30) : Qt.rgba(1.0, 0.88, 0.32, 0.48)
        placeholderColor: Theme.textMuted

        function notifySelection() {
            if (!root.canvas) return
            if (activeFocus && selectionStart !== selectionEnd) {
                const s = positionToRectangle(selectionStart)
                const e = positionToRectangle(selectionEnd)
                const pt = mapToItem(root.canvas, (s.x + e.x) / 2, Math.min(s.y, e.y))
                root.canvas.showFloatingBar(root.blockIndex, dropCapItem, dropCapItem.formatController, pt.x, pt.y)
            } else if (root.canvas.floatingTargetEdit === dropCapItem) {
                root.canvas.hideFloatingBar()
            }
        }

        onActiveFocusChanged: {
            if (activeFocus && root.canvas) {
                root.canvas.setActiveEditor(root.blockIndex, dropCapItem, dropCapItem.formatController)
                notifySelection()
            } else if (!activeFocus && root.canvas && root.canvas.floatingTargetEdit === dropCapItem) {
                blurHideTimer.restart()
            }
        }

        onSelectionChanged: notifySelection()

        onMarkdownEdited: function(newMarkdown) {
            if (root.blockIndex >= 0) {
                blockDocument.updateBlockText(root.blockIndex, newMarkdown, true)
            }
        }
        onSplitRequested: function(beforeMd, afterMd) {
            if (root.blockIndex >= 0) {
                blockDocument.splitBlock(root.blockIndex, beforeMd, afterMd)
            }
        }
        onBackspaceAtStartRequested: {
            if (root.blockIndex >= 0) {
                blockDocument.handleBackspaceAtStart(root.blockIndex)
            }
        }
        onNavigateAdjacentRequested: function(delta) {
            if (root.canvas) root.canvas.focusAdjacentBlock(root.blockIndex, delta)
        }
        onUndoRequested: blockDocument.undo()
        onRedoRequested: blockDocument.redo()
        onPasteImageRequested: {
            if (root.canvas) root.canvas.pasteClipboardImage(root.blockIndex)
        }
        onOpenLinkEditorRequested: {
            if (root.canvas) root.canvas.openLinkEditor()
        }

        Timer {
            id: blurHideTimer
            interval: 150
            onTriggered: {
                if (!dropCapItem.activeFocus && root.canvas && !root.canvas.floatingBarFocused) {
                    root.canvas.hideFloatingBar()
                }
            }
        }
    }
}
