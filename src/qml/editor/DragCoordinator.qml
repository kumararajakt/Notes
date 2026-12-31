import QtQuick
import QtQuick.Controls
import Notes 1.0

Item {
    id: coord

    property ListView listView: null
    property Item canvas: null

    // Multi-block selection range (Shift+Click on block gutter handle)
    property int selStart: -1
    property int selEnd: -1

    // Active drag session state
    property bool active: false
    property string dragKind: "" // "blocks" | "taskCard" | "externalFile"
    property int fromRow: -1
    property int dragCount: 0
    property string ghostLabel: ""
    property bool singleTextBlockDrag: false

    // Cross-drag source when dragging a TaskBoard card onto the canvas
    property int sourceBoardRow: -1
    property int sourceBoardCol: -1
    property int sourceBoardCard: -1

    property real pointerX: 0
    property real pointerY: 0
    property int dropInsertRow: -1
    property int dropIntoBoardRow: -1
    property real indicatorY: -1

    readonly property int normalizedSelMin: (selStart >= 0 && selEnd >= 0) ? Math.min(selStart, selEnd) : -1
    readonly property int normalizedSelMax: (selStart >= 0 && selEnd >= 0) ? Math.max(selStart, selEnd) : -1

    anchors.fill: parent
    z: 250

    function isRowSelected(row) {
        return normalizedSelMin >= 0 && row >= normalizedSelMin && row <= normalizedSelMax
    }

    function isRowBeingDragged(row) {
        return active && dragKind === "blocks" && row >= fromRow && row < (fromRow + dragCount)
    }

    function toggleOrExtendSelection(row, shiftHeld) {
        if (shiftHeld && selStart >= 0) {
            selEnd = row
        } else if (selStart === row && selEnd === row) {
            clearSelection()
        } else {
            selStart = row
            selEnd = row
        }
    }

    function clearSelection() {
        selStart = -1
        selEnd = -1
    }

    function startBlockDrag(row, blockType, previewText, cx, cy) {
        if (isRowSelected(row)) {
            fromRow = normalizedSelMin
            dragCount = normalizedSelMax - normalizedSelMin + 1
        } else {
            clearSelection()
            fromRow = row
            dragCount = 1
        }

        dragKind = "blocks"
        singleTextBlockDrag = (dragCount === 1) && (blockType !== "image" && blockType !== "taskBoard" && blockType !== "divider")
        if (dragCount > 1) {
            ghostLabel = "Moving " + dragCount + " blocks"
        } else {
            const clean = (previewText || "").trim()
            ghostLabel = clean.length > 0 ? clean.slice(0, 44) : blockType
        }

        active = true
        updatePointer(cx, cy)
    }

    function startCardToCanvasDrag(boardRow, colIdx, cardIdx, cardTitle, cx, cy) {
        dragKind = "taskCard"
        sourceBoardRow = boardRow
        sourceBoardCol = colIdx
        sourceBoardCard = cardIdx
        ghostLabel = "☑ " + (cardTitle || "Task")
        singleTextBlockDrag = false
        active = true
        updatePointer(cx, cy)
    }

    function updateExternalDrop(cx, cy, label) {
        dragKind = "externalFile"
        ghostLabel = label || "Drop file here"
        singleTextBlockDrag = false
        active = true
        updatePointer(cx, cy)
    }

    function updatePointer(cx, cy) {
        pointerX = cx
        pointerY = cy
        recomputeDropTarget()
    }

    function recomputeDropTarget() {
        if (!listView || !active) {
            dropInsertRow = -1
            dropIntoBoardRow = -1
            indicatorY = -1
            return
        }

        const contentY = pointerY + listView.contentY
        const count = blockDocument.count
        if (count === 0) {
            dropInsertRow = 0
            dropIntoBoardRow = -1
            indicatorY = Math.max(40, pointerY)
            return
        }

        // Find item directly under pointer
        const hitIdx = listView.indexAt(listView.width / 2, contentY)
        dropIntoBoardRow = -1

        if (hitIdx >= 0) {
            const item = listView.itemAtIndex(hitIdx)
            if (item) {
                // Allow dropping a single text/checklist block directly into a TaskBoard block!
                if (dragKind === "blocks" && singleTextBlockDrag && item.blockType === "taskBoard" && hitIdx !== fromRow) {
                    const topEdge = item.y - listView.contentY
                    const margin = Math.min(18, item.height * 0.2)
                    if (pointerY > topEdge + margin && pointerY < topEdge + item.height - margin) {
                        dropIntoBoardRow = hitIdx
                        dropInsertRow = -1
                        indicatorY = -1
                        return
                    }
                }

                const midY = item.y + item.height * 0.5
                if (contentY < midY) {
                    dropInsertRow = hitIdx
                    indicatorY = item.y - listView.contentY
                } else {
                    dropInsertRow = hitIdx + 1
                    indicatorY = (item.y + item.height) - listView.contentY
                }
                return
            }
        }

        // Above first block or below last block
        const firstItem = listView.itemAtIndex(0)
        if (firstItem && contentY < firstItem.y) {
            dropInsertRow = 0
            indicatorY = firstItem.y - listView.contentY
            return
        }

        const lastItem = listView.itemAtIndex(count - 1)
        dropInsertRow = count
        indicatorY = lastItem ? (lastItem.y + lastItem.height - listView.contentY) : Math.min(height - 24, pointerY)
    }

    function finishDrag() {
        if (!active) return

        if (dragKind === "blocks") {
            if (dropIntoBoardRow >= 0) {
                blockDocument.moveChecklistBlockToTaskBoard(fromRow, dropIntoBoardRow, 0)
            } else if (dropInsertRow >= 0) {
                blockDocument.moveBlockRange(fromRow, dragCount, dropInsertRow)
            }
            clearSelection()
        } else if (dragKind === "taskCard") {
            if (dropInsertRow >= 0) {
                blockDocument.extractTaskCardToCanvas(sourceBoardRow, sourceBoardCol, sourceBoardCard, dropInsertRow)
            }
        }

        cancelDrag()
    }

    function cancelDrag() {
        active = false
        dragKind = ""
        fromRow = -1
        dragCount = 0
        sourceBoardRow = -1
        sourceBoardCol = -1
        sourceBoardCard = -1
        dropInsertRow = -1
        dropIntoBoardRow = -1
        indicatorY = -1
    }

    // 60fps Edge Auto-Scroll when dragging near top or bottom of canvas
    Timer {
        interval: 16
        repeat: true
        running: coord.active && coord.listView !== null
        onTriggered: {
            const lv = coord.listView
            if (!lv) return
            const edge = 56
            const maxY = Math.max(0, lv.contentHeight - lv.height)
            let delta = 0
            if (coord.pointerY < edge) {
                delta = -Math.max(2, (edge - coord.pointerY) * 0.22)
            } else if (coord.pointerY > coord.height - edge) {
                delta = Math.max(2, (coord.pointerY - (coord.height - edge)) * 0.22)
            }
            if (delta !== 0) {
                const nextY = Math.max(0, Math.min(maxY, lv.contentY + delta))
                if (nextY !== lv.contentY) {
                    lv.contentY = nextY
                    coord.recomputeDropTarget()
                }
            }
        }
    }

    // Crisp 2px Accent Insertion Line with circular end-caps
    Item {
        visible: coord.active && coord.dropIntoBoardRow < 0 && coord.indicatorY >= 0 && coord.listView !== null
        x: coord.listView ? (coord.listView.contentColumnX + 52) : 40
        y: coord.indicatorY - 3
        width: coord.listView ? (coord.listView.contentColumnWidth - 52) : (parent.width - 80)
        height: 6

        Rectangle {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 6
            height: 6
            radius: 3
            color: Theme.accent
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 4
            anchors.rightMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            height: 2
            radius: 1
            color: Theme.accent
        }

        Rectangle {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 6
            height: 6
            radius: 3
            color: Theme.accent
        }
    }

    // Floating Drag Ghost Preview
    Rectangle {
        visible: coord.active
        x: Math.max(12, Math.min(coord.pointerX + 14, coord.width - width - 12))
        y: Math.max(12, Math.min(coord.pointerY - height / 2, coord.height - height - 12))
        width: Math.min(280, ghostRow.implicitWidth + 20)
        height: 32
        radius: Theme.radiusSmall
        color: Theme.elevatedBg
        border.width: 1.5
        border.color: Theme.accent
        opacity: 0.94

        Row {
            id: ghostRow
            anchors.centerIn: parent
            spacing: 6

            Label {
                visible: coord.dropIntoBoardRow >= 0
                text: "+ Board:"
                font.pixelSize: 11
                font.weight: Font.DemiBold
                color: Theme.accent
            }

            Label {
                text: coord.ghostLabel
                font.family: Theme.fontUi
                font.pixelSize: 12
                font.weight: Font.Medium
                color: Theme.textPrimary
                elide: Text.ElideRight
            }
        }
    }
}
