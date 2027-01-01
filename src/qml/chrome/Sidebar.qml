import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: sidebar
    color: Theme.sidebarBg

    property var orgDrag: null

    signal requestSwitchVault()
    signal requestQuickSwitcher()
    signal requestSettings()
    signal requestNewFolder(string parentFolder)
    signal requestRenameFolder(string relFolder)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Vault header
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: vaultManager.vaultName
                    font.family: Theme.fontUi
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: Theme.textPrimary
                    elide: Text.ElideRight
                }

                ToolButton {
                    id: vaultSwitchBtn
                    text: "Switch"
                    font.pixelSize: 11
                    implicitHeight: 26
                    onClicked: sidebar.requestSwitchVault()
                    ToolTip.visible: hovered
                    ToolTip.text: "Open another Vault folder (" + vaultManager.vaultPath + ")"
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

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                width: sidebar.width
                spacing: 4

                Item { height: 6 }

                // Smart Views
                Repeater {
                    model: [
                        { label: "All Notes", viewId: 0, count: vaultManager.totalNotes },
                        { label: "Pinned",    viewId: 1, count: vaultManager.pinnedNotes },
                        { label: "Recent",    viewId: 2, count: -1 },
                        { label: "Untagged",  viewId: 3, count: vaultManager.untaggedNotes }
                    ]

                    delegate: Rectangle {
                        id: smartRow
                        required property var modelData
                        readonly property bool selected:
                            noteListModel.selectedFolder === ""
                            && noteListModel.selectedTag === ""
                            && noteListModel.smartView === modelData.viewId

                        Layout.fillWidth: true
                        Layout.leftMargin: 8
                        Layout.rightMargin: 8
                        implicitHeight: 30
                        radius: Theme.radiusSmall
                        color: selected ? Theme.accentSoft : (smartArea.containsMouse ? Theme.hoverBg : "transparent")

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 8

                            Label {
                                Layout.fillWidth: true
                                text: smartRow.modelData.label
                                font.family: Theme.fontUi
                                font.pixelSize: 13
                                font.weight: smartRow.selected ? Font.DemiBold : Font.Normal
                                color: smartRow.selected ? Theme.accent : Theme.textPrimary
                                elide: Text.ElideRight
                            }

                            Label {
                                visible: smartRow.modelData.count >= 0
                                text: smartRow.modelData.count
                                font.pixelSize: 11
                                color: Theme.textMuted
                            }
                        }

                        MouseArea {
                            id: smartArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: noteListModel.selectSmartView(smartRow.modelData.viewId)
                        }
                    }
                }

                // Folders Section Header (also acts as Vault Root drop target!)
                Rectangle {
                    id: foldersHeaderRow
                    Layout.fillWidth: true
                    Layout.topMargin: 12
                    Layout.leftMargin: 8
                    Layout.rightMargin: 8
                    implicitHeight: 26
                    radius: Theme.radiusSmall
                    color: rootDropHovered ? Theme.accentSoft : "transparent"
                    border.width: rootDropHovered ? 1 : 0
                    border.color: Theme.accent

                    readonly property bool rootDropHovered: {
                        if (!sidebar.orgDrag || !sidebar.orgDrag.active) return false
                        const pt = foldersHeaderRow.mapFromItem(null, sidebar.orgDrag.x, sidebar.orgDrag.y)
                        return pt.x >= 0 && pt.x <= width && pt.y >= 0 && pt.y <= height
                    }

                    onRootDropHoveredChanged: {
                        if (rootDropHovered && sidebar.orgDrag) {
                            sidebar.orgDrag.setDropTarget("vaultRoot", "")
                        }
                    }

                    Connections {
                        target: sidebar.orgDrag
                        function onYChanged() {
                            if (foldersHeaderRow.rootDropHovered) {
                                sidebar.orgDrag.setDropTarget("vaultRoot", "")
                            }
                        }
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 6
                        anchors.rightMargin: 2
                        spacing: 4

                        Label {
                            Layout.fillWidth: true
                            text: foldersHeaderRow.rootDropHovered ? "FOLDERS (Drop for Root)" : "FOLDERS"
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 0.6
                            color: foldersHeaderRow.rootDropHovered ? Theme.accent : Theme.textMuted
                        }

                        ToolButton {
                            text: "+"
                            implicitWidth: 24
                            implicitHeight: 24
                            onClicked: sidebar.requestNewFolder("")
                            ToolTip.visible: hovered
                            ToolTip.text: "New Folder"
                        }
                    }
                }

                FolderTreeView {
                    Layout.fillWidth: true
                    orgDrag: sidebar.orgDrag
                    onRequestNewSubfolder: function(parentFolder) {
                        sidebar.requestNewFolder(parentFolder)
                    }
                    onRequestRenameFolder: function(relFolder) {
                        sidebar.requestRenameFolder(relFolder)
                    }
                }

                // Tags Section Header
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 14
                    Layout.leftMargin: 14
                    Layout.rightMargin: 8

                    Label {
                        Layout.fillWidth: true
                        text: "TAGS"
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 0.6
                        color: Theme.textMuted
                    }
                }

                TagTreeView {
                    Layout.fillWidth: true
                    orgDrag: sidebar.orgDrag
                }

                Item { height: 16 }
            }
        }

        // Sidebar Footer: Quick Search & Settings
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 38
            color: "transparent"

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
                anchors.rightMargin: 8
                spacing: 4

                ToolButton {
                    Layout.fillWidth: true
                    text: "Quick Jump (Ctrl+K)"
                    font.pixelSize: 11
                    implicitHeight: 28
                    onClicked: sidebar.requestQuickSwitcher()
                }

                ToolButton {
                    text: "Settings"
                    font.pixelSize: 11
                    implicitHeight: 28
                    onClicked: sidebar.requestSettings()
                }
            }
        }
    }
}
