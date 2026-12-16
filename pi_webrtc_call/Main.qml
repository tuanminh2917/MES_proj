import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

import QtQuick.VirtualKeyboard

// ApplicationWindow {
//     id: window
//     width: 640
//     height: 480
//     minimumWidth: 200
//     minimumHeight: 250
//     visible: true
//     title: qsTr("Hello World")
//     property bool lightMode: Application.styleHints.colorScheme === Qt.Light
//     property color reallyDark: "#1f1f1f"
//     property color dark: "#262626"
//     property color reallyLight: "#e7e7e7"
//     property color light: "#e0e0e0"


//     InputPanel {
//         id: inputPanel
//         z: 99
//         y: window.height
//         width: window.width

//         states: State {
//             name: "visible"
//             when: inputPanel.active
//             PropertyChanges {
//                 inputPanel.y: window.height - inputPanel.height
//             }
//         }
//         transitions: Transition {
//             from: ""
//             to: "visible"
//             reversible: true
//             NumberAnimation {
//                 properties: "y"
//                 easing.type: Easing.InOutQuad
//             }
//         }
//     }
// }

// import QtQuick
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
                source: "image://remote/frame?" + frameCounter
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