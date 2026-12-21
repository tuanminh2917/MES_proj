// Main.qml
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.VirtualKeyboard

ApplicationWindow {
    id: win
    width: 1024
    height: 600
    visible: true
    title: "Pi Embedded Hub"
    color: "#0d1117"

    property string currentRoute: "call"

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Thanh điều hướng kiểu trang web
        Rectangle {
            Layout.preferredWidth: 210
            Layout.fillHeight: true
            color: "#161b22"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                Label {
                    text: "CHỨC NĂNG"
                    font.pixelSize: 12
                    font.bold: true
                    color: "#8b949e"
                }

                Button {
                    text: "Cuộc gọi WebRTC"
                    checkable: true
                    checked: win.currentRoute === "call"
                    Layout.fillWidth: true
                    onClicked: win.currentRoute = "call"
                }

                Button {
                    text: "Nhận diện AI"
                    checkable: true
                    checked: win.currentRoute === "ai"
                    Layout.fillWidth: true
                    onClicked: win.currentRoute = "ai"
                }

                Button {
                    text: "Phụ lục /opt"
                    checkable: true
                    checked: win.currentRoute === "opt"
                    Layout.fillWidth: true
                    onClicked: win.currentRoute = "opt"
                }

                // Button {
                //     text: "Giám sát hệ thống"
                //     checkable: true
                //     checked: win.currentRoute === "monitor"
                //     Layout.fillWidth: true
                //     onClicked: win.currentRoute = "monitor"
                // }

                // Button {
                //     text: "Cài đặt & Mạng"
                //     checkable: true
                //     checked: win.currentRoute === "settings"
                //     Layout.fillWidth: true
                //     onClicked: win.currentRoute = "settings"
                // }

                Item { Layout.fillHeight: true }
            }
        }

        // Vùng nội dung chính
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Giữ trang gọi sống để không ngắt GStreamer/WebRTC khi chuyển tab
            WebRtcCallPage {
                id: callPage
                anchors.fill: parent
                visible: win.currentRoute === "call"
                controller: callController   // Vế phải bây giờ trỏ đúng vào biến từ main.cpp
            }

            Loader {
                anchors.fill: parent
                active: win.currentRoute === "ai"
                sourceComponent: AiDetectionPage {
                    controller: aiController
                }
            }

            Loader {
                id: optLoader
                anchors.fill: parent
                active: win.currentRoute === "opt"
                source: "OptBrowserPage.qml"
                onStatusChanged: {
                    if (status === Loader.Error) {
                        console.log("LỖI LOAD OptBrowserPage:", optLoader.sourceComponent)
                    }
                }
            }

            Loader {
                anchors.fill: parent
                active: win.currentRoute === "monitor"
                source: "SystemMonitorPage.qml"
            }

            Loader {
                anchors.fill: parent
                active: win.currentRoute === "settings"
                source: "SettingsPage.qml"
            }
        }
    }

    Connections {
        target: callController
        function onIncomingCallPopupRequested() {
            callRequestDialog.open()
        }
    }

    Dialog {
        id: callRequestDialog
        title: "Yêu cầu cuộc gọi"
        modal: true
        anchors.centerIn: parent
        Label {
            text: "Có người đang yêu cầu kết nối cuộc gọi WebRTC."
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            // Chuyển sang tab Gọi (nếu cần) — nút Bắt đầu gọi đã được enable
        }
        onRejected: {
            callController.clearCallRequest()
        }
    }

    // VirtualKeyboard neo gọn dưới đáy khi cần
    InputPanel {
        id: inputPanel
        z: 99
        x: 0
        width: win.width
        y: active ? win.height - height : win.height
        visible: active
    }
}