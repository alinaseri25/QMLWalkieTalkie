import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"
import "theme"
import "pages"

ApplicationWindow {
    id: window
    width: 360
    height: 640
    visible: true
    title: appTheme.t("app.title")

    Theme { id: appTheme }

    LayoutMirroring.enabled: appTheme.isRTL
    LayoutMirroring.childrenInherit: true

    ListModel {
        id: chatModel
    }

    background: Rectangle {
        color: appTheme.background
    }

    signal settingapplied(
        int myId,
        int sendToId,
        int inputDeviceIndex,
        int outputDeviceIndex,
        int outputBufferSize
    )
    signal startSend()
    signal stopSend()
    signal qmlLoaded()

    signal sendMessage(string msg)
    signal videoCallRequested()
    onVideoCallRequested: audioBackend.changeCameraState(audioBackend.cameraStatus === "off")

    /* ========= STATE ========= */
    property bool handsFree: false
    property bool pttPressed: false
    property bool handsFreeLatched: false

    readonly property bool transmitting:
        handsFree ? handsFreeLatched : pttPressed

    /* ========= HEADER ========= */
    WalkieHeader {
        id: header
        theme: appTheme
        width: parent.width
        anchors.top: parent.top

        onSettingsClicked: settingsDialog.open()
    }

    /* ========= MAIN ========= */
    Item {
        anchors.top: header.bottom
        anchors.bottom: footer.top
        anchors.left: parent.left
        anchors.right: parent.right

        Rectangle {
            id: pttButton
            width: 200
            height: 200
            radius: 100
            anchors.top: parent.top
            anchors.topMargin: 20
            anchors.horizontalCenter: parent.horizontalCenter

            color: transmitting
                ? appTheme.accentRed
                : appTheme.accentOrange

            border.color: appTheme.border
            border.width: 1

            Text {
                anchors.centerIn: parent
                text: transmitting ? appTheme.t("talk.active") : appTheme.t("talk.press")
                color: transmitting ? "white" : "black"
                font.pixelSize: appTheme.fontSize.sm
                font.bold: true
            }

            MouseArea {
                anchors.fill: parent

                onPressed: {
                    if (!handsFree)
                    {
                        pttPressed = true
                        startSend()
                    }
                }
                onReleased: {
                    if (!handsFree)
                    {
                        pttPressed = false
                        stopSend()
                    }
                }
                onCanceled: {
                    if (!handsFree)
                        pttPressed = false
                }
                onClicked: {
                    if (handsFree)
                        handsFreeLatched = !handsFreeLatched
                }
            }
        }

        Rectangle {
            id: videoCallButton
            width: 52
            height: 52
            radius: width / 2
            anchors.right: pttButton.left
            anchors.rightMargin: appTheme.spacing.md
            anchors.verticalCenter: pttButton.verticalCenter
            readonly property string status: audioBackend.cameraStatus
            color: status === "on" ? appTheme.accentGreen
                 : status === "off" ? appTheme.surfaceAlt : appTheme.accentOrange
            Accessible.role: Accessible.Button
            Accessible.name: appTheme.t("talk.video") + ": " + appTheme.t("camera." + status)
            Accessible.onPressAction: if (status !== "stopping") window.videoCallRequested()
            border.color: appTheme.border
            border.width: 1

            Text {
                anchors.centerIn: parent
                text: videoCallButton.status === "on" ? "📹✓" : videoCallButton.status === "off" ? "📹" : "…"
                color: appTheme.textPrimary
                font.pixelSize: appTheme.fontSize.lg
            }

            ToolTip.visible: videoCallMouseArea.containsMouse
            ToolTip.text: videoCallButton.Accessible.name

            MouseArea {
                id: videoCallMouseArea
                enabled: videoCallButton.status !== "stopping"
                anchors.fill: parent
                hoverEnabled: true
                onClicked: videoCallRequested()
            }
        }

        // بخش چت
        Column {
            anchors.top: pttButton.bottom
            anchors.topMargin: 20
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: appTheme.spacing.sm
            spacing: 10

            // نمایش پیام‌ها (readonly)
            Rectangle {
                id: rcvSpace
                width: parent.width
                height: parent.height - 70
                color: appTheme.surface
                border.color: appTheme.border
                border.width: 1
                radius: appTheme.radius.md

                ListView {
                    id: chatListView
                    anchors.fill: parent
                    anchors.margins: 8
                    clip: true
                    model: chatModel
                    spacing: appTheme.spacing.sm

                    delegate: Rectangle {
                        width: chatListView.width
                        radius: 8
                        color: appTheme.surface
                        border.color: appTheme.border
                        border.width: 1

                        height: contentColumn.implicitHeight + 16

                        Column {
                            id: contentColumn
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 4

                            Text {
                                id: messageFrom
                                width: parent.width
                                text: appTheme.t("chat.sender", [model.from === "me" ? appTheme.t("chat.me") : model.from])
                                textFormat: Text.RichText
                                wrapMode: Text.Wrap
                                font.pixelSize: appTheme.fontSize.sm
                                color: appTheme.textPrimary
                            }

                            Text {
                                id: messageText
                                width: parent.width
                                text: appTheme.t("chat.content", [model.message])
                                textFormat: Text.RichText
                                wrapMode: Text.Wrap
                                font.pixelSize: appTheme.fontSize.sm
                                color: appTheme.textPrimary
                            }
                        }
                    }
                }
            }

            // ورودی پیام + دکمه ارسال
            Row {
                width: parent.width
                spacing: 10

                Rectangle {
                    width: parent.width - 80
                    height: 60
                    color: appTheme.surface
                    border.color: appTheme.border
                    border.width: 1
                    radius: appTheme.radius.md

                    CTextField{
                        id: messageInput
                        theme: appTheme
                        anchors.fill: parent
                        anchors.margins: 8
                        placeholderText: appTheme.t("chat.placeholder")
                    }
                }

                CButton {
                    theme: appTheme
                    text: appTheme.t("chat.send")
                    width: 70
                    height: 60
                    backgroundColor: appTheme.surfaceAlt
                    onClicked: {
                        if (messageInput.text.trim().length > 0) {
                            sendMessage(messageInput.text)
                            messageInput.text = ""
                        }
                    }
                }
            }
        }
    }

    /* ========= FOOTER ========= */
    Rectangle {
        id: footer
        height: 72
        width: parent.width
        anchors.bottom: parent.bottom
        color: appTheme.surface
        border.color: appTheme.border
        border.width: 1

        RowLayout {
            anchors.fill: parent
            anchors.margins: appTheme.spacing.sm

            Text {
                text: appTheme.t("talk.always")
                Layout.fillWidth: true
                color: appTheme.textPrimary
            }

            Switch {
                checked: handsFree
                onCheckedChanged: {
                    handsFree = checked
                    pttPressed = false
                    handsFreeLatched = false
                    if(handsFree)
                    {
                        startSend()
                    }
                    else
                    {
                        stopSend()
                    }
                }
            }
        }
    }

    /* ========= SETTINGS DIALOG ========= */
    Dialog {
        id: settingsDialog
        modal: true

        // ✅ دقیقاً وسط صفحه
        anchors.centerIn: Overlay.overlay

        // ✅ اندازه منطقی دیالوگ
        width: 300
        height: Math.min(580, window.height - 24)
        onAboutToShow: { contentItem.resetCamera(); audioBackend.requestCameraList() }

        // ✅ background واقعی Dialog
        background: Rectangle {
            color: appTheme.surface
            radius: appTheme.radius.md
            border.color: appTheme.border
            border.width: 1
        }

        // ✅ content دقیقاً هم‌اندازه Dialog
        contentItem: SettingsPage {
            anchors.fill: parent
            theme: appTheme
            backend: audioBackend

            onCancelClicked: {
                settingsDialog.close()
            }
            onApplyClicked: function(myId, sendToId, inputDeviceIndex, outputDeviceIndex, outputBufferSize) {
                settingapplied(
                    myId,
                    sendToId,
                    inputDeviceIndex,
                    outputDeviceIndex,
                    outputBufferSize
                )
                settingsDialog.close()
            }
        }
    }

    Dialog {
        id: aboutDialog
        modal: true
        width: 350
        height: 500
        anchors.centerIn: Overlay.overlay

        background: Rectangle {
            color: appTheme.surface
            radius: appTheme.radius.md
            border.color: appTheme.border
            border.width: 1
        }

        AboutDialog {
            anchors.fill: parent
            theme: appTheme

            appName: appTheme.t("app.title")
            appVersion: Qt.application.version
            appBuildDate: "2026-04-01"
            appDescription: appTheme.t("about.description")

            companyName: "Verya-Co"
            companyWebsite: "https://verya-co.ir/"
            companyEmail: "ali.naseri@verya-co.ir"

            logoSource: "qrc:/WalkieTalkie.png"

            onCloseRequested: {
                aboutDialog.close()
            }
        }
    }

    Toast {
        id: reportToast
        themeManager: appTheme
    }

    Connections {
        target: audioBackend

        function onSetWindowsTittle(_Tittle) {
            title = _Tittle
        }

        function onNewVersionFound(_versionCode){
            reportToast.showMessage(false, "status.version", [_versionCode])
        }

        function onNewTextMessage(_msg,_frm){
            chatModel.insert(0,{message: _msg,from: _frm})
        }

        function onDebugMessage(_state,key,args){
            reportToast.showMessage(_state,key,args)
        }
    }

    Component.onCompleted: {
        settingapplied.connect(audioBackend.onSettingapplied)
        startSend.connect(audioBackend.onStartSend)
        stopSend.connect(audioBackend.onStopSend)
        sendMessage.connect(audioBackend.onSendMessage)
        qmlLoaded.connect(audioBackend.onQmlLoaded)


        qmlLoaded()
    }
}
