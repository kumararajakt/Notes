import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Item {
    id: root

    property int blockIndex: -1
    property string imagePath: ""
    property string imageCaption: ""
    property int imageWidthPercent: 100
    property string imageAlign: "center"
    property var canvas: null

    property bool isResizing: false
    property int liveWidthPercent: imageWidthPercent

    onImageWidthPercentChanged: {
        if (!isResizing) liveWidthPercent = imageWidthPercent
    }

    readonly property string resolvedUrl: imageAssetManager.resolveImageUrl(imagePath)
    readonly property int effectivePercent: isResizing ? liveWidthPercent : imageWidthPercent
    readonly property real targetWidth: {
        const base = Math.max(180, root.width)
        if (imageAlign === "wide" || imageAlign === "full") return base
        return Math.max(160, base * (effectivePercent / 100.0))
    }

    implicitHeight: imgCol.implicitHeight + 16

    function focusAt() {
        captionField.forceActiveFocus()
    }

    function snapWidthPercent(pct) {
        const clamped = Math.max(25, Math.min(100, Math.round(pct)))
        const stops = [33, 50, 75, 100]
        for (let i = 0; i < stops.length; ++i) {
            if (Math.abs(clamped - stops[i]) <= 3) return stops[i]
        }
        return clamped
    }

    Column {
        id: imgCol
        width: root.targetWidth
        y: 8
        x: root.imageAlign === "left" ? 0 : Math.max(0, (root.width - width) / 2)
        spacing: 6

        Rectangle {
            id: frame
            width: parent.width
            height: {
                if (img.status === Image.Ready && img.implicitWidth > 0 && img.implicitHeight > 0) {
                    return Math.max(80, Math.min(620, width * (img.implicitHeight / img.implicitWidth)))
                }
                return 180
            }
            radius: Theme.radiusMedium
            color: Theme.hoverBg
            border.width: 1
            border.color: (frameHover.hovered || root.isResizing) ? Theme.borderStrong : Theme.borderSubtle
            clip: true

            HoverHandler { id: frameHover }

            Image {
                id: img
                anchors.fill: parent
                source: root.resolvedUrl
                asynchronous: true
                cache: true
                smooth: true
                mipmap: true
                fillMode: Image.PreserveAspectFit
                opacity: status === Image.Ready ? 1.0 : 0.0
                Behavior on opacity { NumberAnimation { duration: Theme.animNormal } }
            }

            // Loading / Missing placeholder
            ColumnLayout {
                anchors.centerIn: parent
                visible: img.status !== Image.Ready
                spacing: 4

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: img.status === Image.Error ? "Image not found" : "Loading image..."
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: Theme.textSecondary
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: root.imagePath
                    font.pixelSize: 11
                    color: Theme.textMuted
                    elide: Text.ElideMiddle
                }
            }

            // Double-click opens Lightbox
            MouseArea {
                anchors.fill: parent
                onDoubleClicked: {
                    if (root.canvas && img.status === Image.Ready) {
                        root.canvas.openLightbox(root.resolvedUrl, root.imageCaption)
                    }
                }
            }

            // Hover Overlay Toolbar (Alignment, Lightbox, Replace, Delete)
            Rectangle {
                id: overlayBar
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 8
                height: 28
                width: barRow.implicitWidth + 10
                radius: 6
                color: Qt.rgba(0.08, 0.08, 0.1, 0.82)
                opacity: (frameHover.hovered && !root.isResizing) ? 1.0 : 0.0
                visible: opacity > 0.01
                Behavior on opacity { NumberAnimation { duration: Theme.animFast } }

                Row {
                    id: barRow
                    anchors.centerIn: parent
                    spacing: 2

                    Repeater {
                        model: [
                            { id: "left",    label: "Left" },
                            { id: "center",  label: "Center" },
                            { id: "full",    label: "Full" },
                            { id: "zoom",    label: "Zoom" },
                            { id: "replace", label: "Replace" },
                            { id: "delete",  label: "×" }
                        ]

                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool activeAlign:
                                (modelData.id === root.imageAlign)
                                || (modelData.id === "full" && root.imageAlign === "wide")

                            height: 22
                            width: lbl.implicitWidth + 10
                            radius: 4
                            color: activeAlign ? Theme.accent : (btnMA.containsMouse ? Qt.rgba(1, 1, 1, 0.18) : "transparent")

                            Label {
                                id: lbl
                                anchors.centerIn: parent
                                text: parent.modelData.label
                                font.pixelSize: 11
                                color: "#ffffff"
                            }

                            MouseArea {
                                id: btnMA
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    const act = parent.modelData.id
                                    if (act === "left") {
                                        blockDocument.updateImageProperties(root.blockIndex, root.imageCaption, Math.min(root.imageWidthPercent, 75), "left", false)
                                    } else if (act === "center") {
                                        blockDocument.updateImageProperties(root.blockIndex, root.imageCaption, root.imageWidthPercent, "center", false)
                                    } else if (act === "full") {
                                        blockDocument.updateImageProperties(root.blockIndex, root.imageCaption, 100, "full", false)
                                    } else if (act === "zoom") {
                                        if (root.canvas) root.canvas.openLightbox(root.resolvedUrl, root.imageCaption)
                                    } else if (act === "replace") {
                                        if (root.canvas) root.canvas.openImagePicker(root.blockIndex, root.blockIndex)
                                    } else if (act === "delete") {
                                        blockDocument.deleteBlock(root.blockIndex)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Live Resize Percentage Pill
            Rectangle {
                visible: root.isResizing
                anchors.centerIn: parent
                width: pctLabel.implicitWidth + 18
                height: 26
                radius: 13
                color: Qt.rgba(0.08, 0.08, 0.1, 0.85)

                Label {
                    id: pctLabel
                    anchors.centerIn: parent
                    text: root.liveWidthPercent + "%"
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    color: "#ffffff"
                }
            }

            // Left & Right Edge Drag-Resize Handles
            Repeater {
                model: [{ side: -1 }, { side: 1 }]

                delegate: Item {
                    required property var modelData
                    readonly property int side: modelData.side

                    width: 16
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.left: side < 0 ? parent.left : undefined
                    anchors.right: side > 0 ? parent.right : undefined

                    Rectangle {
                        anchors.centerIn: parent
                        width: 4
                        height: Math.min(48, parent.height * 0.35)
                        radius: 2
                        color: "#ffffff"
                        border.width: 1
                        border.color: Qt.rgba(0, 0, 0, 0.35)
                        opacity: (frameHover.hovered || root.isResizing) ? 0.9 : 0.0
                        Behavior on opacity { NumberAnimation { duration: Theme.animFast } }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.SizeHorCursor
                        property real startGlobalX: 0
                        property int startPct: 100

                        onPressed: function(mouse) {
                            root.isResizing = true
                            startGlobalX = mapToItem(root, mouse.x, 0).x
                            startPct = (root.imageAlign === "full" || root.imageAlign === "wide") ? 100 : root.imageWidthPercent
                            root.liveWidthPercent = startPct
                        }
                        onPositionChanged: function(mouse) {
                            if (!root.isResizing) return
                            const curX = mapToItem(root, mouse.x, 0).x
                            const dx = (curX - startGlobalX) * side
                            // Centered images expand symmetrically (2x visual change)
                            const multiplier = (root.imageAlign === "left") ? 1.0 : 2.0
                            const deltaPct = (dx * multiplier / Math.max(180, root.width)) * 100.0
                            root.liveWidthPercent = root.snapWidthPercent(startPct + deltaPct)
                        }
                        onReleased: {
                            root.isResizing = false
                            const nextAlign = (root.imageAlign === "full" || root.imageAlign === "wide")
                                ? (root.liveWidthPercent >= 98 ? "full" : "center")
                                : root.imageAlign
                            blockDocument.updateImageProperties(
                                root.blockIndex, root.imageCaption, root.liveWidthPercent, nextAlign, true)
                        }
                    }
                }
            }
        }

        // Inline Editable Caption
        TextField {
            id: captionField
            width: parent.width
            implicitHeight: 24
            horizontalAlignment: root.imageAlign === "left" ? Text.AlignLeft : Text.AlignHCenter
            text: root.imageCaption
            placeholderText: (frameHover.hovered || activeFocus) ? "Add a caption..." : ""
            font.family: Theme.fontUi
            font.pixelSize: 12
            color: Theme.textSecondary
            placeholderTextColor: Theme.textMuted
            background: null

            onEditingFinished: {
                blockDocument.updateImageProperties(
                    root.blockIndex, text.trim(), root.imageWidthPercent, root.imageAlign, false)
            }
        }
    }
}
