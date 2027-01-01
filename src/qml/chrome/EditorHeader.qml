import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: header
    implicitHeight: contentCol.implicitHeight + 16
    color: "transparent"

    property string noteTitle: ""
    property string noteFolder: ""
    property var noteTags: []
    property bool pinned: false
    property bool canUndo: false
    property bool canRedo: false
    property bool rawMarkdownMode: false
    property bool dirty: false
    property int wordCount: 0

    signal togglePinRequested()
    signal addTagRequested(string tag)
    signal removeTagRequested(string tag)
    signal tagClicked(string tag)
    signal undoRequested()
    signal redoRequested()
    signal toggleRawModeRequested()
    signal historyRequested()
    signal checkpointRequested()
    signal exportSelfContainedRequested()
    signal deleteNoteRequested()

    ColumnLayout {
        id: contentCol
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 24
        anchors.rightMargin: 16
        anchors.topMargin: 8
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            Label {
                Layout.fillWidth: true
                text: header.noteFolder.length > 0 ? (header.noteFolder + " / " + header.noteTitle) : header.noteTitle
                font.family: Theme.fontUi
                font.pixelSize: 12
                color: Theme.textMuted
                elide: Text.ElideMiddle
            }

            Label {
                text: header.dirty ? "Saving..." : (header.wordCount + (header.wordCount === 1 ? " word" : " words"))
                font.pixelSize: 11
                color: header.dirty ? Theme.accent : Theme.textMuted
                rightPadding: 4
            }

            ToolButton {
                text: "↶"
                enabled: header.canUndo && !header.rawMarkdownMode
                implicitWidth: 26
                implicitHeight: 26
                onClicked: header.undoRequested()
                ToolTip { visible: parent.hovered; delay: 650; y: parent.height + 6; text: "Undo (Ctrl+Z)" }
            }

            ToolButton {
                text: "↷"
                enabled: header.canRedo && !header.rawMarkdownMode
                implicitWidth: 26
                implicitHeight: 26
                onClicked: header.redoRequested()
                ToolTip { visible: parent.hovered; delay: 650; y: parent.height + 6; text: "Redo (Ctrl+Shift+Z)" }
            }

            ToolButton {
                text: header.rawMarkdownMode ? "Visual" : "MD"
                font.pixelSize: 11
                implicitHeight: 26
                checked: header.rawMarkdownMode
                onClicked: header.toggleRawModeRequested()
                ToolTip { visible: parent.hovered; delay: 650; y: parent.height + 6; text: "Toggle Raw Markdown Source (Ctrl+Shift+M)" }
            }

            ToolButton {
                visible: gitHistory.enabled
                text: "History"
                font.pixelSize: 11
                implicitHeight: 26
                onClicked: header.historyRequested()
                ToolTip { visible: parent.hovered; delay: 650; y: parent.height + 6; text: "Open Version History" }
            }

            ToolButton {
                text: header.pinned ? "★ Pinned" : "☆ Pin"
                font.pixelSize: 12
                implicitHeight: 26
                onClicked: header.togglePinRequested()
            }

            ToolButton {
                id: moreBtn
                text: "⋯"
                font.pixelSize: 14
                implicitWidth: 26
                implicitHeight: 26
                onClicked: noteActionsMenu.popup(moreBtn, moreBtn.width - noteActionsMenu.width, moreBtn.height + 4)

                Menu {
                    id: noteActionsMenu
                    width: 250
                    MenuItem {
                        text: "Save Version Checkpoint (Ctrl+Shift+S)"
                        onTriggered: header.checkpointRequested()
                    }
                    MenuItem {
                        text: "Export Self-Contained Markdown..."
                        onTriggered: header.exportSelfContainedRequested()
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: "Move Note to Trash"
                        onTriggered: header.deleteNoteRequested()
                    }
                }
            }
        }

        // Interactive tag pills row
        Flow {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: header.noteTags || []

                Rectangle {
                    id: pill
                    required property string modelData
                    radius: 10
                    color: Theme.accentSoft
                    implicitWidth: pillRow.implicitWidth + 14
                    implicitHeight: 22

                    RowLayout {
                        id: pillRow
                        anchors.centerIn: parent
                        spacing: 4

                        Label {
                            text: "#" + pill.modelData
                            font.pixelSize: 11
                            color: Theme.accent

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: header.tagClicked(pill.modelData)
                            }
                        }

                        Label {
                            text: "×"
                            font.pixelSize: 11
                            color: Theme.textMuted

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: header.removeTagRequested(pill.modelData)
                            }
                        }
                    }
                }
            }

            TextField {
                id: addTagField
                implicitWidth: 110
                implicitHeight: 22
                topPadding: 1
                bottomPadding: 1
                leftPadding: 8
                rightPadding: 8
                font.pixelSize: 11
                placeholderText: "+ add tag"
                onAccepted: {
                    if (text.trim().length > 0) {
                        header.addTagRequested(text.trim())
                        text = ""
                    }
                }
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Theme.borderSubtle
    }
}
