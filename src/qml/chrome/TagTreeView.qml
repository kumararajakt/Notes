import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

ColumnLayout {
    id: tagTree
    spacing: 2

    property var orgDrag: null

    Label {
        visible: tagTreeModel.count === 0
        Layout.leftMargin: 18
        Layout.topMargin: 4
        text: "Add #tags to any note"
        font.pixelSize: 12
        color: Theme.textMuted
    }

    Repeater {
        model: tagTreeModel

        delegate: Rectangle {
            id: tagRow
            required property string name
            required property string fullTag
            required property int depth
            required property int noteCount
            required property bool hasChildren
            required property bool expanded

            readonly property bool selected: noteListModel.selectedTag === fullTag
            readonly property bool isNoteDropTarget: {
                if (!tagTree.orgDrag || !tagTree.orgDrag.active || tagTree.orgDrag.kind !== "note") return false
                const pt = tagRow.mapFromItem(null, tagTree.orgDrag.x, tagTree.orgDrag.y)
                return pt.x >= 0 && pt.x <= width && pt.y >= 0 && pt.y <= height
            }

            Connections {
                target: tagTree.orgDrag
                function onXChanged() {
                    if (tagRow.isNoteDropTarget) tagTree.orgDrag.setDropTarget("tag", tagRow.fullTag)
                }
                function onYChanged() {
                    if (tagRow.isNoteDropTarget) tagTree.orgDrag.setDropTarget("tag", tagRow.fullTag)
                }
            }

            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            implicitHeight: 28
            radius: Theme.radiusSmall
            color: isNoteDropTarget ? Theme.accentSoft : (selected ? Theme.accent : (tagArea.containsMouse ? Theme.hoverBg : "transparent"))
            border.width: isNoteDropTarget ? 1.5 : 0
            border.color: Theme.accent

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8 + tagRow.depth * 14
                anchors.rightMargin: 10
                spacing: 4

                Label {
                    Layout.preferredWidth: 14
                    horizontalAlignment: Text.AlignHCenter
                    text: tagRow.hasChildren ? (tagRow.expanded ? "▾" : "▸") : ""
                    font.pixelSize: 11
                    color: tagRow.selected ? Theme.accentText : Theme.textMuted

                    MouseArea {
                        anchors.fill: parent
                        enabled: tagRow.hasChildren
                        cursorShape: Qt.PointingHandCursor
                        onClicked: tagTreeModel.toggleExpanded(tagRow.fullTag)
                    }
                }

                Label {
                    text: "#"
                    font.pixelSize: 12
                    color: tagRow.selected ? Theme.accentText : Theme.textMuted
                }

                Label {
                    Layout.fillWidth: true
                    text: tagRow.name
                    font.family: Theme.fontUi
                    font.pixelSize: 13
                    font.weight: tagRow.selected ? Font.DemiBold : Font.Normal
                    color: tagRow.selected ? Theme.accentText : Theme.textPrimary
                    elide: Text.ElideRight
                }

                Label {
                    visible: tagRow.noteCount > 0
                    text: tagRow.noteCount
                    font.pixelSize: 11
                    color: tagRow.selected ? Theme.accentText : Theme.textMuted
                }
            }

            MouseArea {
                id: tagArea
                anchors.fill: parent
                anchors.leftMargin: tagRow.hasChildren ? (24 + tagRow.depth * 14) : 0
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: noteListModel.selectTag(tagRow.fullTag)
            }
        }
    }
}
