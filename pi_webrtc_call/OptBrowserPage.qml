import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property string currentPath: "/opt"
    property bool recursiveMode: false
    property var items: []

    function reload() {
        items = recursiveMode
                ? optBrowser.listRecursive("/opt")
                : optBrowser.listDir(currentPath)
    }

    function goUp() {
        if (currentPath === "/opt") return
        var idx = currentPath.lastIndexOf("/")
        if (idx <= 0) {
            currentPath = "/opt"
        } else {
            var parent = currentPath.substring(0, idx)
            currentPath = parent.startsWith("/opt") ? parent : "/opt"
        }
        reload()
    }

    function formatSize(bytes) {
        if (bytes < 1024) return bytes + " B"
        if (bytes < 1024 * 1024) return (bytes / 1024).toFixed(1) + " KB"
        return (bytes / (1024 * 1024)).toFixed(2) + " MB"
    }

    Component.onCompleted: reload()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Button {
                text: "← Lên"
                enabled: !root.recursiveMode && root.currentPath !== "/opt"
                onClicked: root.goUp()
            }

            Button {
                text: "Về /opt"
                onClicked: {
                    root.recursiveMode = false
                    root.currentPath = "/opt"
                    root.reload()
                }
            }

            Button {
                text: root.recursiveMode ? "Chế độ: Tất cả" : "Chế độ: Từng cấp"
                checkable: true
                checked: root.recursiveMode
                onClicked: {
                    root.recursiveMode = checked
                    root.reload()
                }
            }

            Button {
                text: "Làm mới"
                onClicked: root.reload()
            }

            Label {
                Layout.fillWidth: true
                text: root.recursiveMode ? "/opt (toàn bộ)" : root.currentPath
                color: "#ffffff"
                font.pixelSize: 15
                font.bold: true
                elide: Text.ElideMiddle
            }

            Label {
                text: root.items.length + " mục"
                color: "#9aa4b2"
                font.pixelSize: 13
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#1f242c"
            border.color: "#3b4350"
            radius: 6
            clip: true

            ListView {
                id: listView
                anchors.fill: parent
                anchors.margins: 4
                model: root.items
                spacing: 4
                ScrollBar.vertical: ScrollBar {}

                delegate: Rectangle {
                    width: listView.width
                    height: 40
                    radius: 4
                    color: mouseArea.containsMouse ? "#2b323d" : "transparent"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 10

                        Label {
                            text: modelData.isDir ? "[DIR]" : "[FILE]"
                            color: modelData.isDir ? "#4ea1ff" : "#9aa4b2"
                            font.pixelSize: 12
                            font.bold: true
                            Layout.preferredWidth: 48
                        }

                        Label {
                            text: modelData.name
                            color: "#ffffff"
                            font.pixelSize: 14
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }

                        Label {
                            text: modelData.isDir ? "" : root.formatSize(modelData.size)
                            color: "#9aa4b2"
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: 90
                        }
                    }

                    MouseArea {
                        id: mouseArea
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: {
                            if (modelData.isDir && !root.recursiveMode) {
                                root.currentPath = modelData.path
                                root.reload()
                            }
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                visible: root.items.length === 0
                text: "Thư mục trống"
                color: "#9aa4b2"
                font.pixelSize: 14
            }
        }
    }
}