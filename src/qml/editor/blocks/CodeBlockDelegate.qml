import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Item {
    id: root

    property int blockIndex: -1
    onBlockIndexChanged: {
        if (codeEdit.activeFocus && root.canvas) {
            root.canvas.setActiveEditor(root.blockIndex, codeEdit, codeCtrl)
        }
    }
    property string markdownText: ""
    property string codeLanguage: ""
    property int revision: 0
    property var canvas: null

    implicitHeight: card.implicitHeight + 10

    function focusAt(cursorPos) {
        codeEdit.forceActiveFocus()
        if (cursorPos < 0 || cursorPos > codeEdit.length) codeEdit.cursorPosition = codeEdit.length
        else codeEdit.cursorPosition = cursorPos
    }

    InlineFormatController {
        id: codeCtrl
        textDocument: codeEdit.textDocument
        blockType: "code"
        markdownText: root.markdownText
        revision: root.revision
        enableMarkdownShortcuts: false
        monoFontFamily: Theme.fontMono

        onMarkdownEdited: function(newCode) {
            if (root.blockIndex >= 0) {
                blockDocument.updateBlockText(root.blockIndex, newCode, true)
            }
        }
    }

    Rectangle {
        id: card
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 5
        implicitHeight: headerBar.implicitHeight + Math.max(codeEdit.implicitHeight, 24) + 22
        radius: Theme.radiusMedium
        color: Theme.isDark ? Qt.darker(Theme.canvasBg, 1.15) : Qt.darker(Theme.canvasBg, 1.04)
        border.width: 1
        border.color: codeEdit.activeFocus ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.5) : Theme.borderSubtle

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Top mini header: Language selector + Copy button
            RowLayout {
                id: headerBar
                Layout.fillWidth: true
                Layout.leftMargin: 10
                Layout.rightMargin: 8
                Layout.topMargin: 4
                Layout.bottomMargin: 4
                spacing: 8

                TextField {
                    id: langField
                    implicitWidth: 110
                    implicitHeight: 22
                    topPadding: 1
                    bottomPadding: 1
                    leftPadding: 6
                    rightPadding: 6
                    text: root.codeLanguage
                    placeholderText: "plain text"
                    font.family: Theme.fontMono
                    font.pixelSize: 11
                    color: Theme.textSecondary
                    background: Rectangle {
                        radius: 4
                        color: langField.activeFocus ? Theme.hoverBg : "transparent"
                    }
                    onEditingFinished: blockDocument.setCodeLanguage(root.blockIndex, text)
                }

                Item { Layout.fillWidth: true }

                ToolButton {
                    id: copyBtn
                    property bool copied: false
                    text: copied ? "Copied" : "Copy"
                    font.pixelSize: 11
                    implicitHeight: 22
                    onClicked: {
                        const prevStart = codeEdit.selectionStart
                        const prevEnd = codeEdit.selectionEnd
                        codeEdit.selectAll()
                        codeEdit.copy()
                        codeEdit.select(prevStart, prevEnd)
                        copied = true
                        copiedResetTimer.restart()
                    }
                    Timer {
                        id: copiedResetTimer
                        interval: 1200
                        onTriggered: copyBtn.copied = false
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Theme.borderSubtle
            }

            TextEdit {
                id: codeEdit
                Layout.fillWidth: true
                Layout.margins: 10
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                font.family: Theme.fontMono
                font.pixelSize: 13
                color: Theme.textPrimary
                selectionColor: Theme.accentSoft
                selectedTextColor: Theme.textPrimary

                Label {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    visible: codeEdit.length === 0
                    text: "Write code... (Ctrl+Enter to exit block)"
                    font: codeEdit.font
                    color: Theme.textMuted
                }

                onActiveFocusChanged: {
                    if (activeFocus && root.canvas) {
                        root.canvas.setActiveEditor(root.blockIndex, codeEdit, codeCtrl)
                    }
                }

                Keys.onPressed: function(event) {
                    const ctrl = (event.modifiers & Qt.ControlModifier) !== 0
                    const shift = (event.modifiers & Qt.ShiftModifier) !== 0

                    if (ctrl && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
                        blockDocument.insertBlockAfter(root.blockIndex, "paragraph")
                        event.accepted = true
                        return
                    }
                    if (ctrl && event.key === Qt.Key_Z && !shift) {
                        blockDocument.undo()
                        event.accepted = true
                        return
                    }
                    if (ctrl && ((event.key === Qt.Key_Z && shift) || event.key === Qt.Key_Y)) {
                        blockDocument.redo()
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_Tab && !shift) {
                        codeEdit.insert(codeEdit.cursorPosition, "    ")
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_Backspace && codeEdit.length === 0) {
                        blockDocument.convertBlockType(root.blockIndex, "paragraph", "", true)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_Up && !shift && !ctrl) {
                        const r = codeEdit.positionToRectangle(codeEdit.cursorPosition)
                        if (r.y < Math.max(4, r.height * 0.6)) {
                            if (root.canvas) root.canvas.focusAdjacentBlock(root.blockIndex, -1)
                            event.accepted = true
                        }
                    }
                    if (event.key === Qt.Key_Down && !shift && !ctrl) {
                        const r = codeEdit.positionToRectangle(codeEdit.cursorPosition)
                        if (r.y + r.height >= codeEdit.contentHeight - 4) {
                            if (root.canvas) root.canvas.focusAdjacentBlock(root.blockIndex, 1)
                            event.accepted = true
                        }
                    }
                }
            }
        }
    }
}
