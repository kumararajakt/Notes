import QtQuick
import Notes 1.0

Item {
    id: root

    property int blockIndex: -1
    property var canvas: null

    implicitHeight: 24
    focus: true

    function focusAt() {
        forceActiveFocus()
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: root.activeFocus ? 2 : 1
        radius: 1
        color: root.activeFocus ? Theme.accent : Theme.borderStrong
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.forceActiveFocus()
    }

    Keys.onPressed: function(event) {
        if (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete) {
            blockDocument.deleteBlock(root.blockIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            blockDocument.insertBlockAfter(root.blockIndex, "paragraph")
            event.accepted = true
        } else if (event.key === Qt.Key_Up && root.canvas) {
            root.canvas.focusAdjacentBlock(root.blockIndex, -1)
            event.accepted = true
        } else if (event.key === Qt.Key_Down && root.canvas) {
            root.canvas.focusAdjacentBlock(root.blockIndex, 1)
            event.accepted = true
        }
    }
}
