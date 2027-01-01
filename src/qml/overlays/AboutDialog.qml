import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Popup {
    id: about

    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    width: 310
    height: 320
    anchors.centerIn: Overlay.overlay
    padding: 0

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.35)
    }

    background: Rectangle {
        radius: 16
        color: Theme.elevatedBg
        border.width: 1
        border.color: Theme.borderStrong
    }

    // Top-left circular close button
    Rectangle {
        id: closeBtn
        x: 14
        y: 14
        width: 26
        height: 26
        radius: 13
        color: closeMA.containsMouse ? Theme.hoverBg : "transparent"
        border.width: 1
        border.color: Theme.borderSubtle

        Label {
            anchors.centerIn: parent
            text: "×"
            font.pixelSize: 15
            color: Theme.textSecondary
        }

        MouseArea {
            id: closeMA
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: about.close()
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: parent.width - 56
        spacing: 10

        // App Icon (minimalist SVG)
        Image {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 4
            source: "qrc:/icons/notes.svg"
            sourceSize.width: 82
            sourceSize.height: 82
            width: 82
            height: 82
            smooth: true
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: "Notes"
            font.family: Theme.fontUi
            font.pixelSize: 22
            font.weight: Font.Bold
            color: Theme.textPrimary
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: "Private plain-text Markdown notes\nwith a WYSIWYG block editor."
            font.family: Theme.fontUi
            font.pixelSize: 13
            color: Theme.textSecondary
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 2
            text: "Version " + Qt.application.version
            font.family: Theme.fontUi
            font.pixelSize: 12
            color: Theme.textMuted
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            text: "https://github.com/kumararajakt/Notes"
            font.family: Theme.fontUi
            font.pixelSize: 12
            font.underline: true
            color: Theme.accent

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: Qt.openUrlExternally("https://github.com/kumararajakt/Notes")
            }
        }
    }
}
