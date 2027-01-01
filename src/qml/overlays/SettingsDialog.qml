import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Notes 1.0

Dialog {
    id: settingsDlg

    property int readingWidth: 740
    property int bodyFontSize: 15
    property string dropCapSerif: "DejaVu Serif"

    signal requestSwitchVault()
    signal readingWidthUpdated(int px)
    signal bodyFontSizeUpdated(int px)
    signal dropCapSerifUpdated(string family)

    title: "Notes Settings"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: 520
    height: 500
    standardButtons: Dialog.Close

    property string orphanResultText: ""

    ScrollView {
        anchors.fill: parent
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: settingsDlg.availableWidth - 12
            spacing: 16

            // 1. Vault & Privacy
            GroupBox {
                Layout.fillWidth: true
                title: "Private Local Vault"

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    Label {
                        Layout.fillWidth: true
                        text: vaultManager.vaultPath
                        font.family: Theme.fontMono
                        font.pixelSize: 11
                        color: Theme.textSecondary
                        elide: Text.ElideMiddle
                    }

                    RowLayout {
                        spacing: 8
                        Button {
                            text: "Switch Vault Folder..."
                            onClicked: settingsDlg.requestSwitchVault()
                        }
                        Button {
                            text: "Clean Unused Images"
                            onClicked: {
                                const removed = imageAssetManager.removeOrphanAssets()
                                settingsDlg.orphanResultText = removed === 0
                                    ? "No unused images found."
                                    : ("Moved " + removed + " unused image(s) to Trash.")
                            }
                        }
                    }

                    Label {
                        visible: settingsDlg.orphanResultText.length > 0
                        text: settingsDlg.orphanResultText
                        font.pixelSize: 11
                        color: Theme.accent
                    }
                }
            }

            // 2. Editor & Typography
            GroupBox {
                Layout.fillWidth: true
                title: "Editor & Typography"

                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    rowSpacing: 8
                    columnSpacing: 12

                    Label { text: "Reading column width"; color: Theme.textSecondary; font.pixelSize: 12 }
                    ComboBox {
                        Layout.fillWidth: true
                        model: ["Comfortable (680 px)", "Balanced (740 px)", "Wide (860 px)"]
                        currentIndex: settingsDlg.readingWidth <= 680 ? 0 : (settingsDlg.readingWidth >= 860 ? 2 : 1)
                        onActivated: function(idx) {
                            const widths = [680, 740, 860]
                            settingsDlg.readingWidthUpdated(widths[idx])
                        }
                    }

                    Label { text: "Body font size"; color: Theme.textSecondary; font.pixelSize: 12 }
                    ComboBox {
                        Layout.fillWidth: true
                        model: ["14 px", "15 px (Default)", "16 px", "18 px"]
                        currentIndex: [14, 15, 16, 18].indexOf(settingsDlg.bodyFontSize) >= 0
                                      ? [14, 15, 16, 18].indexOf(settingsDlg.bodyFontSize) : 1
                        onActivated: function(idx) {
                            const sizes = [14, 15, 16, 18]
                            settingsDlg.bodyFontSizeUpdated(sizes[idx])
                        }
                    }

                    Label { text: "Drop Cap serif font"; color: Theme.textSecondary; font.pixelSize: 12 }
                    ComboBox {
                        Layout.fillWidth: true
                        model: ["DejaVu Serif", "Georgia", "Serif"]
                        currentIndex: Math.max(0, model.indexOf(settingsDlg.dropCapSerif))
                        onActivated: function(idx) {
                            settingsDlg.dropCapSerifUpdated(model[idx])
                        }
                    }
                }
            }

            // 3. Optional Local Git Version History
            GroupBox {
                Layout.fillWidth: true
                title: "Version History (Local Git)"

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    CheckBox {
                        text: gitHistory.gitAvailable
                            ? "Enable private local version history for this vault"
                            : "Git CLI not found on this system"
                        enabled: gitHistory.gitAvailable
                        checked: gitHistory.enabled
                        onToggled: gitHistory.setEnabled(checked)
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        enabled: gitHistory.enabled
                        spacing: 10

                        Label {
                            text: "Auto-snapshot after editing pauses"
                            font.pixelSize: 12
                            color: Theme.textSecondary
                        }
                        Item { Layout.fillWidth: true }
                        ComboBox {
                            implicitWidth: 140
                            model: ["Manual only", "1 minute", "5 minutes", "15 minutes", "30 minutes"]
                            readonly property var mins: [0, 1, 5, 15, 30]
                            currentIndex: Math.max(0, mins.indexOf(gitHistory.autoSnapshotMinutes))
                            onActivated: function(idx) {
                                gitHistory.autoSnapshotMinutes = mins[idx]
                            }
                        }
                    }
                }
            }

            // 4. Keyboard Shortcuts Cheat Sheet
            GroupBox {
                Layout.fillWidth: true
                title: "Keyboard Shortcuts"

                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    rowSpacing: 4
                    columnSpacing: 16

                    Repeater {
                        model: [
                            ["Ctrl+N", "New note"],
                            ["Ctrl+K", "Quick Switcher & commands"],
                            ["Ctrl+S", "Save immediately"],
                            ["Ctrl+Shift+S", "Save Version History checkpoint"],
                            ["Ctrl+Shift+M", "Toggle Raw Markdown source"],
                            ["Ctrl+\\ or F11", "Toggle Focus Mode"],
                            ["Ctrl+Z / Ctrl+Shift+Z", "Undo / Redo"],
                            ["Alt+Up / Alt+Down", "Move block up / down"],
                            ["/", "Insert block menu (Heading, Drop Cap, Image, Task Board...)"]
                        ]

                        delegate: RowLayout {
                            required property var modelData
                            Layout.columnSpan: 2
                            Layout.fillWidth: true

                            Label {
                                Layout.preferredWidth: 150
                                text: modelData[0]
                                font.family: Theme.fontMono
                                font.pixelSize: 11
                                color: Theme.accent
                            }
                            Label {
                                Layout.fillWidth: true
                                text: modelData[1]
                                font.pixelSize: 12
                                color: Theme.textSecondary
                            }
                        }
                    }
                }
            }
        }
    }
}
