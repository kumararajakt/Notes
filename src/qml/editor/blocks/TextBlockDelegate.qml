import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Item {
    id: root

    property int blockIndex: -1
    property string blockType: "paragraph"
    property string markdownText: ""
    property int revision: 0
    property int indentLevel: 0
    property int listIndex: 1
    property bool checked: false
    property bool dropCap: false
    property var canvas: null

    readonly property bool isHeading: blockType === "heading1" || blockType === "heading2" || blockType === "heading3"
    readonly property bool isList: blockType === "bulletList" || blockType === "numberedList" || blockType === "checklist"
    readonly property int fontSize: {
        if (blockType === "heading1") return 26
        if (blockType === "heading2") return 20
        if (blockType === "heading3") return 17
        return 15
    }
    readonly property int topSpace: {
        if (blockType === "heading1") return 14
        if (blockType === "heading2") return 10
        if (blockType === "heading3") return 6
        return 2
    }
    readonly property int bottomSpace: {
        if (blockType === "heading1") return 4
        if (blockType === "heading2") return 3
        if (isList) return 1
        return 4
    }

    implicitHeight: Math.max(edit.implicitHeight, 24) + topSpace + bottomSpace

    function focusAt(cursorPos) {
        edit.forceActiveFocus()
        if (cursorPos < 0 || cursorPos > edit.length) {
            edit.cursorPosition = edit.length
        } else {
            edit.cursorPosition = cursorPos
        }
    }

    function selectAllText() {
        edit.forceActiveFocus()
        edit.selectAll()
    }

    InlineFormatController {
        id: inlineCtrl
        textDocument: edit.textDocument
        blockType: root.blockType
        markdownText: root.markdownText
        revision: root.revision
        enableMarkdownShortcuts: true
        textColor: Theme.textPrimary
        accentColor: Theme.accent
        codeBackground: Theme.isDark ? Qt.rgba(1, 1, 1, 0.11) : Qt.rgba(0, 0, 0, 0.065)
        highlightBackground: Theme.isDark ? Qt.rgba(0.95, 0.78, 0.25, 0.30) : Qt.rgba(1.0, 0.88, 0.32, 0.48)
        monoFontFamily: Theme.fontMono

        onMarkdownEdited: function(newMarkdown) {
            if (root.blockIndex >= 0) {
                blockDocument.updateBlockText(root.blockIndex, newMarkdown, true)
            }
            // Live slash menu handling on paragraph blocks
            if (root.canvas && root.blockType === "paragraph" && edit.activeFocus) {
                const plain = edit.getText(0, edit.length)
                if (plain.startsWith("/") && !plain.includes(" ") && plain.length <= 24) {
                    const rect = edit.positionToRectangle(edit.cursorPosition)
                    const pt = edit.mapToItem(root.canvas, rect.x, rect.y + rect.height + 4)
                    root.canvas.openSlashMenu(root.blockIndex, plain.slice(1), pt.x, pt.y, true)
                } else if (root.canvas.slashMenuOpen && root.canvas.slashBlockIndex === root.blockIndex) {
                    root.canvas.closeSlashMenu()
                }
            }
        }

        onBlockTypeTriggered: function(newType, remainingMd, isChecked, codeLang) {
            if (root.canvas) root.canvas.closeSlashMenu()
            if (root.blockIndex >= 0) {
                blockDocument.convertBlockType(root.blockIndex, newType, remainingMd, true, isChecked, codeLang)
            }
        }

        onCursorPositionRequested: function(pos) {
            edit.cursorPosition = Math.max(0, Math.min(pos, edit.length))
        }
    }

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: root.topSpace
        anchors.leftMargin: root.isList ? root.indentLevel * 24 : 0
        spacing: 8

        // Bullet / Number / Checklist Prefix
        Item {
            visible: root.isList
            Layout.preferredWidth: root.blockType === "numberedList" ? 24 : 18
            Layout.preferredHeight: 24
            Layout.alignment: Qt.AlignTop

            // Bullet dot
            Label {
                visible: root.blockType === "bulletList"
                anchors.centerIn: parent
                text: root.indentLevel === 0 ? "•" : (root.indentLevel === 1 ? "◦" : "▪")
                font.pixelSize: root.indentLevel === 0 ? 17 : 13
                color: Theme.textSecondary
            }

            // Numbered list label
            Label {
                visible: root.blockType === "numberedList"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: root.listIndex + "."
                font.family: Theme.fontUi
                font.pixelSize: 14
                color: Theme.textSecondary
            }

            // Interactive Checklist box
            Rectangle {
                visible: root.blockType === "checklist"
                width: 16
                height: 16
                anchors.centerIn: parent
                radius: 4
                color: root.checked ? Theme.accent : "transparent"
                border.width: root.checked ? 0 : 1.5
                border.color: checkArea.containsMouse ? Theme.accent : Theme.borderStrong

                Label {
                    visible: root.checked
                    anchors.centerIn: parent
                    text: "✓"
                    font.pixelSize: 11
                    font.weight: Font.Bold
                    color: Theme.accentText
                }

                MouseArea {
                    id: checkArea
                    anchors.fill: parent
                    anchors.margins: -4
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: blockDocument.toggleChecklist(root.blockIndex)
                }
            }
        }

        // Phase 2 Drop Cap indicator chip (full wrapped QTextLayout Drop Cap lands in Phase 3)
        Rectangle {
            visible: root.blockType === "paragraph" && root.dropCap
            Layout.preferredWidth: 34
            Layout.preferredHeight: 38
            Layout.alignment: Qt.AlignTop
            radius: 6
            color: Theme.accentSoft

            Label {
                anchors.centerIn: parent
                text: edit.length > 0 ? edit.getText(0, 1).toUpperCase() : "A"
                font.family: Theme.fontSerif
                font.pixelSize: 24
                font.weight: Font.DemiBold
                color: Theme.accent
            }
        }

        // Editable Rich Text Area
        TextEdit {
            id: edit
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            wrapMode: TextEdit.Wrap
            selectByMouse: true
            persistentSelection: true
            font.family: Theme.fontUi
            font.pixelSize: root.fontSize
            font.weight: root.blockType === "heading1" ? Font.Bold
                        : (root.isHeading ? Font.DemiBold : Font.Normal)
            font.strikeout: root.blockType === "checklist" && root.checked
            color: (root.blockType === "checklist" && root.checked) ? Theme.textMuted : Theme.textPrimary
            selectionColor: Theme.accentSoft
            selectedTextColor: Theme.textPrimary
            cursorVisible: activeFocus

            // Placeholder shown cleanly on empty blocks
            Label {
                anchors.left: parent.left
                anchors.top: parent.top
                visible: edit.length === 0 && (edit.activeFocus || root.isHeading || root.blockIndex === 0)
                text: {
                    if (root.blockType === "heading1") return "Heading 1"
                    if (root.blockType === "heading2") return "Heading 2"
                    if (root.blockType === "heading3") return "Heading 3"
                    if (root.blockType === "checklist") return "To-do"
                    if (root.isList) return "List item"
                    return "Type '/' for blocks, or start writing..."
                }
                font: edit.font
                color: Theme.textMuted
                opacity: 0.7
            }

            function notifySelection() {
                if (!root.canvas) return
                inlineCtrl.inspectSelection(selectionStart, selectionEnd)
                if (activeFocus && selectionStart !== selectionEnd) {
                    const startRect = positionToRectangle(Math.min(selectionStart, selectionEnd))
                    const endRect = positionToRectangle(Math.max(selectionStart, selectionEnd))
                    const midX = (startRect.x + endRect.x) / 2
                    const topY = Math.min(startRect.y, endRect.y)
                    const pt = mapToItem(root.canvas, midX, topY)
                    root.canvas.showFloatingBar(root.blockIndex, edit, inlineCtrl, pt.x, pt.y)
                } else if (root.canvas.floatingTargetEdit === edit) {
                    root.canvas.hideFloatingBar()
                }
            }

            onActiveFocusChanged: {
                if (activeFocus && root.canvas) {
                    root.canvas.setActiveEditor(root.blockIndex, edit, inlineCtrl)
                    notifySelection()
                } else if (!activeFocus && root.canvas && root.canvas.floatingTargetEdit === edit) {
                    // Delay slightly so clicking FloatingFormatBar buttons succeeds cleanly
                    blurHideTimer.restart()
                }
            }

            onSelectionStartChanged: notifySelection()
            onSelectionEndChanged: notifySelection()
            onCursorPositionChanged: {
                if (activeFocus) {
                    inlineCtrl.inspectSelection(selectionStart, selectionEnd)
                }
            }

            Timer {
                id: blurHideTimer
                interval: 150
                onTriggered: {
                    if (!edit.activeFocus && root.canvas && !root.canvas.floatingBarFocused) {
                        root.canvas.hideFloatingBar()
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton
                propagateComposedEvents: true
                onClicked: function(mouse) {
                    if (mouse.modifiers & Qt.ControlModifier) {
                        const pos = edit.positionAt(mouse.x, mouse.y)
                        const href = inlineCtrl.linkAtPosition(pos)
                        if (href.length > 0) {
                            Qt.openUrlExternally(href)
                            mouse.accepted = true
                            return
                        }
                    }
                    mouse.accepted = false
                }
            }

            Keys.onPressed: function(event) {
                // Delegate navigation to SlashCommandMenu when open
                if (root.canvas && root.canvas.slashMenuOpen && root.canvas.slashBlockIndex === root.blockIndex) {
                    if (event.key === Qt.Key_Down) {
                        root.canvas.slashMenuMove(1)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_Up) {
                        root.canvas.slashMenuMove(-1)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        root.canvas.slashMenuAccept()
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_Escape) {
                        root.canvas.closeSlashMenu()
                        event.accepted = true
                        return
                    }
                }

                const ctrl = (event.modifiers & Qt.ControlModifier) !== 0
                const shift = (event.modifiers & Qt.ShiftModifier) !== 0
                const alt = (event.modifiers & Qt.AltModifier) !== 0

                // Inline formatting shortcuts
                if (ctrl && !alt) {
                    if (event.key === Qt.Key_B && !shift) {
                        inlineCtrl.toggleBold(edit.selectionStart, edit.selectionEnd)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_I && !shift) {
                        inlineCtrl.toggleItalic(edit.selectionStart, edit.selectionEnd)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_X && shift) {
                        inlineCtrl.toggleStrikethrough(edit.selectionStart, edit.selectionEnd)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_QuoteLeft) {
                        inlineCtrl.toggleInlineCode(edit.selectionStart, edit.selectionEnd)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_H && shift) {
                        inlineCtrl.toggleHighlight(edit.selectionStart, edit.selectionEnd)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_K && !shift) {
                        if (root.canvas && edit.selectionStart !== edit.selectionEnd) {
                            root.canvas.openLinkEditor()
                            event.accepted = true
                            return
                        }
                    }
                    if (event.key === Qt.Key_Z && !shift) {
                        blockDocument.undo()
                        event.accepted = true
                        return
                    }
                    if ((event.key === Qt.Key_Z && shift) || (event.key === Qt.Key_Y && !shift)) {
                        blockDocument.redo()
                        event.accepted = true
                        return
                    }
                }

                // Reorder block via Alt+Up / Alt+Down
                if (alt && !ctrl) {
                    if (event.key === Qt.Key_Up && root.blockIndex > 0) {
                        blockDocument.moveBlock(root.blockIndex, root.blockIndex - 1)
                        event.accepted = true
                        return
                    }
                    if (event.key === Qt.Key_Down && root.blockIndex < blockDocument.count - 1) {
                        blockDocument.moveBlock(root.blockIndex, root.blockIndex + 1)
                        event.accepted = true
                        return
                    }
                }

                // Enter splits block (Shift+Enter inserts soft newline)
                if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !shift) {
                    if (inlineCtrl.tryEnterShortcut()) {
                        event.accepted = true
                        return
                    }
                    const split = inlineCtrl.splitMarkdownAt(edit.cursorPosition)
                    blockDocument.splitBlock(root.blockIndex, split.before, split.after)
                    event.accepted = true
                    return
                }

                // Backspace at position 0 converts/outdents or merges with previous block
                if (event.key === Qt.Key_Backspace && edit.cursorPosition === 0 && edit.selectionStart === edit.selectionEnd) {
                    blockDocument.handleBackspaceAtStart(root.blockIndex)
                    event.accepted = true
                    return
                }

                // Tab / Shift+Tab indents or outdents list items
                if (event.key === Qt.Key_Tab && root.isList) {
                    if (shift) blockDocument.outdentBlock(root.blockIndex)
                    else blockDocument.indentBlock(root.blockIndex)
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_Backtab && root.isList) {
                    blockDocument.outdentBlock(root.blockIndex)
                    event.accepted = true
                    return
                }

                // Cross-block Up/Down arrow navigation at visual boundaries
                if (event.key === Qt.Key_Up && !shift && !alt && !ctrl) {
                    const rect = edit.positionToRectangle(edit.cursorPosition)
                    if (rect.y < Math.max(4, rect.height * 0.6)) {
                        if (root.canvas) root.canvas.focusAdjacentBlock(root.blockIndex, -1)
                        event.accepted = true
                        return
                    }
                }
                if (event.key === Qt.Key_Down && !shift && !alt && !ctrl) {
                    const rect = edit.positionToRectangle(edit.cursorPosition)
                    if (rect.y + rect.height >= edit.contentHeight - 4) {
                        if (root.canvas) root.canvas.focusAdjacentBlock(root.blockIndex, 1)
                        event.accepted = true
                        return
                    }
                }
            }
        }
    }
}
