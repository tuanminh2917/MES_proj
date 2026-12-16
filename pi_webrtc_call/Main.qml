import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

import QtQuick.VirtualKeyboard
import QtQuick.Controls

ApplicationWindow {
    width: 800
    height: 480
    visible: true
    title: "Raspberry Pi WebRTC Call"

    Column {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        Label {
            id: statusLabel
            text: "Trạng thái: Sẵn sàng"
            font.pixelSize: 20
        }

        Row {
            spacing: 10
            width: parent.width

            TextField {
                id: wsUrlInput
                width: parent.width - 140
                text: "ws://192.168.1.62:8080"
                placeholderText: "ws://<IP_SIGNALING>:8080"
            }

            Button {
                text: "Kết nối WS"
                onClicked: callController.connectSignaling(wsUrlInput.text)
            }
        }

        Rectangle {
            width: parent.width
            height: 720
            color: "#141414"
            border.color: "#333333"
            radius: 6

            Image {
                id: remoteVideo
                property int frameCounter: 0

                anchors.fill: parent
                anchors.margins: 4
                fillMode: Image.PreserveAspectFit
                cache: false
                asynchronous: false
                source: frameCounter > 0 ? ("image://remoteprovider/frame?" + frameCounter) : ""
            }
        }

        Row {
            spacing: 16

            Button {
                text: "Bắt đầu gọi"
                font.pixelSize: 18
                onClicked: callController.startCall()
            }

            Button {
                text: "Ngắt cuộc gọi"
                font.pixelSize: 18
                onClicked: callController.hangUp()
            }
        }
    }

    Connections {
        target: callController

        function onStatusChanged(msg) {
            statusLabel.text = "Trạng thái: " + msg
        }

        function onRemoteFrameUpdated() {
            remoteVideo.frameCounter++
            remoteVideo.source = ""
            remoteVideo.source = "image://remoteprovider/latest?t=" + Date.now()
        }
    }
}