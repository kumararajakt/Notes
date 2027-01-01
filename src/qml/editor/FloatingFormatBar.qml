import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: bar

    property var targetEdit: null
    property var targetController: null
    property int targetBlockIndex: -1
    property bool linkMode: false
    readonly property bool hasInputFocus: linkInput.activeFocus

    width: linkMode ? 280 : formatRow.implicitWidth + 12
    height: 36
    radius: Theme.radiusMedium
    color: Theme.elevatedBg
    border.width: 1
    border.color: Theme.borderStrong
    visible: false
    z: 210

    function openLinkMode() {
        if (!targetEdit || !targetController) return
        linkMode = true
        linkInput.text = targetController.selectionLinkHref || ""
        linkInput.forceActiveFocus()
        linkInput.selectAll()
    }

    function applyFormat(fn) {
        if (!targetEdit || !targetController) return
        const s = targetEdit.selectionStart
        const e = targetEdit.selectionEnd
        if (s === e) return
        fn(s, e)
        targetEdit.forceActiveFocus()
        targetEdit.select(s, e)
    }

    onVisibleChanged: {
        if (!visible) {
            linkMode = false
        }
    }

    // Standard formatting buttons
    RowLayout {
        id: formatRow
        anchors.centerIn: parent
        visible: !bar.linkMode
        spacing: 2

        Repeater {
            model: [
                { key: "bold",      label: "B",  bold: true,  italic: false, under: false, strike: false, mono: false, tip: "Bold (Ctrl+B)" },
                { key: "italic",    label: "I",  bold: false, italic: true,  under: false, strike: false, mono: false, tip: "Italic (Ctrl+I)" },
                { key: "underline", label: "U",  bold: false, italic: false, under: true,  strike: false, mono: false, tip: "Underline (Ctrl+U)" },
                { key: "strike",    label: "S",  bold: false, italic: false, under: false, strike: true,  mono: false, tip: "Strikethrough (Ctrl+Shift+X)" },
                { key: "code",      label: "<>", bold: false, italic: false, under: false, strike: false, mono: true,  tip: "Inline Code (Ctrl+`)" },
                { key: "highlight", label: "HL", bold: true,  italic: false, under: false, strike: false, mono: false, tip: "Highlight (Ctrl+Shift+H)" },
                { key: "link",      label: "Link", bold: false, italic: false, under: false, strike: false, mono: false, tip: "Link (Ctrl+K)" }
            ]

            delegate: Rectangle {
                id: btn
                required property var modelData
                readonly property bool isActive: {
                    if (!bar.targetController) return false
                    if (modelData.key === "bold") return bar.targetController.selectionBold
                    if (modelData.key === "italic") return bar.targetController.selectionItalic
                    if (modelData.key === "underline") return bar.targetController.selectionUnderline
                    if (modelData.key === "strike") return bar.targetController.selectionStrike
                    if (modelData.key === "code") return bar.targetController.selectionCode
                    if (modelData.key === "highlight") return bar.targetController.selectionHighlight
                    if (modelData.key === "link") return bar.targetController.selectionLinkHref.length > 0
                    return false
                }

                implicitWidth: modelData.key === "link" ? 42 : 28
                implicitHeight: 26
                radius: 5
                color: isActive ? Theme.accentSoft : (btnArea.containsMouse ? Theme.hoverBg : "transparent")

                Label {
                    anchors.centerIn: parent
                    text: btn.modelData.label
                    font.family: btn.modelData.mono ? Theme.fontMono : Theme.fontUi
                    font.pixelSize: 12
                    font.bold: btn.modelData.bold
                    font.italic: btn.modelData.italic
                    font.underline: btn.modelData.under
                    font.strikeout: btn.modelData.strike
                    color: btn.isActive ? Theme.accent : Theme.textPrimary
                }

                MouseArea {
                    id: btnArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        const k = btn.modelData.key
                        if (k === "bold") bar.applyFormat((s, e) => bar.targetController.toggleBold(s, e))
                        else if (k === "italic") bar.applyFormat((s, e) => bar.targetController.toggleItalic(s, e))
                        else if (k === "underline") bar.applyFormat((s, e) => bar.targetController.toggleUnderline(s, e))
                        else if (k === "strike") bar.applyFormat((s, e) => bar.targetController.toggleStrikethrough(s, e))
                        else if (k === "code") bar.applyFormat((s, e) => bar.targetController.toggleInlineCode(s, e))
                        else if (k === "highlight") bar.applyFormat((s, e) => bar.targetController.toggleHighlight(s, e))
                        else if (k === "link") bar.openLinkMode()
                    }
                }

                ToolTip {
                    visible: btnArea.containsMouse
                    delay: 650
                    y: -height - 8
                    x: (parent.width - width) / 2
                    text: btn.modelData.tip
                }
            }
        }
    }

    // Inline Link URL editor
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        visible: bar.linkMode
        spacing: 4

        TextField {
            id: linkInput
            Layout.fillWidth: true
            implicitHeight: 26
            font.pixelSize: 12
            placeholderText: "https://example.com"
            onAccepted: {
                bar.applyFormat((s, e) => bar.targetController.applyLink(s, e, linkInput.text))
                bar.linkMode = false
            }
            Keys.onEscapePressed: {
                bar.linkMode = false
                if (bar.targetEdit) bar.targetEdit.forceActiveFocus()
            }
        }

        ToolButton {
            text: "Apply"
            font.pixelSize: 11
            implicitHeight: 26
            onClicked: {
                bar.applyFormat((s, e) => bar.targetController.applyLink(s, e, linkInput.text))
                bar.linkMode = false
            }
        }
    }
}
