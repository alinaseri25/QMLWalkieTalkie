import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import "../components"

Item {
    id: root
    anchors.fill: parent

    required property var theme
    required property var backend

    // ===== Localization Properties =====
    readonly property bool isRTL: theme.isRTL

    readonly property string txtSettings: theme.t("settings.title")
    readonly property string txtUUIDLabel: theme.t("settings.uuid")
    readonly property string txtInputSource: theme.t("settings.input")
    readonly property string txtOutputSource: theme.t("settings.output")
    readonly property string txtYourGroup: theme.t("settings.group")
    readonly property string txtTargetGroup: theme.t("settings.target")
    readonly property string txtBufferSize: theme.t("settings.buffer")
    readonly property string txtCancel: theme.t("actions.cancel")
    readonly property string txtApply: theme.t("actions.apply")

    // ===== State =====
    property int myId: 1
    property int sendToId: 255
    property int inputDeviceIndex: 0
    property int outputDeviceIndex: 0
    property int outputBufferSize: 1024

    signal applyClicked(int myId, int sendToId, int inputDeviceIndex, int outputDeviceIndex, int outputBufferSize)
    signal cancelClicked()

    // ===== Card =====
    Rectangle {
        anchors.fill: parent
        radius: theme.radius.md
        color: theme.surface
        border.color: theme.border
        border.width: 1

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // ===== Header =====
            Rectangle {
                Layout.fillWidth: true
                height: theme.headerHeight
                color: theme.surface

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: theme.spacing.sm

                    Text {
                        text: txtSettings
                        font.pixelSize: theme.fontSize.md
                        font.bold: true
                        color: theme.textPrimary
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignLeft
                    }
                }
            }

            // ===== Content =====
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: theme.spacing.md
                spacing: theme.spacing.md

                ColumnLayout {
                    spacing: theme.spacing.xs
                    Text {
                        text: txtUUIDLabel
                        color: theme.textSecondary
                        font.pixelSize: theme.fontSize.xs
                    }

                    Text {
                        id: txtUUID
                        text: "---"
                        color: theme.textSecondary
                        font.pixelSize: theme.fontSize.xs
                    }
                }

                // Audio Input
                ColumnLayout {
                    spacing: theme.spacing.xs
                    Text {
                        text: txtInputSource
                        color: theme.textSecondary
                        font.pixelSize: theme.fontSize.xs
                    }
                    ComboBox {
                        Layout.fillWidth: true
                        model: audioBackend.inputDevicesModel

                        Component.onCompleted: ensureSelection()
                        onCountChanged: ensureSelection()

                        function ensureSelection() {
                            if (count > 0 && currentIndex === -1) {
                                currentIndex = 0
                                inputDeviceIndex = 0
                            }
                        }

                        currentIndex: inputDeviceIndex
                        onCurrentIndexChanged: inputDeviceIndex = currentIndex
                        textRole: "display"
                    }
                }

                // Audio Output
                ColumnLayout {
                    spacing: theme.spacing.xs
                    Text {
                        text: txtOutputSource
                        color: theme.textSecondary
                        font.pixelSize: theme.fontSize.xs
                    }
                    ComboBox {
                        Layout.fillWidth: true
                        model: audioBackend.outputDevicesModel

                        Component.onCompleted: ensureSelection()
                        onCountChanged: ensureSelection()

                        function ensureSelection() {
                            if (count > 0 && currentIndex === -1) {
                                currentIndex = 0
                                // باگ جزئی در کد اصلی شما: اینجا باید outputDeviceIndex مقداردهی میشد
                                outputDeviceIndex = 0
                            }
                        }

                        currentIndex: outputDeviceIndex
                        onCurrentIndexChanged: outputDeviceIndex = currentIndex
                        textRole: "display"
                    }
                }

                // My ID
                ColumnLayout {
                    spacing: theme.spacing.xs
                    Text {
                        text: txtYourGroup
                        color: theme.textSecondary
                        font.pixelSize: theme.fontSize.xs
                    }
                    SpinBox {
                        from: 0
                        to: 255
                        value: myId
                        editable: true
                        onValueModified: myId = value
                    }
                }

                // Send To ID
                ColumnLayout {
                    spacing: theme.spacing.xs
                    Text {
                        text: txtTargetGroup
                        color: theme.textSecondary
                        font.pixelSize: theme.fontSize.xs
                    }
                    SpinBox {
                        from: 0
                        to: 255
                        value: sendToId
                        editable: true
                        onValueModified: sendToId = value
                    }
                }

                // Buffer Size
                ColumnLayout {
                    spacing: theme.spacing.xs
                    Text {
                        text: txtBufferSize
                        color: theme.textSecondary
                        font.pixelSize: theme.fontSize.xs
                    }
                    ComboBox {
                        Layout.fillWidth: true
                        model: [
                                   { text: "1KB", value: 1024 },
                                   { text: "2KB", value: 2048 },
                                   { text: "3KB", value: 3072 }
                               ]
                        textRole: "text"
                        currentIndex: root.outputBufferSize / 1024 - 1
                        onActivated: index => root.outputBufferSize = (index + 1) * 1024
                    }
                }
            }

            // ===== Footer =====
            Rectangle {
                Layout.fillWidth: true
                height: 72
                color: theme.surface

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: theme.border
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.margins: theme.spacing.sm
                        spacing: theme.spacing.sm

                        CButton {
                            text: txtCancel
                            theme: root.theme
                            Layout.fillWidth: true
                            backgroundColor: root.theme.surfaceAlt
                            onClicked: root.cancelClicked()
                        }

                        CButton {
                            text: txtApply
                            theme: root.theme
                            Layout.fillWidth: true
                            backgroundColor: root.theme.surfaceAlt
                            onClicked: root.applyClicked(
                                myId,
                                sendToId,
                                inputDeviceIndex,
                                outputDeviceIndex,
                                outputBufferSize
                            )
                        }
                    }
                }
            }
        }
    }

    Connections{
        target: backend
        function onSetUUID(UUID){
            txtUUID.text = UUID
        }
    }
}
