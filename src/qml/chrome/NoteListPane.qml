import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: pane
    color: Theme.listBg

    property string activeNotePath: ""
    property bool showSidebar: true
    property var orgDrag: null

    signal noteSelected(string relPath)
    signal requestNewNote()
    signal toggleSidebar()

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Header + New Note
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 6
                anchors.rightMargin: 8
                spacing: 6

                ToolButton {
                    text: pane.showSidebar ? "⇤" : "⇥"
                    font.pixelSize: 13
                    implicitWidth: 28
                    implicitHeight: 28
                    onClicked: pane.toggleSidebar()
                    ToolTip { visible: parent.hovered; delay: 650; y: parent.height + 6; text: pane.showSidebar ? "Hide Sidebar (Ctrl+\\)" : "Show Sidebar (Ctrl+\\)" }
                }

                Label {
                    Layout.fillWidth: true
                    text: noteListModel.filterTitle
                    font.family: Theme.fontUi
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: Theme.textPrimary
                    elide: Text.ElideRight
                }

                ToolButton {
                    text: "+ New"
                    font.pixelSize: 12
                    implicitHeight: 28
                    onClicked: pane.requestNewNote()
                    ToolTip { visible: parent.hovered; delay: 650; y: parent.height + 6; text: "Create a new note (Ctrl+N)" }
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

        // Instant Search + Sort Row
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 8
            spacing: 6

            TextField {
                id: searchField
                Layout.fillWidth: true
                implicitHeight: 30
                placeholderText: "Search notes..."
                font.pixelSize: 12
                onTextChanged: noteListModel.searchQuery = text
            }

            ComboBox {
                id: sortBox
                implicitWidth: 88
                implicitHeight: 30
                font.pixelSize: 11
                model: ["Updated", "Created", "Title"]
                currentIndex: noteListModel.sortOrder
                onActivated: function(idx) {
                    noteListModel.sortOrder = idx
                }
            }
        }

        // Notes List
        ListView {
            id: listView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            topMargin: 2
            bottomMargin: 12
            model: noteListModel

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            Label {
                anchors.centerIn: parent
                visible: listView.count === 0
                text: searchField.text.length > 0 ? "No matching notes" : "No notes in this view"
                color: Theme.textMuted
                font.pixelSize: 13
            }

            delegate: Rectangle {
                id: card
                required property string relPath
                required property string folder
                required property string title
                required property string excerpt
                required property var tags
                required property bool pinned
                required property string updatedLabel

                readonly property bool isCurrent: pane.activeNotePath === relPath

                width: listView.width - 16
                x: 8
                height: cardContent.implicitHeight + 20
                radius: Theme.radiusMedium
                color: isCurrent ? Theme.noteSelectedBg : (cardArea.containsMouse ? Theme.hoverBg : "transparent")
                border.width: 0

                // Subtle hairline divider below unselected cards
                Rectangle {
                    visible: !card.isCurrent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    height: 1
                    color: Theme.borderSubtle
                }

                ColumnLayout {
                    id: cardContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            visible: card.pinned
                            text: "★"
                            font.pixelSize: 11
                            color: Theme.accent
                        }

                        Label {
                            Layout.fillWidth: true
                            text: card.title
                            font.family: Theme.fontUi
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            color: Theme.textPrimary
                            elide: Text.ElideRight
                        }

                        Label {
                            text: card.updatedLabel
                            font.pixelSize: 11
                            color: Theme.textMuted
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: card.excerpt.length > 0
                        text: card.excerpt
                        font.pixelSize: 12
                        color: Theme.textSecondary
                        maximumLineCount: 2
                        wrapMode: Text.Wrap
                        elide: Text.ElideRight
                    }

                    Flow {
                        Layout.fillWidth: true
                        Layout.topMargin: 2
                        visible: card.tags && card.tags.length > 0
                        spacing: 4

                        Repeater {
                            model: card.tags ? card.tags.slice(0, 3) : []

                            Rectangle {
                                required property string modelData
                                radius: 4
                                color: Theme.isDark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.06)
                                implicitWidth: tagLbl.implicitWidth + 10
                                implicitHeight: 18

                                Label {
                                    id: tagLbl
                                    anchors.centerIn: parent
                                    text: "#" + parent.modelData
                                    font.pixelSize: 10
                                    color: Theme.textSecondary
                                }
                            }
                        }
                    }
                }

                MouseArea {
                    id: cardArea
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    cursorShape: draggingNote ? Qt.ClosedHandCursor : Qt.PointingHandCursor
                    property point pressPt
                    property bool draggingNote: false

                    onPressed: function(mouse) {
                        pressPt = Qt.point(mouse.x, mouse.y)
                        draggingNote = false
                    }
                    onPositionChanged: function(mouse) {
                        if (!(mouse.buttons & Qt.LeftButton) || !pane.orgDrag) return
                        const winPt = mapToItem(null, mouse.x, mouse.y)
                        if (!draggingNote) {
                            if (Math.hypot(mouse.x - pressPt.x, mouse.y - pressPt.y) > 7) {
                                draggingNote = true
                                pane.orgDrag.start("note", card.relPath, card.title, winPt.x, winPt.y)
                            }
                        } else {
                            pane.orgDrag.move(winPt.x, winPt.y)
                        }
                    }
                    onReleased: function(mouse) {
                        if (draggingNote && pane.orgDrag) {
                            pane.orgDrag.finish()
                            draggingNote = false
                            return
                        }
                        if (mouse.button === Qt.RightButton) {
                            noteMenu.popup()
                        } else if (mouse.button === Qt.LeftButton) {
                            pane.noteSelected(card.relPath)
                        }
                    }
                    onCanceled: {
                        if (draggingNote && pane.orgDrag) {
                            pane.orgDrag.cancel()
                            draggingNote = false
                        }
                    }
                }

                Menu {
                    id: noteMenu
                    MenuItem {
                        text: card.pinned ? "Unpin Note" : "Pin Note"
                        onTriggered: vaultManager.togglePinNote(card.relPath)
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: "Move to Trash"
                        onTriggered: vaultManager.deleteNote(card.relPath)
                    }
                }
            }
        }
    }
}
