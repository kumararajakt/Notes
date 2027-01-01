import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

ColumnLayout {
    id: folderTree
    spacing: 2

    property var orgDrag: null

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
            readonly property bool isValidDropTarget: {
                if (!folderTree.orgDrag || !folderTree.orgDrag.active) return false
                if (folderTree.orgDrag.kind === "folder") {
                    const src = folderTree.orgDrag.sourcePath
                    if (src === relPath || relPath.startsWith(src + "/")) return false
                }
                const pt = rowItem.mapFromItem(null, folderTree.orgDrag.x, folderTree.orgDrag.y)
                return pt.x >= 0 && pt.x <= width && pt.y >= 0 && pt.y <= height
            }

            Connections {
                target: folderTree.orgDrag
                function onXChanged() {
                    if (rowItem.isValidDropTarget) folderTree.orgDrag.setDropTarget("folder", rowItem.relPath)
                }
                function onYChanged() {
                    if (rowItem.isValidDropTarget) folderTree.orgDrag.setDropTarget("folder", rowItem.relPath)
                }
            }

            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            implicitHeight: 28
            radius: Theme.radiusSmall
            color: isValidDropTarget ? Theme.accentSoft : (selected ? Theme.accent : (rowArea.containsMouse ? Theme.hoverBg : "transparent"))
            border.width: isValidDropTarget ? 1.5 : 0
            border.color: Theme.accent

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
                    color: rowItem.selected ? Theme.accentText : Theme.textMuted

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
                    color: rowItem.selected ? Theme.accentText : Theme.textPrimary
                    elide: Text.ElideRight
                }

                Label {
                    visible: rowItem.noteCount > 0
                    text: rowItem.noteCount
                    font.pixelSize: 11
                    color: rowItem.selected ? Theme.accentText : Theme.textMuted
                }
            }

            MouseArea {
                id: rowArea
                anchors.fill: parent
                anchors.leftMargin: rowItem.hasChildren ? (24 + rowItem.depth * 14) : 0
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: draggingFolder ? Qt.ClosedHandCursor : Qt.PointingHandCursor
                property point pressPt
                property bool draggingFolder: false

                onPressed: function(mouse) {
                    pressPt = Qt.point(mouse.x, mouse.y)
                    draggingFolder = false
                }
                onPositionChanged: function(mouse) {
                    if (!(mouse.buttons & Qt.LeftButton) || !folderTree.orgDrag) return
                    const winPt = mapToItem(null, mouse.x, mouse.y)
                    if (!draggingFolder) {
                        if (Math.hypot(mouse.x - pressPt.x, mouse.y - pressPt.y) > 7) {
                            draggingFolder = true
                            folderTree.orgDrag.start("folder", rowItem.relPath, rowItem.name, winPt.x, winPt.y)
                        }
                    } else {
                        folderTree.orgDrag.move(winPt.x, winPt.y)
                    }
                }
                onReleased: function(mouse) {
                    if (draggingFolder && folderTree.orgDrag) {
                        folderTree.orgDrag.finish()
                        draggingFolder = false
                        return
                    }
                    if (mouse.button === Qt.RightButton) {
                        folderMenu.popup()
                    } else if (mouse.button === Qt.LeftButton) {
                        noteListModel.selectFolder(rowItem.relPath)
                    }
                }
                onCanceled: {
                    if (draggingFolder && folderTree.orgDrag) {
                        folderTree.orgDrag.cancel()
                        draggingFolder = false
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
