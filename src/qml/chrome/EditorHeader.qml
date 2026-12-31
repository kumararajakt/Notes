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

    signal togglePinRequested()
    signal addTagRequested(string tag)
    signal removeTagRequested(string tag)
    signal tagClicked(string tag)

    ColumnLayout {
        id: contentCol
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 24
        anchors.rightMargin: 20
        anchors.topMargin: 10
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: header.noteFolder.length > 0 ? (header.noteFolder + " / " + header.noteTitle) : header.noteTitle
                font.family: Theme.fontUi
                font.pixelSize: 12
                color: Theme.textMuted
                elide: Text.ElideMiddle
            }

            ToolButton {
                text: header.pinned ? "★ Pinned" : "☆ Pin"
                font.pixelSize: 12
                implicitHeight: 26
                onClicked: header.togglePinRequested()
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
