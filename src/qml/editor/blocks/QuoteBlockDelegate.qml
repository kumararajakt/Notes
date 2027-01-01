import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Item {
    id: root

    property int blockIndex: -1
    onBlockIndexChanged: {
        if (edit.activeFocus && root.canvas) {
            root.canvas.setActiveEditor(root.blockIndex, edit, inlineCtrl)
        }
    }
    property string markdownText: ""
    property int revision: 0
    property var canvas: null

    implicitHeight: Math.max(edit.implicitHeight, 24) + 16

    function focusAt(cursorPos) {
        edit.forceActiveFocus()
        if (cursorPos < 0 || cursorPos > edit.length) edit.cursorPosition = edit.length
        else edit.cursorPosition = cursorPos
    }

    InlineFormatController {
        id: inlineCtrl
        textDocument: edit.textDocument
        blockType: "quote"
        markdownText: root.markdownText
        revision: root.revision
        enableMarkdownShortcuts: true
        textColor: Theme.textSecondary
        accentColor: Theme.accent
        codeBackground: Theme.isDark ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(0, 0, 0, 0.065)
        highlightBackground: Theme.isDark ? Qt.rgba(0.95, 0.78, 0.25, 0.30) : Qt.rgba(1.0, 0.88, 0.32, 0.48)
        monoFontFamily: Theme.fontMono

        onMarkdownEdited: function(newMarkdown) {
            if (root.blockIndex >= 0) {
                blockDocument.updateBlockText(root.blockIndex, newMarkdown, true)
            }
        }

        onCursorPositionRequested: function(pos) {
            edit.cursorPosition = Math.max(0, Math.min(pos, edit.length))
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.topMargin: 4
        anchors.bottomMargin: 4
        radius: Theme.radiusSmall
        color: Theme.isDark ? Qt.rgba(1, 1, 1, 0.03) : Qt.rgba(0, 0, 0, 0.025)

        Rectangle {
            width: 3
            radius: 2
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            color: Theme.accent
        }

        TextEdit {
            id: edit
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 16
            anchors.rightMargin: 12
            anchors.topMargin: 4
            wrapMode: TextEdit.Wrap
            selectByMouse: true
            persistentSelection: true
            font.family: Theme.fontUi
            font.pixelSize: 15
            font.italic: true
            color: Theme.textSecondary
            selectionColor: Theme.accentSoft
            selectedTextColor: Theme.textPrimary

            Label {
                anchors.left: parent.left
                anchors.top: parent.top
                visible: edit.length === 0
                text: "Quote..."
                font: edit.font
                color: Theme.textMuted
            }

            function notifySelection() {
                if (!root.canvas) return
                inlineCtrl.inspectSelection(selectionStart, selectionEnd)
                if (activeFocus && selectionStart !== selectionEnd) {
                    const s = positionToRectangle(Math.min(selectionStart, selectionEnd))
                    const e = positionToRectangle(Math.max(selectionStart, selectionEnd))
                    const pt = mapToItem(root.canvas, (s.x + e.x) / 2, Math.min(s.y, e.y))
                    root.canvas.showFloatingBar(root.blockIndex, edit, inlineCtrl, pt.x, pt.y)
                } else if (root.canvas.floatingTargetEdit === edit) {
                    root.canvas.hideFloatingBar()
                }
            }

            onActiveFocusChanged: {
                if (activeFocus && root.canvas) {
                    root.canvas.setActiveEditor(root.blockIndex, edit, inlineCtrl)
                    notifySelection()
                }
            }
            onSelectionStartChanged: notifySelection()
            onSelectionEndChanged: notifySelection()

            Keys.onPressed: function(event) {
                const ctrl = (event.modifiers & Qt.ControlModifier) !== 0
                const shift = (event.modifiers & Qt.ShiftModifier) !== 0
                if (ctrl) {
                    if (event.key === Qt.Key_B) { inlineCtrl.toggleBold(edit.selectionStart, edit.selectionEnd); event.accepted = true; return }
                    if (event.key === Qt.Key_I) { inlineCtrl.toggleItalic(edit.selectionStart, edit.selectionEnd); event.accepted = true; return }
                    if (event.key === Qt.Key_Z && !shift) { blockDocument.undo(); event.accepted = true; return }
                    if ((event.key === Qt.Key_Z && shift) || event.key === Qt.Key_Y) { blockDocument.redo(); event.accepted = true; return }
                }
                if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !shift) {
                    const split = inlineCtrl.splitMarkdownAt(edit.cursorPosition)
                    blockDocument.splitBlock(root.blockIndex, split.before, split.after)
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_Backspace && edit.cursorPosition === 0 && edit.selectionStart === edit.selectionEnd) {
                    blockDocument.handleBackspaceAtStart(root.blockIndex)
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_Up && !shift && !ctrl) {
                    const r = edit.positionToRectangle(edit.cursorPosition)
                    if (r.y < Math.max(4, r.height * 0.6)) {
                        if (root.canvas) root.canvas.focusAdjacentBlock(root.blockIndex, -1)
                        event.accepted = true
                    }
                }
                if (event.key === Qt.Key_Down && !shift && !ctrl) {
                    const r = edit.positionToRectangle(edit.cursorPosition)
                    if (r.y + r.height >= edit.contentHeight - 4) {
                        if (root.canvas) root.canvas.focusAdjacentBlock(root.blockIndex, 1)
                        event.accepted = true
                    }
                }
            }
        }
    }
}
