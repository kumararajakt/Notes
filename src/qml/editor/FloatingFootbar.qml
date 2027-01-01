import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: footbar

    property var canvas: null
    property var activeEdit: null
    property var activeController: null
    property int activeBlockIndex: -1
    property string activeBlockType: "paragraph"
    property bool activeDropCap: false

    readonly property bool hasSelection: activeEdit && activeEdit.selectionStart !== activeEdit.selectionEnd

    function applyInline(fn) {
        if (!activeEdit || !activeController) return
        const s = activeEdit.selectionStart
        const e = activeEdit.selectionEnd
        if (s === e) return
        fn(s, e)
        activeEdit.forceActiveFocus()
        activeEdit.select(s, e)
    }

    function toggleOrConvertBlock(targetType) {
        const idx = activeBlockIndex >= 0 ? activeBlockIndex : Math.max(0, blockDocument.count - 1)
        if (blockDocument.count === 0) {
            blockDocument.appendBlock(targetType)
            return
        }
        const nextType = (activeBlockType === targetType) ? "paragraph" : targetType
        blockDocument.convertBlockType(idx, nextType)
    }

    function insertRichBlock(targetType) {
        const idx = activeBlockIndex >= 0 ? activeBlockIndex : Math.max(0, blockDocument.count - 1)
        if (targetType === "image") {
            if (canvas) canvas.openImagePicker(idx, -1)
            return
        }
        if (targetType === "dropcap") {
            if (idx >= 0) blockDocument.toggleDropCap(idx)
            return
        }
        if (blockDocument.count === 0) {
            blockDocument.appendBlock(targetType)
            return
        }
        // If cursor is on an empty paragraph, convert it in-place; otherwise insert right after the active block
        const isEmptyParagraph = (activeBlockType === "paragraph" && !activeDropCap
                                  && activeEdit && activeEdit.length === 0)
        if (isEmptyParagraph && idx >= 0) {
            blockDocument.convertBlockType(idx, targetType)
        } else {
            blockDocument.insertBlockAfter(idx, targetType)
        }
    }

    function cycleHeading() {
        const idx = activeBlockIndex >= 0 ? activeBlockIndex : Math.max(0, blockDocument.count - 1)
        if (blockDocument.count === 0) {
            blockDocument.appendBlock("heading1")
            return
        }
        let next = "heading1"
        if (activeBlockType === "heading1") next = "heading2"
        else if (activeBlockType === "heading2") next = "heading3"
        else if (activeBlockType === "heading3") next = "paragraph"
        blockDocument.convertBlockType(idx, next)
    }

    implicitWidth: Math.min(parent ? parent.width - 32 : 760, barRow.implicitWidth + 16)
    height: 40
    radius: 12
    color: Theme.elevatedBg
    border.width: 1
    border.color: Theme.borderStrong
    z: 220

    Flickable {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        contentWidth: barRow.implicitWidth
        contentHeight: height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.HorizontalFlick

        Row {
            id: barRow
            height: parent.height
            spacing: 2

            // Group 1: Inline Text Formatting
            Repeater {
                model: [
                    { key: "bold",      label: "B",  bold: true,  italic: false, under: false, strike: false, mono: false, tip: "Bold (Ctrl+B)" },
                    { key: "italic",    label: "I",  bold: false, italic: true,  under: false, strike: false, mono: false, tip: "Italic (Ctrl+I)" },
                    { key: "underline", label: "U",  bold: false, italic: false, under: true,  strike: false, mono: false, tip: "Underline (Ctrl+U)" },
                    { key: "strike",    label: "S",  bold: false, italic: false, under: false, strike: true,  mono: false, tip: "Strikethrough (Ctrl+Shift+X)" },
                    { key: "code",      label: "<>", bold: false, italic: false, under: false, strike: false, mono: true,  tip: "Inline Code (Ctrl+`)" },
                    { key: "highlight", label: "HL", bold: true,  italic: false, under: false, strike: false, mono: false, tip: "Highlight (Ctrl+Shift+H)" },
                    { key: "link",      label: "Link", bold: false, italic: false, under: false, strike: false, mono: false, tip: "Insert Link (Ctrl+K)" }
                ]

                delegate: Rectangle {
                    id: fmtBtn
                    required property var modelData
                    readonly property bool isActive: {
                        if (!footbar.activeController) return false
                        if (modelData.key === "bold") return footbar.activeController.selectionBold
                        if (modelData.key === "italic") return footbar.activeController.selectionItalic
                        if (modelData.key === "underline") return footbar.activeController.selectionUnderline
                        if (modelData.key === "strike") return footbar.activeController.selectionStrike
                        if (modelData.key === "code") return footbar.activeController.selectionCode
                        if (modelData.key === "highlight") return footbar.activeController.selectionHighlight
                        if (modelData.key === "link") return footbar.activeController.selectionLinkHref.length > 0
                        return false
                    }

                    anchors.verticalCenter: parent.verticalCenter
                    width: modelData.key === "link" ? 38 : 28
                    height: 28
                    radius: 6
                    opacity: footbar.hasSelection ? 1.0 : 0.48
                    color: isActive ? Theme.accentSoft : (fmtMA.containsMouse ? Theme.hoverBg : "transparent")

                    Label {
                        anchors.centerIn: parent
                        text: fmtBtn.modelData.label
                        font.family: fmtBtn.modelData.mono ? Theme.fontMono : Theme.fontUi
                        font.pixelSize: 12
                        font.bold: fmtBtn.modelData.bold
                        font.italic: fmtBtn.modelData.italic
                        font.underline: fmtBtn.modelData.under
                        font.strikeout: fmtBtn.modelData.strike
                        color: fmtBtn.isActive ? Theme.accent : Theme.textPrimary
                    }

                    MouseArea {
                        id: fmtMA
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            const k = fmtBtn.modelData.key
                            if (k === "bold") footbar.applyInline((s, e) => footbar.activeController.toggleBold(s, e))
                            else if (k === "italic") footbar.applyInline((s, e) => footbar.activeController.toggleItalic(s, e))
                            else if (k === "underline") footbar.applyInline((s, e) => footbar.activeController.toggleUnderline(s, e))
                            else if (k === "strike") footbar.applyInline((s, e) => footbar.activeController.toggleStrikethrough(s, e))
                            else if (k === "code") footbar.applyInline((s, e) => footbar.activeController.toggleInlineCode(s, e))
                            else if (k === "highlight") footbar.applyInline((s, e) => footbar.activeController.toggleHighlight(s, e))
                            else if (k === "link" && footbar.canvas && footbar.hasSelection) footbar.canvas.openLinkEditor()
                        }
                    }

                    ToolTip {
                        visible: fmtMA.containsMouse
                        delay: 650
                        y: -height - 10
                        x: (parent.width - width) / 2
                        text: fmtBtn.modelData.tip
                    }
                }
            }

            // Separator
            Item {
                width: 9
                height: 20
                anchors.verticalCenter: parent.verticalCenter
                Rectangle {
                    anchors.centerIn: parent
                    width: 1
                    height: 18
                    color: Theme.borderSubtle
                }
            }

            // Group 2: Heading, Lists, Quote, Code
            Repeater {
                model: [
                    { action: "heading",  label: "H",   tip: "Cycle Heading (H1 / H2 / H3 / Text)" },
                    { action: "bulletList",   label: "•",   tip: "Bullet List" },
                    { action: "numberedList", label: "1.",  tip: "Numbered List" },
                    { action: "checklist",    label: "☑",   tip: "Checklist" },
                    { action: "quote",        label: "❝",   tip: "Quote" },
                    { action: "code",         label: "{}",  tip: "Code Block" }
                ]

                delegate: Rectangle {
                    id: blkBtn
                    required property var modelData
                    readonly property bool isActive:
                        (modelData.action === "heading" && footbar.activeBlockType.startsWith("heading"))
                        || (modelData.action === footbar.activeBlockType)

                    anchors.verticalCenter: parent.verticalCenter
                    width: 28
                    height: 28
                    radius: 6
                    color: isActive ? Theme.accentSoft : (blkMA.containsMouse ? Theme.hoverBg : "transparent")

                    Label {
                        anchors.centerIn: parent
                        text: {
                            if (blkBtn.modelData.action === "heading") {
                                if (footbar.activeBlockType === "heading1") return "H1"
                                if (footbar.activeBlockType === "heading2") return "H2"
                                if (footbar.activeBlockType === "heading3") return "H3"
                                return "H"
                            }
                            return blkBtn.modelData.label
                        }
                        font.family: Theme.fontUi
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: blkBtn.isActive ? Theme.accent : Theme.textPrimary
                    }

                    MouseArea {
                        id: blkMA
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (blkBtn.modelData.action === "heading") footbar.cycleHeading()
                            else footbar.toggleOrConvertBlock(blkBtn.modelData.action)
                        }
                    }

                    ToolTip {
                        visible: blkMA.containsMouse
                        delay: 650
                        y: -height - 10
                        x: (parent.width - width) / 2
                        text: blkBtn.modelData.tip
                    }
                }
            }

            // Separator
            Item {
                width: 9
                height: 20
                anchors.verticalCenter: parent.verticalCenter
                Rectangle {
                    anchors.centerIn: parent
                    width: 1
                    height: 18
                    color: Theme.borderSubtle
                }
            }

            // Group 3: Insert Table, Task Board, Image, Drop Cap, Divider
            Repeater {
                model: [
                    { action: "table",     label: "⊞",   serif: false, tip: "Insert Table" },
                    { action: "taskBoard", label: "▤",   serif: false, tip: "Insert Task Board" },
                    { action: "image",     label: "IMG", serif: false, tip: "Insert Image" },
                    { action: "dropcap",   label: "A",   serif: true,  tip: "Toggle Drop Cap" },
                    { action: "divider",   label: "—",   serif: false, tip: "Insert Divider" }
                ]

                delegate: Rectangle {
                    id: insBtn
                    required property var modelData
                    readonly property bool isActive: (modelData.action === "dropcap" && footbar.activeDropCap)

                    anchors.verticalCenter: parent.verticalCenter
                    width: modelData.action === "image" ? 34 : 28
                    height: 28
                    radius: 6
                    color: isActive ? Theme.accentSoft : (insMA.containsMouse ? Theme.hoverBg : "transparent")

                    Label {
                        anchors.centerIn: parent
                        text: insBtn.modelData.label
                        font.family: insBtn.modelData.serif ? Theme.fontSerif : Theme.fontUi
                        font.pixelSize: insBtn.modelData.action === "image" ? 10 : 13
                        font.weight: Font.DemiBold
                        color: insBtn.isActive ? Theme.accent : Theme.textPrimary
                    }

                    MouseArea {
                        id: insMA
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: footbar.insertRichBlock(insBtn.modelData.action)
                    }

                    ToolTip {
                        visible: insMA.containsMouse
                        delay: 650
                        y: -height - 10
                        x: (parent.width - width) / 2
                        text: insBtn.modelData.tip
                    }
                }
            }
        }
    }
}
