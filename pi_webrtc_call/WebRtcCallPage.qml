// WebRTCCallPage.qml
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Item {
    id: root
    required property var controller
    property int localFrameId: 0

    function findDeviceIndex(list, value) {
        for (let i = 0; i < list.length; i++) {
            if (list[i].value === value)
                return i
        }
        return list.length > 0 ? 0 : -1
    }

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

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Label {
                    text: "Video vào"
                    color: "#c9d1d9"
                    font.pixelSize: 12
                }
                ComboBox {
                    id: videoInputCombo
                    Layout.fillWidth: true
                    model: root.controller.videoInputDevices
                    textRole: "label"
                    valueRole: "value"
                    currentIndex: root.findDeviceIndex(root.controller.videoInputDevices,
                                                       root.controller.selectedVideoDevice)
                    onActivated: root.controller.selectedVideoDevice = currentValue
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Label {
                    text: "Âm thanh vào (Mic)"
                    color: "#c9d1d9"
                    font.pixelSize: 12
                }
                ComboBox {
                    id: audioInputCombo
                    Layout.fillWidth: true
                    model: root.controller.audioInputDevices
                    textRole: "label"
                    valueRole: "value"
                    currentIndex: root.findDeviceIndex(root.controller.audioInputDevices,
                                                       root.controller.selectedAudioInput)
                    onActivated: root.controller.selectedAudioInput = currentValue
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Label {
                    text: "Âm thanh ra (Loa)"
                    color: "#c9d1d9"
                    font.pixelSize: 12
                }
                ComboBox {
                    id: audioOutputCombo
                    Layout.fillWidth: true
                    model: root.controller.audioOutputDevices
                    textRole: "label"
                    valueRole: "value"
                    currentIndex: root.findDeviceIndex(root.controller.audioOutputDevices,
                                                       root.controller.selectedAudioOutput)
                    onActivated: root.controller.selectedAudioOutput = currentValue
                }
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
            spacing: 12

            Button {
                id: startCallBtn
                text: "Bắt đầu gọi"
                enabled: root.controller.callRequestPending
                hoverEnabled: enabled
                opacity: enabled ? 1.0 : 0.45
                onClicked: {
                    console.log("[UI] before startCall, pending =", root.controller.callRequestPending)
                    root.controller.startCall()
                    console.log("[UI] after startCall, pending =", root.controller.callRequestPending)
                }
            }

            Button {
                text: "Refresh nguồn"
                onClicked: root.controller.refreshDevices()
            }

            Button {
                text: "Cập nhật cuộc gọi"
                onClicked: root.controller.applyDeviceChanges()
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