import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Popup {
    id: switcher

    signal noteChosen(string relPath)
    signal commandTriggered(string cmdId)

    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    width: Math.min(540, parent ? parent.width - 48 : 540)
    height: Math.min(420, resultsList.count * 48 + 76)
    x: parent ? (parent.width - width) / 2 : 0
    y: 72
    padding: 0

    property var entries: []
    property int currentIndex: 0

    readonly property var quickCommands: [
        { kind: "cmd", id: "newNote",      title: "New Note",                        subtitle: "Create a note in current folder (Ctrl+N)" },
        { kind: "cmd", id: "focusMode",    title: "Toggle Focus Mode",               subtitle: "Hide sidebar and note list (Ctrl+\\ or F11)" },
        { kind: "cmd", id: "rawMode",      title: "Toggle Raw Markdown Source",      subtitle: "Inspect or edit plain-text .md (Ctrl+Shift+M)" },
        { kind: "cmd", id: "history",      title: "Open Version History",            subtitle: "Review snapshots and restore earlier versions" },
        { kind: "cmd", id: "checkpoint",   title: "Save Version Checkpoint",         subtitle: "Record an instant local snapshot (Ctrl+Shift+S)" },
        { kind: "cmd", id: "exportMd",     title: "Export Self-Contained Markdown",  subtitle: "Embed note images into one portable .md file" },
        { kind: "cmd", id: "settings",     title: "Open Settings",                   subtitle: "Vault, typography, and version history (Ctrl+,)" }
    ]

    function rebuildEntries() {
        const raw = queryField.text.trim()
        const isCmdOnly = raw.startsWith(">")
        const q = isCmdOnly ? raw.slice(1).trim().toLowerCase() : raw.toLowerCase()

        const list = []
        if (!isCmdOnly) {
            const notes = vaultManager.searchQuick(raw, 12)
            for (let i = 0; i < notes.length; ++i) {
                const n = notes[i]
                list.push({
                    kind: "note",
                    id: n.relPath,
                    title: n.title,
                    subtitle: n.folder.length > 0 ? n.folder : (n.excerpt || "Vault root")
                })
            }
        }

        for (let c = 0; c < quickCommands.length; ++c) {
            const cmd = quickCommands[c]
            if (isCmdOnly || q.length > 0) {
                if (q.length === 0
                    || cmd.title.toLowerCase().includes(q)
                    || cmd.subtitle.toLowerCase().includes(q)) {
                    list.push(cmd)
                }
            }
        }

        entries = list
        currentIndex = 0
    }

    function acceptCurrent() {
        if (entries.length === 0) return
        const item = entries[Math.max(0, Math.min(currentIndex, entries.length - 1))]
        close()
        if (item.kind === "note") {
            noteChosen(item.id)
        } else {
            commandTriggered(item.id)
        }
    }

    onOpened: {
        queryField.text = ""
        rebuildEntries()
        queryField.forceActiveFocus()
    }

    background: Rectangle {
        radius: Theme.radiusLarge
        color: Theme.elevatedBg
        border.width: 1
        border.color: Theme.borderStrong
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TextField {
            id: queryField
            Layout.fillWidth: true
            Layout.margins: 10
            implicitHeight: 36
            font.family: Theme.fontUi
            font.pixelSize: 14
            placeholderText: "Jump to note, or type '>' for commands..."
            onTextChanged: switcher.rebuildEntries()

            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Down && switcher.entries.length > 0) {
                    switcher.currentIndex = (switcher.currentIndex + 1) % switcher.entries.length
                    resultsList.positionViewAtIndex(switcher.currentIndex, ListView.Contain)
                    event.accepted = true
                } else if (event.key === Qt.Key_Up && switcher.entries.length > 0) {
                    switcher.currentIndex = (switcher.currentIndex - 1 + switcher.entries.length) % switcher.entries.length
                    resultsList.positionViewAtIndex(switcher.currentIndex, ListView.Contain)
                    event.accepted = true
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    switcher.acceptCurrent()
                    event.accepted = true
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.borderSubtle
        }

        ListView {
            id: resultsList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            topMargin: 6
            bottomMargin: 6
            spacing: 2
            model: switcher.entries

            Label {
                anchors.centerIn: parent
                visible: resultsList.count === 0
                text: "No matching notes or commands"
                font.pixelSize: 12
                color: Theme.textMuted
            }

            delegate: Rectangle {
                id: rowItem
                required property var modelData
                required property int index

                width: resultsList.width - 12
                x: 6
                height: 44
                radius: Theme.radiusSmall
                color: (index === switcher.currentIndex || ma.containsMouse) ? Theme.accentSoft : "transparent"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 10

                    Rectangle {
                        Layout.preferredWidth: 26
                        Layout.preferredHeight: 22
                        radius: 4
                        color: rowItem.modelData.kind === "cmd" ? Theme.accentSoft : Theme.hoverBg

                        Label {
                            anchors.centerIn: parent
                            text: rowItem.modelData.kind === "cmd" ? ">" : "Md"
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            color: rowItem.modelData.kind === "cmd" ? Theme.accent : Theme.textSecondary
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        Label {
                            Layout.fillWidth: true
                            text: rowItem.modelData.title
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: Theme.textPrimary
                            elide: Text.ElideRight
                        }
                        Label {
                            Layout.fillWidth: true
                            text: rowItem.modelData.subtitle
                            font.pixelSize: 11
                            color: Theme.textMuted
                            elide: Text.ElideRight
                        }
                    }
                }

                MouseArea {
                    id: ma
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onEntered: switcher.currentIndex = rowItem.index
                    onClicked: switcher.acceptCurrent()
                }
            }
        }
    }
}
