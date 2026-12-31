import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Rectangle {
    id: lightbox

    property string imageUrl: ""
    property string caption: ""

    anchors.fill: parent
    color: Qt.rgba(0, 0, 0, 0.84)
    visible: false
    z: 900
    focus: visible

    function open(url, cap) {
        imageUrl = url
        caption = cap || ""
        visible = true
        forceActiveFocus()
    }

    function close() {
        visible = false
    }

    MouseArea {
        anchors.fill: parent
        onClicked: lightbox.close()
    }

    Keys.onEscapePressed: lightbox.close()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 36
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }

            Rectangle {
                width: 32
                height: 32
                radius: 16
                color: closeMA.containsMouse ? Qt.rgba(1, 1, 1, 0.24) : Qt.rgba(1, 1, 1, 0.12)

                Label {
                    anchors.centerIn: parent
                    text: "×"
                    font.pixelSize: 18
                    color: "#ffffff"
                }

                MouseArea {
                    id: closeMA
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: lightbox.close()
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Image {
                anchors.fill: parent
                source: lightbox.imageUrl
                asynchronous: true
                smooth: true
                mipmap: true
                fillMode: Image.PreserveAspectFit
            }
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            visible: lightbox.caption.length > 0
            text: lightbox.caption
            font.family: Theme.fontUi
            font.pixelSize: 13
            color: Qt.rgba(1, 1, 1, 0.85)
        }
    }
}
