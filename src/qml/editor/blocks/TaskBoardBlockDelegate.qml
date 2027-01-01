import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Item {
    id: root

    property int blockIndex: -1
    property var canvas: null

    // Active drag state for moving cards smoothly within & across columns
    property bool draggingCard: false
    property bool draggedOutsideBoard: false
    property int dragFromCol: -1
    property int dragFromCard: -1
    property string dragCardTitle: ""
    property real dragGhostX: 0
    property real dragGhostY: 0
    property int dropTargetCol: -1
    property int dropTargetCard: -1

    implicitHeight: boardFrame.implicitHeight + 34

    HoverHandler { id: boardHover }

    function focusAt() {
        boardFrame.forceActiveFocus()
    }

    function parseQuickTaskInput(raw) {
        const tokens = raw.trim().split(/\s+/)
        const titleParts = []
        const tags = []
        let priority = ""
        let due = ""
        for (let i = 0; i < tokens.length; ++i) {
            const t = tokens[i]
            if (/^#[A-Za-z][A-Za-z0-9_/-]*$/.test(t)) {
                tags.push(t.slice(1).toLowerCase())
            } else if (/^!(low|medium|high)$/i.test(t)) {
                priority = t.slice(1).toLowerCase()
            } else if (/^\^\d{4}-\d{2}-\d{2}$/.test(t)) {
                due = t.slice(1)
            } else {
                titleParts.push(t)
            }
        }
        return {
            title: titleParts.join(" "),
            priority: priority,
            tags: tags,
            dueDate: due
        }
    }

    function updateCardDropTarget(boardX, boardY) {
        const colStride = 232 // 222 width + 10 spacing
        const localX = boardX + flick.contentX - 10
        const colIdx = Math.floor(localX / colStride)
        if (colIdx >= 0 && colIdx < boardModel.columns.length) {
            dropTargetCol = colIdx
            const cards = boardModel.columns[colIdx].cards || []
            // Estimate card slot based on vertical position inside column
            const cardsTopY = 44
            const estSlot = Math.max(0, Math.min(cards.length, Math.floor((boardY - cardsTopY) / 54)))
            dropTargetCard = estSlot
        } else {
            dropTargetCol = -1
            dropTargetCard = -1
        }
    }

    function finishCardDrag() {
        if (draggedOutsideBoard && root.canvas && root.canvas.dragCoordinator) {
            root.canvas.dragCoordinator.finishDrag()
        } else if (draggingCard && dropTargetCol >= 0) {
            boardModel.moveCard(dragFromCol, dragFromCard, dropTargetCol, dropTargetCard)
        }
        draggingCard = false
        draggedOutsideBoard = false
        dragFromCol = -1
        dragFromCard = -1
        dropTargetCol = -1
        dropTargetCard = -1
    }

    TaskBoardModel {
        id: boardModel
        document: blockDocument
        blockIndex: root.blockIndex
    }

    // Friendly Card Edit Dialog (for non-technical editing of title, priority, tags, due date)
    Dialog {
        id: cardEditDialog
        title: "Edit Task Card"
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel

        property int editCol: -1
        property int editCard: -1

        function openFor(colIdx, cardIdx, cardObj) {
            editCol = colIdx
            editCard = cardIdx
            cardTitleInput.text = cardObj.title || ""
            const pIdx = ["", "low", "medium", "high"].indexOf(cardObj.priority || "")
            cardPrioBox.currentIndex = pIdx >= 0 ? pIdx : 0
            cardTagsInput.text = (cardObj.tags || []).join(", ")
            cardDueInput.text = cardObj.dueDate || ""
            open()
            cardTitleInput.forceActiveFocus()
        }

        onAccepted: {
            const prio = ["", "low", "medium", "high"][cardPrioBox.currentIndex]
            const tagList = cardTagsInput.text.split(",").map(s => s.trim()).filter(s => s.length > 0)
            boardModel.updateCard(editCol, editCard, cardTitleInput.text, prio, tagList, cardDueInput.text)
        }

        ColumnLayout {
            width: 320
            spacing: 8

            Label { text: "Task title"; font.pixelSize: 12; color: Theme.textSecondary }
            TextField {
                id: cardTitleInput
                Layout.fillWidth: true
                onAccepted: cardEditDialog.accept()
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label { text: "Priority"; font.pixelSize: 12; color: Theme.textSecondary }
                    ComboBox {
                        id: cardPrioBox
                        Layout.fillWidth: true
                        model: ["None", "Low", "Medium", "High"]
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label { text: "Due date"; font.pixelSize: 12; color: Theme.textSecondary }
                    TextField {
                        id: cardDueInput
                        Layout.fillWidth: true
                        placeholderText: "YYYY-MM-DD"
                    }
                }
            }

            Label { text: "Tags (comma-separated)"; font.pixelSize: 12; color: Theme.textSecondary }
            TextField {
                id: cardTagsInput
                Layout.fillWidth: true
                placeholderText: "design, frontend"
            }
        }
    }

    Rectangle {
        id: boardFrame
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 6
        implicitHeight: Math.max(168, columnsRow.implicitHeight + 24)
        radius: Theme.radiusMedium
        color: Theme.isDark ? Qt.darker(Theme.canvasBg, 1.08) : Qt.darker(Theme.canvasBg, 1.02)
        border.width: 1
        border.color: boardFrame.activeFocus ? Theme.accent : Theme.borderSubtle

        Keys.onPressed: function(event) {
            if (boardFrame.activeFocus && (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete)) {
                blockDocument.deleteBlock(root.blockIndex)
                event.accepted = true
            }
        }

        Flickable {
            id: flick
            anchors.fill: parent
            anchors.margins: 10
            contentWidth: columnsRow.implicitWidth
            contentHeight: columnsRow.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.HorizontalFlick

            ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

            Row {
                id: columnsRow
                spacing: 10

                Repeater {
                    model: boardModel.columns

                    delegate: Rectangle {
                        id: colCard
                        required property var modelData
                        required property int index

                        readonly property int colIndex: index
                        readonly property var cards: modelData.cards || []
                        readonly property bool isDropColumn: root.draggingCard && root.dropTargetCol === colIndex

                        width: 222
                        height: colLayout.implicitHeight + 16
                        radius: Theme.radiusMedium
                        color: Theme.sidebarBg
                        border.width: isDropColumn ? 1.5 : 1
                        border.color: isDropColumn ? Theme.accent : Theme.borderSubtle

                        ColumnLayout {
                            id: colLayout
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 8
                            spacing: 6

                            // Column Header
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                TextField {
                                    id: colTitleField
                                    Layout.fillWidth: true
                                    implicitHeight: 24
                                    leftPadding: 4
                                    rightPadding: 4
                                    topPadding: 2
                                    bottomPadding: 2
                                    text: colCard.modelData.title
                                    font.family: Theme.fontUi
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    color: Theme.textPrimary
                                    background: Rectangle {
                                        radius: 4
                                        color: colTitleField.activeFocus ? Theme.hoverBg : "transparent"
                                    }
                                    onEditingFinished: boardModel.renameColumn(colCard.colIndex, text)
                                }

                                Rectangle {
                                    radius: 8
                                    color: Theme.hoverBg
                                    implicitWidth: countLbl.implicitWidth + 10
                                    implicitHeight: 18

                                    Label {
                                        id: countLbl
                                        anchors.centerIn: parent
                                        text: colCard.cards.length
                                        font.pixelSize: 10
                                        color: Theme.textMuted
                                    }
                                }

                                ToolButton {
                                    text: "⋯"
                                    implicitWidth: 22
                                    implicitHeight: 22
                                    font.pixelSize: 12
                                    onClicked: colMenu.popup()

                                    Menu {
                                        id: colMenu
                                        MenuItem {
                                            text: "Move Left"
                                            enabled: colCard.colIndex > 0
                                            onTriggered: boardModel.moveColumn(colCard.colIndex, colCard.colIndex - 1)
                                        }
                                        MenuItem {
                                            text: "Move Right"
                                            enabled: colCard.colIndex < boardModel.columns.length - 1
                                            onTriggered: boardModel.moveColumn(colCard.colIndex, colCard.colIndex + 1)
                                        }
                                        MenuSeparator {}
                                        MenuItem {
                                            text: "Delete Column"
                                            enabled: boardModel.columns.length > 1
                                            onTriggered: boardModel.deleteColumn(colCard.colIndex)
                                        }
                                    }
                                }
                            }

                            // Cards inside this column
                            Repeater {
                                model: colCard.cards

                                delegate: Column {
                                    id: cardSlot
                                    required property var modelData
                                    required property int index

                                    readonly property bool isBeingDragged:
                                        root.draggingCard
                                        && root.dragFromCol === colCard.colIndex
                                        && root.dragFromCard === index

                                    Layout.fillWidth: true
                                    spacing: 4

                                    // Drop indicator line above card
                                    Rectangle {
                                        visible: root.draggingCard
                                                 && root.dropTargetCol === colCard.colIndex
                                                 && root.dropTargetCard === cardSlot.index
                                        width: parent.width
                                        height: 2
                                        radius: 1
                                        color: Theme.accent
                                    }

                                    Rectangle {
                                        id: taskCardRect
                                        width: parent.width
                                        implicitHeight: cardInner.implicitHeight + 14
                                        radius: Theme.radiusSmall
                                        color: Theme.elevatedBg
                                        border.width: 1
                                        border.color: cardHover.hovered ? Theme.borderStrong : Theme.borderSubtle
                                        opacity: cardSlot.isBeingDragged ? 0.35 : 1.0

                                        HoverHandler { id: cardHover }

                                        // Drag surface across the card
                                        MouseArea {
                                            id: cardDragArea
                                            anchors.fill: parent
                                            acceptedButtons: Qt.LeftButton
                                            cursorShape: root.draggingCard ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                                            property point pressPt

                                            onPressed: function(mouse) {
                                                pressPt = Qt.point(mouse.x, mouse.y)
                                            }
                                            onPositionChanged: function(mouse) {
                                                if (!pressed) return
                                                if (!root.draggingCard) {
                                                    const dist = Math.hypot(mouse.x - pressPt.x, mouse.y - pressPt.y)
                                                    if (dist > 6) {
                                                        root.draggingCard = true
                                                        root.dragFromCol = colCard.colIndex
                                                        root.dragFromCard = cardSlot.index
                                                        root.dragCardTitle = cardSlot.modelData.title
                                                    }
                                                }
                                                if (root.draggingCard) {
                                                    const pt = mapToItem(boardFrame, mouse.x, mouse.y)
                                                    const outside = (pt.y < -14 || pt.y > boardFrame.height + 14)
                                                    if (outside && root.canvas && root.canvas.dragCoordinator) {
                                                        const cpt = mapToItem(root.canvas, mouse.x, mouse.y)
                                                        if (!root.draggedOutsideBoard) {
                                                            root.draggedOutsideBoard = true
                                                            root.dropTargetCol = -1
                                                            root.canvas.dragCoordinator.startCardToCanvasDrag(
                                                                root.blockIndex, colCard.colIndex, cardSlot.index,
                                                                cardSlot.modelData.title, cpt.x, cpt.y)
                                                        } else {
                                                            root.canvas.dragCoordinator.updatePointer(cpt.x, cpt.y)
                                                        }
                                                    } else {
                                                        if (root.draggedOutsideBoard && root.canvas && root.canvas.dragCoordinator) {
                                                            root.draggedOutsideBoard = false
                                                            root.canvas.dragCoordinator.cancelDrag()
                                                        }
                                                        root.dragGhostX = pt.x - 90
                                                        root.dragGhostY = pt.y - 18
                                                        root.updateCardDropTarget(pt.x, pt.y)
                                                    }
                                                }
                                            }
                                            onReleased: {
                                                if (root.draggingCard) {
                                                    root.finishCardDrag()
                                                }
                                            }
                                            onDoubleClicked: {
                                                cardEditDialog.openFor(colCard.colIndex, cardSlot.index, cardSlot.modelData)
                                            }
                                        }

                                        ColumnLayout {
                                            id: cardInner
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.top: parent.top
                                            anchors.margins: 7
                                            spacing: 5

                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 6

                                                // Completion Checkbox
                                                Rectangle {
                                                    Layout.preferredWidth: 15
                                                    Layout.preferredHeight: 15
                                                    Layout.alignment: Qt.AlignTop
                                                    Layout.topMargin: 2
                                                    radius: 4
                                                    color: cardSlot.modelData.completed ? Theme.accent : "transparent"
                                                    border.width: cardSlot.modelData.completed ? 0 : 1.3
                                                    border.color: Theme.borderStrong

                                                    Label {
                                                        visible: cardSlot.modelData.completed
                                                        anchors.centerIn: parent
                                                        text: "✓"
                                                        font.pixelSize: 10
                                                        font.weight: Font.Bold
                                                        color: Theme.accentText
                                                    }

                                                    MouseArea {
                                                        anchors.fill: parent
                                                        anchors.margins: -3
                                                        cursorShape: Qt.PointingHandCursor
                                                        onClicked: boardModel.toggleCard(colCard.colIndex, cardSlot.index)
                                                    }
                                                }

                                                Label {
                                                    Layout.fillWidth: true
                                                    text: cardSlot.modelData.title
                                                    wrapMode: Text.Wrap
                                                    font.family: Theme.fontUi
                                                    font.pixelSize: 12
                                                    font.strikeout: cardSlot.modelData.completed
                                                    color: cardSlot.modelData.completed ? Theme.textMuted : Theme.textPrimary
                                                }

                                                // Quick Edit & Delete buttons on hover
                                                Row {
                                                    visible: cardHover.hovered && !root.draggingCard
                                                    spacing: 2
                                                    Layout.alignment: Qt.AlignTop

                                                    Label {
                                                        text: "✎"
                                                        font.pixelSize: 11
                                                        color: Theme.textMuted
                                                        MouseArea {
                                                            anchors.fill: parent
                                                            anchors.margins: -2
                                                            cursorShape: Qt.PointingHandCursor
                                                            onClicked: cardEditDialog.openFor(colCard.colIndex, cardSlot.index, cardSlot.modelData)
                                                        }
                                                    }
                                                    Label {
                                                        text: "×"
                                                        font.pixelSize: 13
                                                        color: Theme.textMuted
                                                        MouseArea {
                                                            anchors.fill: parent
                                                            anchors.margins: -2
                                                            cursorShape: Qt.PointingHandCursor
                                                            onClicked: boardModel.deleteCard(colCard.colIndex, cardSlot.index)
                                                        }
                                                    }
                                                }
                                            }

                                            // Priority / Tag / Due Date Chips
                                            Flow {
                                                Layout.fillWidth: true
                                                visible: (cardSlot.modelData.priority && cardSlot.modelData.priority.length > 0)
                                                         || (cardSlot.modelData.dueDate && cardSlot.modelData.dueDate.length > 0)
                                                         || (cardSlot.modelData.tags && cardSlot.modelData.tags.length > 0)
                                                spacing: 4

                                                // Priority badge
                                                Rectangle {
                                                    visible: cardSlot.modelData.priority && cardSlot.modelData.priority.length > 0
                                                    radius: 4
                                                    implicitWidth: prioLbl.implicitWidth + 10
                                                    implicitHeight: 16
                                                    color: {
                                                        const p = cardSlot.modelData.priority
                                                        if (p === "high") return Qt.rgba(0.90, 0.30, 0.30, Theme.isDark ? 0.28 : 0.16)
                                                        if (p === "medium") return Qt.rgba(0.92, 0.62, 0.15, Theme.isDark ? 0.28 : 0.18)
                                                        return Theme.accentSoft
                                                    }
                                                    Label {
                                                        id: prioLbl
                                                        anchors.centerIn: parent
                                                        text: cardSlot.modelData.priority
                                                        font.pixelSize: 10
                                                        font.weight: Font.Medium
                                                        color: {
                                                            const p = cardSlot.modelData.priority
                                                            if (p === "high") return Theme.danger
                                                            if (p === "medium") return Theme.isDark ? "#f5b942" : "#9a6700"
                                                            return Theme.accent
                                                        }
                                                    }
                                                }

                                                // Due date badge
                                                Rectangle {
                                                    visible: cardSlot.modelData.dueDate && cardSlot.modelData.dueDate.length > 0
                                                    radius: 4
                                                    implicitWidth: dueLbl.implicitWidth + 10
                                                    implicitHeight: 16
                                                    color: Theme.hoverBg
                                                    Label {
                                                        id: dueLbl
                                                        anchors.centerIn: parent
                                                        text: cardSlot.modelData.dueDate
                                                        font.pixelSize: 10
                                                        color: Theme.textSecondary
                                                    }
                                                }

                                                // Tag pills
                                                Repeater {
                                                    model: cardSlot.modelData.tags || []
                                                    Rectangle {
                                                        required property string modelData
                                                        radius: 4
                                                        implicitWidth: tLbl.implicitWidth + 8
                                                        implicitHeight: 16
                                                        color: Theme.accentSoft
                                                        Label {
                                                            id: tLbl
                                                            anchors.centerIn: parent
                                                            text: "#" + parent.modelData
                                                            font.pixelSize: 10
                                                            color: Theme.accent
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            // Drop line at bottom of column
                            Rectangle {
                                visible: root.draggingCard
                                         && root.dropTargetCol === colCard.colIndex
                                         && root.dropTargetCard >= colCard.cards.length
                                Layout.fillWidth: true
                                height: 2
                                radius: 1
                                color: Theme.accent
                            }

                            // Quick "+ Add task" input
                            TextField {
                                id: newCardField
                                Layout.fillWidth: true
                                implicitHeight: 28
                                font.pixelSize: 12
                                placeholderText: "+ Add task..."
                                background: Rectangle {
                                    radius: 5
                                    color: newCardField.activeFocus ? Theme.elevatedBg : "transparent"
                                    border.width: newCardField.activeFocus ? 1 : 0
                                    border.color: Theme.accent
                                }
                                onAccepted: {
                                    const parsed = root.parseQuickTaskInput(text)
                                    if (parsed.title.length > 0) {
                                        boardModel.addCard(colCard.colIndex, parsed.title, parsed.priority, parsed.tags, parsed.dueDate)
                                        text = ""
                                    }
                                }
                            }
                        }
                    }
                }

                // "+ Add Column" button
                Rectangle {
                    width: 148
                    height: 40
                    radius: Theme.radiusMedium
                    color: addColMA.containsMouse ? Theme.hoverBg : "transparent"
                    border.width: 1
                    border.color: Theme.borderSubtle

                    Label {
                        anchors.centerIn: parent
                        text: "+ Add Column"
                        font.pixelSize: 12
                        color: Theme.textSecondary
                    }

                    MouseArea {
                        id: addColMA
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: boardModel.addColumn("New Column")
                    }
                }
            }
        }

        // Floating Drag Ghost Preview (hidden when handed off to canvas DragCoordinator)
        Rectangle {
            visible: root.draggingCard && !root.draggedOutsideBoard
            x: root.dragGhostX
            y: root.dragGhostY
            width: 204
            height: 36
            radius: Theme.radiusSmall
            color: Theme.elevatedBg
            border.width: 1.5
            border.color: Theme.accent
            opacity: 0.92
            z: 50

            Label {
                anchors.fill: parent
                anchors.margins: 8
                verticalAlignment: Text.AlignVCenter
                text: root.dragCardTitle
                font.pixelSize: 12
                font.weight: Font.Medium
                color: Theme.textPrimary
                elide: Text.ElideRight
            }
        }
    }

    // Subtle board controls shown on hover
    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: boardFrame.bottom
        anchors.topMargin: 4
        opacity: boardHover.hovered ? 1.0 : 0.0
        visible: opacity > 0.01
        Behavior on opacity { NumberAnimation { duration: Theme.animFast } }
        spacing: 6

        ToolButton {
            text: "+ Column"
            font.pixelSize: 11
            implicitHeight: 24
            onClicked: boardModel.addColumn("New Column")
        }

        Item { Layout.fillWidth: true }

        ToolButton {
            text: "Delete Board"
            font.pixelSize: 11
            implicitHeight: 24
            onClicked: blockDocument.deleteBlock(root.blockIndex)
        }
    }
}
