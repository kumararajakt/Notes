import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: rawView
    color: Theme.canvasBg

    signal requestVisualMode()

    property bool syncingFromDoc: false

    function loadFromDocument() {
        syncingFromDoc = true
        rawEdit.text = blockDocument.toRawMarkdown()
        syncingFromDoc = false
    }

    function commitToDocument() {
        if (!syncingFromDoc) {
            blockDocument.applyRawMarkdown(rawEdit.text)
        }
    }

    onVisibleChanged: {
        if (visible) {
            loadFromDocument()
            rawEdit.forceActiveFocus()
        } else {
            syncTimer.stop()
            commitToDocument()
        }
    }

    Timer {
        id: syncTimer
        interval: 350
        repeat: false
        onTriggered: rawView.commitToDocument()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Subtle source mode banner
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 34
            color: Theme.sidebarBg

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 16
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: "Raw Markdown Source — plain-text .md synced live with the WYSIWYG block editor"
                    font.pixelSize: 12
                    color: Theme.textSecondary
                    elide: Text.ElideRight
                }

                Button {
                    text: "Back to WYSIWYG (Ctrl+Shift+M)"
                    font.pixelSize: 11
                    implicitHeight: 24
                    onClicked: rawView.requestVisualMode()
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

            Item {
                width: Math.max(rawView.width, 400)
                implicitHeight: Math.max(rawView.height - 40, rawEdit.implicitHeight + 96)

                TextArea {
                    id: rawEdit
                    width: Math.min(parent.width - 72, 780)
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    anchors.topMargin: 24
                    wrapMode: TextEdit.Wrap
                    font.family: Theme.fontMono
                    font.pixelSize: 13
                    color: Theme.textPrimary
                    selectionColor: Theme.accentSoft
                    selectedTextColor: Theme.textPrimary
                    background: null

                    onTextChanged: {
                        if (!rawView.syncingFromDoc) {
                            syncTimer.restart()
                        }
                    }
                }
            }
        }
    }
}
