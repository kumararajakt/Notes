import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: bar
    implicitHeight: 28
    color: Theme.sidebarBg

    property bool showSidebar: true
    property bool showNoteList: true
    property string vaultName: ""
    property string saveState: "Saved"
    property int wordCount: 0
    property bool hasActiveNote: false
    property bool rawMarkdownMode: false

    signal toggleSidebar()
    signal toggleNoteList()
    signal toggleRawMode()
    signal historyRequested()
    signal settingsRequested()

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        color: Theme.borderSubtle
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 12
        spacing: 10

        ToolButton {
            text: bar.showSidebar ? "Hide Sidebar" : "Show Sidebar"
            font.pixelSize: 11
            implicitHeight: 22
            onClicked: bar.toggleSidebar()
        }

        ToolButton {
            text: bar.showNoteList ? "Hide List" : "Show List"
            font.pixelSize: 11
            implicitHeight: 22
            onClicked: bar.toggleNoteList()
        }

        Item { Layout.fillWidth: true }

        ToolButton {
            visible: bar.hasActiveNote
            text: gitHistory.lastSnapshotLabel
            font.pixelSize: 11
            implicitHeight: 22
            onClicked: bar.historyRequested()
            ToolTip.visible: hovered
            ToolTip.text: "Open Version History"
        }

        Label {
            visible: bar.hasActiveNote
            text: "·"
            font.pixelSize: 11
            color: Theme.textMuted
        }

        ToolButton {
            visible: bar.hasActiveNote
            text: bar.rawMarkdownMode ? "Raw Markdown" : "WYSIWYG"
            font.pixelSize: 11
            implicitHeight: 22
            onClicked: bar.toggleRawMode()
        }

        Label {
            visible: bar.hasActiveNote
            text: "·"
            font.pixelSize: 11
            color: Theme.textMuted
        }

        Label {
            visible: bar.hasActiveNote
            text: bar.wordCount + (bar.wordCount === 1 ? " word" : " words")
            font.pixelSize: 11
            color: Theme.textMuted
        }

        Label {
            visible: bar.hasActiveNote
            text: "·"
            font.pixelSize: 11
            color: Theme.textMuted
        }

        Label {
            visible: bar.hasActiveNote
            text: bar.saveState
            font.pixelSize: 11
            color: bar.saveState === "Saved" ? Theme.textMuted : Theme.accent
        }
    }
}
