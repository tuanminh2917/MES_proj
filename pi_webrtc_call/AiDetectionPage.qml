import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Item {
    id: root
    required property var controller
    property bool cameraVisible: false

    // Mảng kết quả từ C++: [{ x, y, w, h, label, score }] (tọa độ chuẩn hóa 0..1)
    property var detections: []
    property string lastSummary: "Chưa có kết quả"
    property real currentFps: 0.0

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                id: statusLabel
                Layout.fillWidth: true
                text: "Trạng thái: Sẵn sàng"
                font.pixelSize: 18
                color: "#e6edf3"
            }

            Label {
                text: root.currentFps > 0 ? ("FPS: " + root.currentFps.toFixed(1)) : "FPS: --"
                font.pixelSize: 14
                font.bold: true
                color: "#58a6ff"
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            TextField {
                id: modelPathInput
                Layout.fillWidth: true
                text: "/opt/models/ssd_mobilenet_v2_coco_quant_postprocess.tflite"
                placeholderText: "Đường dẫn tới file .tflite trên Pi"
                color: "#ffffff"
                background: Rectangle {
                    color: "#1f242c"
                    border.color: "#3b4350"
                    radius: 4
                }
            }

            Button {
                text: "Bắt đầu AI"
                font.pixelSize: 14
                onClicked: root.controller.startDetection(modelPathInput.text)
            }

            Button {
                text: "Dừng AI"
                font.pixelSize: 14
                onClicked: root.controller.stopDetection()
            }
        }

        // Hàng chọn chế độ hiển thị camera
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                text: "Chế độ hiển thị:"
                font.pixelSize: 14
                color: "#8b949e"
            }

            Button {
                text: "Tiết kiệm (tắt sau 3s)"
                font.pixelSize: 13
                onClicked: root.controller.setContinuousMode(false)
                background: Rectangle {
                    radius: 4
                    color: !root.controller.continuousMode ? "#238636" : "#1f242c"
                    border.color: !root.controller.continuousMode ? "#2ea043" : "#3b4350"
                }
                contentItem: Label {
                    text: parent.text
                    color: "#ffffff"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Button {
                text: "Liên tục (luôn bật)"
                font.pixelSize: 13
                onClicked: root.controller.setContinuousMode(true)
                background: Rectangle {
                    radius: 4
                    color: root.controller.continuousMode ? "#238636" : "#1f242c"
                    border.color: root.controller.continuousMode ? "#2ea043" : "#3b4350"
                }
                contentItem: Label {
                    text: parent.text
                    color: "#ffffff"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Item { Layout.fillWidth: true }
        }

        // Hàng chọn thiết bị đầu vào (Camera) và đầu ra (Loa cảnh báo)
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: "Camera:"
                        font.pixelSize: 13
                        color: "#8b949e"
                    }

                    ComboBox {
                        id: aiVideoCombo
                        Layout.fillWidth: true
                        textRole: "label"
                        valueRole: "value"
                        model: root.controller.videoDevices
                        onActivated: root.controller.setSelectedVideoDevice(currentValue)
                    }

                    Label {
                        text: "Loa:"
                        font.pixelSize: 13
                        color: "#8b949e"
                    }

                    ComboBox {
                        id: aiSpeakerCombo
                        Layout.fillWidth: true
                        textRole: "label"
                        valueRole: "value"
                        model: root.controller.audioOutputDevices
                        onActivated: root.controller.setSelectedAudioOutput(currentValue)
                    }

                    Button {
                        text: "Làm mới"
                        font.pixelSize: 13
                        onClicked: root.controller.refreshDevices()
                    }
                }

        // Khung hiển thị camera + lớp phủ bounding box
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#141414"
            border.color: "#333333"
            radius: 6
            clip: true

            Image {
                id: cameraView
                anchors.fill: parent
                anchors.margins: 4
                fillMode: Image.PreserveAspectFit
                cache: false
                asynchronous: false
                source: ""
                visible: root.cameraVisible

                // Vẽ các hộp nhận diện đè đúng lên vùng ảnh thực tế (paintedWidth/paintedHeight)
                Item {
                    id: overlayArea
                    width: cameraView.paintedWidth
                    height: cameraView.paintedHeight
                    anchors.centerIn: parent

                    Repeater {
                        model: root.detections

                        Rectangle {
                            required property var modelData
                            x: modelData.x * overlayArea.width
                            y: modelData.y * overlayArea.height
                            width: modelData.w * overlayArea.width
                            height: modelData.h * overlayArea.height
                            color: "transparent"
                            border.color: "#3fb950"
                            border.width: 2

                            Rectangle {
                                anchors.left: parent.left
                                anchors.bottom: parent.top
                                color: "#3fb950"
                                radius: 2
                                width: labelText.implicitWidth + 8
                                height: labelText.implicitHeight + 4

                                Label {
                                    id: labelText
                                    anchors.centerIn: parent
                                    text: modelData.label + " " + Math.round(modelData.score * 100) + "%"
                                    font.pixelSize: 12
                                    font.bold: true
                                    color: "#0d1117"
                                }
                            }
                        }
                    }
                }
            }
        }

        // Thanh hiển thị tóm tắt kết quả suy luận
        // Rectangle {
        //     Layout.fillWidth: true
        //     height: 44
        //     color: "#161b22"
        //     border.color: "#30363d"
        //     radius: 6

        //     Label {
        //         anchors.verticalCenter: parent.verticalCenter
        //         anchors.left: parent.left
        //         anchors.leftMargin: 12
        //         text: "Kết quả mô hình: " + root.lastSummary
        //         font.pixelSize: 15
        //         color: "#e6edf3"
        //     }
        // }

        // Thanh hiển thị tóm tắt kết quả suy luận + nút gửi Email
                Rectangle {
                    Layout.fillWidth: true
                    height: 44
                    color: "#161b22"
                    border.color: "#30363d"
                    radius: 6

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 8
                        spacing: 12

                        Label {
                            Layout.fillWidth: true
                            text: "Kết quả mô hình: " + root.lastSummary
                            font.pixelSize: 15
                            color: "#e6edf3"
                            elide: Text.ElideRight
                        }

                        Button {
                            text: "Gửi Email cảnh báo"
                            font.pixelSize: 14
                            onClicked: {
                                console.log("[QML] Đã bấm nút Gửi Email cảnh báo")
                                root.controller.playAlertSound("/opt/sounds/alert.wav")
                                root.controller.sendEmailAlert(
                                    "Cảnh báo chuông cửa: " + root.lastSummary + "\n" +
                                    "Vui lòng truy cập: http://" + serverIp + ":8000/test_peer.html để kích hoạt cuộc gọi")
                            }
                        }
                    }
                }
    }

    Connections {
        target: root.controller

        function onStatusChanged(msg) {
            statusLabel.text = "Trạng thái: " + msg
        }

        function onFrameUpdated() {
            if (!root.visible)
                return
            cameraView.source = "image://aiprovider/latest?t=" + Date.now()
        }

        function onResultsUpdated(detectionsList, summaryText, fps) {
            root.detections = detectionsList
            root.lastSummary = summaryText
            root.currentFps = fps
        }

        function onCameraDisplayChanged(isVisible) {
            root.cameraVisible = isVisible
            if (!isVisible) {
                cameraView.source = ""
                root.detections = []
            }
        }
    }

    Component.onCompleted: {
            root.controller.refreshDevices()
            aiVideoCombo.currentIndex = aiVideoCombo.indexOfValue(root.controller.selectedVideoDevice)
            aiSpeakerCombo.currentIndex = aiSpeakerCombo.indexOfValue(root.controller.selectedAudioOutput)
        }
}