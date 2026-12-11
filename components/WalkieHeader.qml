import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import "../theme"

Rectangle {
    id: root
    required property var theme
    signal settingsClicked()

    height: theme.headerHeight
    width: parent.width
    color: theme.surface
    border.color: theme.border
    border.width: 1

    Text {
        anchors.centerIn: parent
        text: theme.t("app.title")
        font.pixelSize: theme.fontSize.md
        font.bold: true
        color: theme.textPrimary
    }

    ToolButton {
        id: languageButton
        objectName: "languageButton"
        width: 56
        height: 42
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: theme.spacing.sm
        text: theme.language
        Accessible.name: theme.t("app.language")
        contentItem: Text {
            text: languageButton.text
            color: root.theme.textPrimary
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: theme.radius.md
            color: theme.surfaceAlt
        }
        onClicked: languageMenu.open()
        Menu {
            id: languageMenu
            width: 96
            x: root.theme.isRTL ? languageButton.width - width : 0
            y: languageButton.height
            background: Rectangle {
                color: root.theme.surfaceAlt
                radius: root.theme.radius.md
                border.color: root.theme.border
            }
            Repeater {
                model: localizer.languages
                MenuItem {
                    required property string modelData
                    text: modelData
                    checked: root.theme.language === modelData
                    palette.text: root.theme.textPrimary
                    palette.windowText: root.theme.textPrimary
                    onTriggered: localizer.load(modelData)
                }
            }
        }
    }

    Rectangle {
        width: 42
        height: 42
        radius: 42/2
        anchors.right: settigPanel.left
        anchors.verticalCenter: parent.verticalCenter
        anchors.rightMargin: theme.spacing.sm
        color: root.theme.surfaceAlt

        CButton {
            id: showAbout
            theme: root.theme

            text: "i"
            implicitWidth: 42
            implicitHeight: 42
            radius: implicitHeight / 2

            backgroundColor: root.theme.surfaceAlt
            textColor: root.theme.textOnAccent

            Layout.alignment: Qt.AlignVCenter

            onClicked: aboutDialog.open()
        }
    }

    Rectangle {
        id: settigPanel
        width: 42
        height: 42
        radius: theme.radius.md
        color: theme.hoverColor

        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.rightMargin: theme.spacing.sm

        Text {
            anchors.centerIn: parent
            text: "⚙️"
            font.pixelSize: 20
            color: theme.textPrimary
        }

        MouseArea {
            anchors.fill: parent
            onClicked: root.settingsClicked()
        }
    }
}
