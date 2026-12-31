import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

ColumnLayout {
    id: folderTree
    spacing: 2

    signal requestNewSubfolder(string parentFolder)
    signal requestRenameFolder(string relFolder)

    Label {
        visible: folderTreeModel.count === 0
        Layout.leftMargin: 18
        Layout.topMargin: 4
        text: "No folders yet"
        font.pixelSize: 12
        color: Theme.textMuted
    }

    Repeater {
        model: folderTreeModel

        delegate: Rectangle {
            id: rowItem
            required property string name
            required property string relPath
            required property int depth
            required property int noteCount
            required property bool hasChildren
            required property bool expanded

            readonly property bool selected: noteListModel.selectedFolder === relPath

            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            implicitHeight: 28
            radius: Theme.radiusSmall
            color: selected ? Theme.accentSoft : (rowArea.containsMouse ? Theme.hoverBg : "transparent")

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8 + rowItem.depth * 14
                anchors.rightMargin: 10
                spacing: 4

                // Disclosure triangle
                Label {
                    Layout.preferredWidth: 14
                    horizontalAlignment: Text.AlignHCenter
                    text: rowItem.hasChildren ? (rowItem.expanded ? "▾" : "▸") : ""
                    font.pixelSize: 11
                    color: Theme.textMuted

                    MouseArea {
                        anchors.fill: parent
                        enabled: rowItem.hasChildren
                        cursorShape: Qt.PointingHandCursor
                        onClicked: folderTreeModel.toggleExpanded(rowItem.relPath)
                    }
                }

                Label {
                    Layout.fillWidth: true
                    text: rowItem.name
                    font.family: Theme.fontUi
                    font.pixelSize: 13
                    font.weight: rowItem.selected ? Font.DemiBold : Font.Normal
                    color: rowItem.selected ? Theme.accent : Theme.textPrimary
                    elide: Text.ElideRight
                }

                Label {
                    visible: rowItem.noteCount > 0
                    text: rowItem.noteCount
                    font.pixelSize: 11
                    color: Theme.textMuted
                }
            }

            MouseArea {
                id: rowArea
                anchors.fill: parent
                anchors.leftMargin: rowItem.hasChildren ? (24 + rowItem.depth * 14) : 0
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: Qt.PointingHandCursor
                onClicked: function(mouse) {
                    if (mouse.button === Qt.RightButton) {
                        folderMenu.popup()
                    } else {
                        noteListModel.selectFolder(rowItem.relPath)
                    }
                }
            }

            Menu {
                id: folderMenu
                MenuItem {
                    text: "New Subfolder..."
                    onTriggered: folderTree.requestNewSubfolder(rowItem.relPath)
                }
                MenuItem {
                    text: "Rename..."
                    onTriggered: folderTree.requestRenameFolder(rowItem.relPath)
                }
                MenuSeparator {}
                MenuItem {
                    text: "Move to Trash"
                    onTriggered: vaultManager.deleteFolder(rowItem.relPath)
                }
            }
        }
    }
}
