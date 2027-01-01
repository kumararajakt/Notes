import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Item {
    id: root

    property int blockIndex: -1
    property int revision: 0
    property var canvas: null

    property var rows: blockDocument.tableData(blockIndex)

    onBlockIndexChanged: rows = blockDocument.tableData(blockIndex)
    onRevisionChanged: rows = blockDocument.tableData(blockIndex)

    Connections {
        target: blockDocument
        function onDataChanged(topLeft, bottomRight) {
            if (root.blockIndex >= topLeft.row && root.blockIndex <= bottomRight.row) {
                root.rows = blockDocument.tableData(root.blockIndex)
            }
        }
        function onModelReset() {
            root.rows = blockDocument.tableData(root.blockIndex)
        }
    }

    implicitHeight: tableCol.implicitHeight + 16

    function focusAt() {
        tableFrame.forceActiveFocus()
    }

    HoverHandler { id: tableHover }

    ColumnLayout {
        id: tableCol
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 8
        spacing: 6

        Rectangle {
            id: tableFrame
            Layout.fillWidth: true
            implicitHeight: gridCol.implicitHeight
            radius: Theme.radiusSmall
            color: Theme.canvasBg
            border.width: 1
            border.color: Theme.borderStrong
            clip: true

            Column {
                id: gridCol
                width: parent.width

                Repeater {
                    model: root.rows

                    delegate: Rectangle {
                        id: rowRect
                        required property var modelData
                        required property int index
                        readonly property int rIdx: index
                        readonly property bool isHeader: rIdx === 0

                        width: gridCol.width
                        height: Math.max(32, rowCells.implicitHeight)
                        color: isHeader ? (Theme.isDark ? Qt.rgba(1, 1, 1, 0.05) : "#F7F8FA") : "transparent"

                        Row {
                            id: rowCells
                            width: parent.width

                            Repeater {
                                model: rowRect.modelData

                                delegate: Item {
                                    id: cellBox
                                    required property var modelData
                                    required property int index
                                    readonly property int cIdx: index
                                    readonly property int colCount: Math.max(1, rowRect.modelData.length)

                                    width: Math.floor(rowCells.width / colCount)
                                    height: Math.max(32, cellInput.implicitHeight + 12)

                                    TextEdit {
                                        id: cellInput
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        wrapMode: TextEdit.Wrap
                                        selectByMouse: true
                                        font.family: Theme.fontUi
                                        font.pixelSize: 13
                                        font.weight: rowRect.isHeader ? Font.DemiBold : Font.Normal
                                        color: Theme.textPrimary
                                        selectionColor: Theme.accentSoft
                                        selectedTextColor: Theme.textPrimary

                                        property bool syncing: false
                                        function syncText() {
                                            const v = String(cellBox.modelData || "")
                                            if (!activeFocus && text !== v) {
                                                syncing = true
                                                text = v
                                                syncing = false
                                            }
                                        }
                                        Component.onCompleted: syncText()
                                        onActiveFocusChanged: {
                                            if (!activeFocus) {
                                                blockDocument.setTableCell(root.blockIndex, rowRect.rIdx, cellBox.cIdx, text)
                                            }
                                        }
                                        Keys.onReturnPressed: function(event) {
                                            if (!(event.modifiers & Qt.ShiftModifier)) {
                                                blockDocument.setTableCell(root.blockIndex, rowRect.rIdx, cellBox.cIdx, text)
                                                event.accepted = true
                                            }
                                        }

                                        Label {
                                            anchors.left: parent.left
                                            anchors.verticalCenter: parent.verticalCenter
                                            visible: cellInput.length === 0 && rowRect.isHeader
                                            text: "Header"
                                            font: cellInput.font
                                            color: Theme.textMuted
                                        }
                                    }

                                    // Right vertical cell divider
                                    Rectangle {
                                        visible: cellBox.cIdx < cellBox.colCount - 1
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.bottom: parent.bottom
                                        width: 1
                                        color: Theme.borderSubtle
                                    }
                                }
                            }
                        }

                        // Bottom horizontal row divider
                        Rectangle {
                            visible: rowRect.rIdx < root.rows.length - 1
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 1
                            color: rowRect.isHeader ? Theme.borderStrong : Theme.borderSubtle
                        }
                    }
                }
            }
        }

        // Subtle table controls shown on hover
        RowLayout {
            Layout.fillWidth: true
            opacity: tableHover.hovered ? 1.0 : 0.0
            visible: opacity > 0.01
            Behavior on opacity { NumberAnimation { duration: Theme.animFast } }
            spacing: 6

            ToolButton {
                text: "+ Row"
                font.pixelSize: 11
                implicitHeight: 24
                onClicked: blockDocument.addTableRow(root.blockIndex)
            }
            ToolButton {
                text: "+ Column"
                font.pixelSize: 11
                implicitHeight: 24
                onClicked: blockDocument.addTableColumn(root.blockIndex)
            }
            ToolButton {
                text: "− Row"
                font.pixelSize: 11
                implicitHeight: 24
                enabled: root.rows.length > 2
                onClicked: blockDocument.deleteTableRow(root.blockIndex, root.rows.length - 1)
            }
            ToolButton {
                text: "− Column"
                font.pixelSize: 11
                implicitHeight: 24
                enabled: root.rows.length > 0 && root.rows[0].length > 1
                onClicked: blockDocument.deleteTableColumn(root.blockIndex, root.rows[0].length - 1)
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                text: "Delete Table"
                font.pixelSize: 11
                implicitHeight: 24
                onClicked: blockDocument.deleteBlock(root.blockIndex)
            }
        }
    }
}
