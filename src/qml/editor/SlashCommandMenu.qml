import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: menu

    property string query: ""
    property int currentIndex: 0
    property bool replaceCurrentBlock: true

    signal commandChosen(string blockType, bool toggleDropCap)
    signal dismissed()

    readonly property var allCommands: [
        { type: "paragraph",    dropCap: false, badge: "T",   title: "Text",           desc: "Plain writing paragraph",         keywords: "text paragraph p" },
        { type: "heading1",     dropCap: false, badge: "H1",  title: "Heading 1",      desc: "Large section title",             keywords: "h1 heading title large" },
        { type: "heading2",     dropCap: false, badge: "H2",  title: "Heading 2",      desc: "Medium section heading",          keywords: "h2 heading subtitle" },
        { type: "heading3",     dropCap: false, badge: "H3",  title: "Heading 3",      desc: "Small subsection heading",        keywords: "h3 heading small" },
        { type: "bulletList",   dropCap: false, badge: "•",   title: "Bullet List",    desc: "Simple unordered list",           keywords: "bullet ul list dots" },
        { type: "numberedList", dropCap: false, badge: "1.",  title: "Numbered List",  desc: "Ordered step-by-step list",       keywords: "number ol ordered list" },
        { type: "checklist",    dropCap: false, badge: "☑",   title: "Checklist",      desc: "Track tasks with checkboxes",     keywords: "todo task check checklist box" },
        { type: "quote",        dropCap: false, badge: "❝",   title: "Quote",          desc: "Highlight a quotation or callout",keywords: "quote blockquote callout" },
        { type: "code",         dropCap: false, badge: "</>", title: "Code Block",     desc: "Formatted monospace code",        keywords: "code snippet pre fence" },
        { type: "divider",      dropCap: false, badge: "—",   title: "Divider",        desc: "Visual horizontal separator",     keywords: "divider hr line separator" },
        { type: "paragraph",    dropCap: true,  badge: "A",   title: "Drop Cap",       desc: "Editorial oversized first letter",keywords: "dropcap drop cap editorial" },
        { type: "image",        dropCap: false, badge: "IMG", title: "Image",          desc: "Insert photo or screenshot",      keywords: "image img photo picture media" },
        { type: "table",        dropCap: false, badge: "⊞",   title: "Table",          desc: "Editable grid of rows & columns", keywords: "table grid rows columns" },
        { type: "taskBoard",    dropCap: false, badge: "▤",   title: "Task Board",     desc: "Kanban columns & cards",          keywords: "board kanban taskboard tasks" }
    ]

    readonly property var filteredCommands: {
        const q = query.trim().toLowerCase()
        if (q.length === 0) return allCommands
        return allCommands.filter(function(item) {
            return item.title.toLowerCase().includes(q)
                || item.keywords.toLowerCase().includes(q)
                || item.desc.toLowerCase().includes(q)
        })
    }

    onFilteredCommandsChanged: {
        if (currentIndex >= filteredCommands.length) {
            currentIndex = Math.max(0, filteredCommands.length - 1)
        }
    }

    function moveSelection(delta) {
        if (filteredCommands.length === 0) return
        currentIndex = (currentIndex + delta + filteredCommands.length) % filteredCommands.length
        cmdList.positionViewAtIndex(currentIndex, ListView.Contain)
    }

    function acceptCurrent() {
        if (filteredCommands.length === 0) {
            dismissed()
            return
        }
        const item = filteredCommands[currentIndex]
        commandChosen(item.type, item.dropCap)
    }

    width: 268
    height: Math.min(filteredCommands.length * 44 + 16, 320)
    radius: Theme.radiusMedium
    color: Theme.elevatedBg
    border.width: 1
    border.color: Theme.borderStrong
    visible: false
    z: 200

    ListView {
        id: cmdList
        anchors.fill: parent
        anchors.margins: 6
        clip: true
        spacing: 2
        model: menu.filteredCommands

        Label {
            anchors.centerIn: parent
            visible: menu.filteredCommands.length === 0
            text: "No matching blocks"
            font.pixelSize: 12
            color: Theme.textMuted
        }

        delegate: Rectangle {
            id: cmdRow
            required property var modelData
            required property int index

            width: cmdList.width
            height: 42
            radius: Theme.radiusSmall
            color: (index === menu.currentIndex || rowArea.containsMouse) ? Theme.accentSoft : "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 10

                Rectangle {
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    radius: 6
                    color: Theme.hoverBg
                    border.width: 1
                    border.color: Theme.borderSubtle

                    Label {
                        anchors.centerIn: parent
                        text: cmdRow.modelData.badge
                        font.family: cmdRow.modelData.dropCap ? Theme.fontSerif : Theme.fontUi
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: Theme.textPrimary
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1

                    Label {
                        Layout.fillWidth: true
                        text: cmdRow.modelData.title
                        font.family: Theme.fontUi
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        color: Theme.textPrimary
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.fillWidth: true
                        text: cmdRow.modelData.desc
                        font.pixelSize: 11
                        color: Theme.textMuted
                        elide: Text.ElideRight
                    }
                }
            }

            MouseArea {
                id: rowArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onEntered: menu.currentIndex = cmdRow.index
                onClicked: menu.commandChosen(cmdRow.modelData.type, cmdRow.modelData.dropCap)
            }
        }
    }
}
