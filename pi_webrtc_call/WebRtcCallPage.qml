// WebRTCCallPage.qml
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Item {
    id: root
    required property var controller
    property int localFrameId: 0

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        Label {
            id: statusLabel
            text: "Trạng thái: Sẵn sàng"
            font.pixelSize: 18
            color: "#e6edf3"
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            TextField {
                id: wsUrlInput
                Layout.fillWidth: true
                text: "ws://" + serverIp + ":8080"
                placeholderText: "ws://<IP_SIGNALING>:8080"
                color: "#ffffff"
                background: Rectangle {
                    color: "#1f242c"
                    border.color: "#3b4350"
                    radius: 4
                }
            }

            Button {
                text: "Kết nối WS"
                onClicked: root.controller.connectSignaling(wsUrlInput.text)
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#141414"
            border.color: "#333333"
            radius: 6

            Image {
                id: remoteVideo
                anchors.fill: parent
                anchors.margins: 4
                fillMode: Image.PreserveAspectFit
                cache: false
                asynchronous: false
                source: ""
            }

            Rectangle {
                id: localPreviewBox
                width: 160
                height: 120
                radius: 6
                color: "#000000"
                border.color: "#3b4350"
                border.width: 2
                clip: true
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 12
                visible: root.localFrameId > 0

                Image {
                    anchors.fill: parent
                    fillMode: Image.PreserveAspectCrop
                    cache: false
                    asynchronous: false
                    source: root.localFrameId > 0
                            ? "image://localcam/frame?" + root.localFrameId
                            : ""
                }
            }
        }

        RowLayout {
            spacing: 16

            Button {
                text: "Bắt đầu gọi"
                enabled: root.controller.callRequestPending
                onClicked: root.controller.startCall(wsUrlInput.text)
            }

            Button {
                text: "Ngắt cuộc gọi"
                font.pixelSize: 16
                onClicked: root.controller.hangUp()
            }
        }
    }

    Connections {
        target: root.controller

        function onStatusChanged(msg) {
            statusLabel.text = "Trạng thái: " + msg
        }

        function onRemoteFrameUpdated() {
            if (!root.visible)
                return
            remoteVideo.source = "image://remoteprovider/latest?t=" + Date.now()
        }

        function onLocalFrameUpdated() {
            root.localFrameId++
        }
    }
}