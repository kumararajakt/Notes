import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Item {
    id: wrapper

    property int blockIndex: -1
    property string blockType: "paragraph"
    property string markdownText: ""
    property int revision: 0
    property int indentLevel: 0
    property int listIndex: 1
    property bool checked: false
    property bool dropCap: false
    property string codeLanguage: ""
    property string imagePath: ""
    property string imageCaption: ""
    property int imageWidthPercent: 100
    property string imageAlign: "center"
    property string taskBoardSummary: ""
    property var canvas: null

    readonly property int gutterWidth: 52
    readonly property string delegateCategory: {
        if (blockType === "paragraph" && dropCap) return "dropCap"
        if (blockType === "quote") return "quote"
        if (blockType === "code") return "code"
        if (blockType === "divider") return "divider"
        if (blockType === "image") return "image"
        if (blockType === "taskBoard") return "taskBoard"
        return "text"
    }

    implicitHeight: Math.max(delegateLoader.implicitHeight, 26)

    function focusAt(cursorPos) {
        if (delegateLoader.item && typeof delegateLoader.item.focusAt === "function") {
            delegateLoader.item.focusAt(cursorPos)
        }
    }

    HoverHandler {
        id: rowHover
    }

    // Left hover gutter: "+" inserter & "⋮⋮" block menu / drag handle
    Row {
        id: gutter
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.topMargin: (wrapper.blockType === "heading1") ? 18
                         : (wrapper.blockType === "heading2") ? 12
                         : (wrapper.blockType === "heading3") ? 8
                         : 2
        spacing: 2
        opacity: (rowHover.hovered || blockMenu.opened) ? 1.0 : 0.0
        Behavior on opacity { NumberAnimation { duration: Theme.animFast } }

        Rectangle {
            width: 22
            height: 22
            radius: 4
            color: plusArea.containsMouse ? Theme.hoverBg : "transparent"

            Label {
                anchors.centerIn: parent
                text: "+"
                font.pixelSize: 15
                color: Theme.textMuted
            }

            MouseArea {
                id: plusArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (wrapper.canvas) {
                        const pt = gutter.mapToItem(wrapper.canvas, 0, gutter.height + 4)
                        wrapper.canvas.openSlashMenu(wrapper.blockIndex, "", pt.x + 28, pt.y, false)
                    }
                }
            }
        }

        Rectangle {
            width: 22
            height: 22
            radius: 4
            color: handleArea.containsMouse || blockMenu.opened ? Theme.hoverBg : "transparent"

            Label {
                anchors.centerIn: parent
                text: "⋮⋮"
                font.pixelSize: 12
                color: Theme.textMuted
            }

            MouseArea {
                id: handleArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: blockMenu.popup()
            }
        }
    }

    Menu {
        id: blockMenu

        Menu {
            title: "Turn Into"
            MenuItem { text: "Text"; onTriggered: blockDocument.convertBlockType(wrapper.blockIndex, "paragraph") }
            MenuItem { text: "Heading 1"; onTriggered: blockDocument.convertBlockType(wrapper.blockIndex, "heading1") }
            MenuItem { text: "Heading 2"; onTriggered: blockDocument.convertBlockType(wrapper.blockIndex, "heading2") }
            MenuItem { text: "Heading 3"; onTriggered: blockDocument.convertBlockType(wrapper.blockIndex, "heading3") }
            MenuSeparator {}
            MenuItem { text: "Bullet List"; onTriggered: blockDocument.convertBlockType(wrapper.blockIndex, "bulletList") }
            MenuItem { text: "Numbered List"; onTriggered: blockDocument.convertBlockType(wrapper.blockIndex, "numberedList") }
            MenuItem { text: "Checklist"; onTriggered: blockDocument.convertBlockType(wrapper.blockIndex, "checklist") }
            MenuSeparator {}
            MenuItem { text: "Quote"; onTriggered: blockDocument.convertBlockType(wrapper.blockIndex, "quote") }
            MenuItem { text: "Code Block"; onTriggered: blockDocument.convertBlockType(wrapper.blockIndex, "code") }
        }

        MenuItem {
            text: wrapper.dropCap ? "Remove Drop Cap" : "Toggle Drop Cap"
            enabled: wrapper.blockType === "paragraph"
            onTriggered: blockDocument.toggleDropCap(wrapper.blockIndex)
        }

        MenuSeparator {}

        MenuItem {
            text: "Move Up (Alt+Up)"
            enabled: wrapper.blockIndex > 0
            onTriggered: blockDocument.moveBlock(wrapper.blockIndex, wrapper.blockIndex - 1)
        }
        MenuItem {
            text: "Move Down (Alt+Down)"
            enabled: wrapper.blockIndex < blockDocument.count - 1
            onTriggered: blockDocument.moveBlock(wrapper.blockIndex, wrapper.blockIndex + 1)
        }
        MenuItem {
            text: "Duplicate"
            onTriggered: blockDocument.duplicateBlock(wrapper.blockIndex)
        }

        MenuSeparator {}

        MenuItem {
            text: "Delete Block"
            onTriggered: blockDocument.deleteBlock(wrapper.blockIndex)
        }
    }

    // Main block content area
    Loader {
        id: delegateLoader
        anchors.left: parent.left
        anchors.leftMargin: wrapper.gutterWidth
        anchors.right: parent.right
        anchors.top: parent.top

        sourceComponent: {
            if (wrapper.delegateCategory === "dropCap") return dropCapComp
            if (wrapper.delegateCategory === "quote") return quoteComp
            if (wrapper.delegateCategory === "code") return codeComp
            if (wrapper.delegateCategory === "divider") return dividerComp
            if (wrapper.delegateCategory === "image") return imageComp
            if (wrapper.delegateCategory === "taskBoard") return taskBoardComp
            return textComp
        }
    }

    Component {
        id: dropCapComp
        DropCapBlockDelegate {
            blockIndex: wrapper.blockIndex
            markdownText: wrapper.markdownText
            revision: wrapper.revision
            canvas: wrapper.canvas
        }
    }

    Component {
        id: textComp
        TextBlockDelegate {
            blockIndex: wrapper.blockIndex
            blockType: wrapper.blockType
            markdownText: wrapper.markdownText
            revision: wrapper.revision
            indentLevel: wrapper.indentLevel
            listIndex: wrapper.listIndex
            checked: wrapper.checked
            dropCap: wrapper.dropCap
            canvas: wrapper.canvas
        }
    }

    Component {
        id: quoteComp
        QuoteBlockDelegate {
            blockIndex: wrapper.blockIndex
            markdownText: wrapper.markdownText
            revision: wrapper.revision
            canvas: wrapper.canvas
        }
    }

    Component {
        id: codeComp
        CodeBlockDelegate {
            blockIndex: wrapper.blockIndex
            markdownText: wrapper.markdownText
            codeLanguage: wrapper.codeLanguage
            revision: wrapper.revision
            canvas: wrapper.canvas
        }
    }

    Component {
        id: dividerComp
        DividerBlockDelegate {
            blockIndex: wrapper.blockIndex
            canvas: wrapper.canvas
        }
    }

    Component {
        id: imageComp
        ImageBlockDelegate {
            blockIndex: wrapper.blockIndex
            imagePath: wrapper.imagePath
            imageCaption: wrapper.imageCaption
            imageWidthPercent: wrapper.imageWidthPercent
            imageAlign: wrapper.imageAlign
            canvas: wrapper.canvas
        }
    }

    Component {
        id: taskBoardComp
        TaskBoardBlockDelegate {
            blockIndex: wrapper.blockIndex
            canvas: wrapper.canvas
        }
    }
}
