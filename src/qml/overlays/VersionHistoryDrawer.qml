import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: drawer

    property bool opened: false
    property string noteRelPath: ""
    property string selectedCommitHash: ""

    signal closed()
    signal noteRestored(string relPath)
    signal copyCreated(string newRelPath)

    width: 380
    anchors.top: parent.top
    anchors.bottom: parent.bottom
    anchors.right: parent.right
    visible: opened
    color: Theme.sidebarBg
    z: 600

    function openForNote(relPath) {
        noteRelPath = relPath
        selectedCommitHash = ""
        opened = true
        if (gitHistory.enabled && relPath.length > 0) {
            gitHistory.loadHistoryForNote(relPath)
        }
    }

    function close() {
        opened = false
        closed()
    }

    Connections {
        target: gitHistory
        function onNoteHistoryChanged() {
            if (drawer.opened && gitHistory.noteHistory.length > 0 && drawer.selectedCommitHash.length === 0) {
                drawer.selectedCommitHash = gitHistory.noteHistory[0].hash
                gitHistory.loadDiffForCommit(drawer.noteRelPath, drawer.selectedCommitHash)
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Theme.borderStrong
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 1
        spacing: 0

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 46
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 8
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: "Version History"
                    font.family: Theme.fontUi
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: Theme.textPrimary
                }

                ToolButton {
                    visible: gitHistory.enabled
                    text: "+ Checkpoint"
                    font.pixelSize: 11
                    implicitHeight: 26
                    onClicked: checkpointDialog.open()
                }

                ToolButton {
                    text: "×"
                    font.pixelSize: 16
                    implicitWidth: 28
                    implicitHeight: 28
                    onClicked: drawer.close()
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

        // Disabled onboarding card (non-technical, privacy-first)
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !gitHistory.enabled

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - 48
                spacing: 12

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: "Private Local Version History"
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    color: Theme.textPrimary
                }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: gitHistory.gitAvailable
                        ? "Keep automatic snapshots of every note inside your vault folder so you can review changes and restore earlier drafts anytime. Completely local — nothing ever leaves your device."
                        : "Git is not installed on this system. Install git to enable local version history."
                    font.pixelSize: 12
                    color: Theme.textSecondary
                }
                Button {
                    Layout.alignment: Qt.AlignHCenter
                    enabled: gitHistory.gitAvailable
                    highlighted: true
                    text: "Enable Version History"
                    onClicked: {
                        if (gitHistory.setEnabled(true) && drawer.noteRelPath.length > 0) {
                            gitHistory.loadHistoryForNote(drawer.noteRelPath)
                        }
                    }
                }
            }
        }

        // Enabled Timeline + Diff Viewer
        SplitView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: gitHistory.enabled
            orientation: Qt.Vertical

            handle: Rectangle {
                implicitHeight: 1
                color: Theme.borderSubtle
            }

            // Top: Snapshot Timeline
            ListView {
                id: historyList
                SplitView.preferredHeight: 240
                SplitView.minimumHeight: 120
                clip: true
                spacing: 4
                topMargin: 8
                bottomMargin: 8
                model: gitHistory.noteHistory

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                Label {
                    anchors.centerIn: parent
                    width: parent.width - 40
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    visible: historyList.count === 0
                    text: gitHistory.busy ? "Loading snapshots..." : "No saved snapshots for this note yet.\nClick '+ Checkpoint' to record one."
                    font.pixelSize: 12
                    color: Theme.textMuted
                }

                delegate: Rectangle {
                    id: snapRow
                    required property var modelData
                    required property int index

                    readonly property bool selected: drawer.selectedCommitHash === modelData.hash

                    width: historyList.width - 16
                    x: 8
                    height: snapCol.implicitHeight + 14
                    radius: Theme.radiusSmall
                    color: selected ? Theme.accentSoft : (snapMA.containsMouse ? Theme.hoverBg : "transparent")
                    border.width: selected ? 1 : 0
                    border.color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)

                    ColumnLayout {
                        id: snapCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 7
                        spacing: 2

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                text: snapRow.modelData.relativeTime
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                color: snapRow.selected ? Theme.accent : Theme.textPrimary
                                elide: Text.ElideRight
                            }
                            Label {
                                visible: snapRow.index === 0
                                text: "Latest"
                                font.pixelSize: 10
                                color: Theme.accent
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            text: snapRow.modelData.summary
                            font.pixelSize: 11
                            color: Theme.textSecondary
                            elide: Text.ElideRight
                        }
                    }

                    MouseArea {
                        id: snapMA
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            drawer.selectedCommitHash = snapRow.modelData.hash
                            gitHistory.loadDiffForCommit(drawer.noteRelPath, snapRow.modelData.hash)
                        }
                    }
                }
            }

            // Bottom: Readable Diff Preview + Restore Buttons
            Rectangle {
                SplitView.fillHeight: true
                SplitView.minimumHeight: 160
                color: Theme.canvasBg

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 30
                        color: Theme.sidebarBg

                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            text: "Changes since this version"
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            color: Theme.textMuted
                        }
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true

                        Column {
                            width: Math.max(320, drawer.width - 20)
                            padding: 10
                            spacing: 2

                            Repeater {
                                model: gitHistory.selectedDiff.length > 0 ? gitHistory.selectedDiff.split("\n") : []

                                delegate: Rectangle {
                                    required property string modelData
                                    readonly property bool isAdd: modelData.startsWith("+")
                                    readonly property bool isDel: modelData.startsWith("-")
                                    readonly property bool isHunk: modelData.startsWith("@@")

                                    width: parent.width - 20
                                    height: diffLbl.implicitHeight + 4
                                    radius: 3
                                    color: isAdd ? Qt.rgba(0.18, 0.72, 0.36, Theme.isDark ? 0.20 : 0.14)
                                         : (isDel ? Qt.rgba(0.88, 0.28, 0.28, Theme.isDark ? 0.20 : 0.14) : "transparent")

                                    Label {
                                        id: diffLbl
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.leftMargin: 6
                                        anchors.rightMargin: 6
                                        text: parent.modelData
                                        wrapMode: Text.Wrap
                                        font.family: Theme.fontMono
                                        font.pixelSize: 11
                                        color: parent.isHunk ? Theme.accent : Theme.textPrimary
                                    }
                                }
                            }
                        }
                    }

                    // Restore / Save as Copy footer
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 46
                        color: Theme.sidebarBg

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            height: 1
                            color: Theme.borderSubtle
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 8

                            Button {
                                Layout.fillWidth: true
                                text: "Restore Version"
                                highlighted: true
                                enabled: drawer.selectedCommitHash.length > 0 && !gitHistory.busy
                                onClicked: {
                                    if (gitHistory.restoreVersion(drawer.noteRelPath, drawer.selectedCommitHash)) {
                                        drawer.noteRestored(drawer.noteRelPath)
                                    }
                                }
                            }

                            Button {
                                text: "Save as Copy"
                                enabled: drawer.selectedCommitHash.length > 0 && !gitHistory.busy
                                onClicked: {
                                    const copyPath = gitHistory.duplicateVersionAsCopy(drawer.noteRelPath, drawer.selectedCommitHash)
                                    if (copyPath.length > 0) {
                                        drawer.copyCreated(copyPath)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: checkpointDialog
        title: "Save Named Checkpoint"
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Ok | Dialog.Cancel

        onOpened: {
            checkpointField.text = ""
            checkpointField.forceActiveFocus()
        }
        onAccepted: {
            blockDocument.saveNow()
            gitHistory.createSnapshot(checkpointField.text)
        }

        ColumnLayout {
            width: 300
            spacing: 8
            Label {
                text: "Optional checkpoint label"
                font.pixelSize: 12
                color: Theme.textSecondary
            }
            TextField {
                id: checkpointField
                Layout.fillWidth: true
                placeholderText: "e.g. Before major rewrite"
                onAccepted: checkpointDialog.accept()
            }
        }
    }
}
