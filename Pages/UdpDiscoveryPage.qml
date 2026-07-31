import QtQuick
import QtQuick.Layouts
import "../Components"

Item {
    id: root

    property int selectedDeviceIndex: -1
    property var selectedDevice: selectedDeviceIndex >= 0
                                 && selectedDeviceIndex < UdpManager.devices.length
                                 ? UdpManager.devices[selectedDeviceIndex]
                                 : ({})

    signal openTcpRequested(string host, int port)
    signal openModbusRequested(string host, int port, int unitId)

    function appendLog(direction, message) {
        logModel.append({
            "timeText": Qt.formatTime(new Date(), "HH:mm:ss.zzz"),
            "directionText": direction,
            "messageText": message
        })

        if (logModel.count > 400)
            logModel.remove(0, logModel.count - 400)

        logView.positionViewAtEnd()
    }

    function deviceValue(key, fallbackValue) {
        if (!selectedDevice || selectedDevice[key] === undefined)
            return fallbackValue
        return selectedDevice[key]
    }

    Connections {
        target: UdpManager

        function onLogMessage(direction, message) {
            root.appendLog(direction, message)
        }

        function onDevicesChanged() {
            if (UdpManager.devices.length === 0) {
                root.selectedDeviceIndex = -1
            } else if (root.selectedDeviceIndex < 0
                       || root.selectedDeviceIndex >= UdpManager.devices.length) {
                root.selectedDeviceIndex = 0
            }
        }
    }

    ListModel {
        id: logModel
    }

    Rectangle {
        anchors.fill: parent
        color: "#07111f"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 14

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: discoveryHeader.implicitHeight + 32
            radius: 16
            color: "#0f1c2e"
            border.width: 1
            border.color: "#23344d"

            RowLayout {
                id: discoveryHeader
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12

                ColumnLayout {
                    spacing: 3

                    Text {
                        text: "UDP 设备发现"
                        color: "#f8fafc"
                        font.pixelSize: 18
                        font.weight: Font.Bold
                    }

                    Text {
                        text: "广播发现、RTT 测速与传感器快照"
                        color: "#94a3b8"
                        font.pixelSize: 13
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Text {
                    text: UdpManager.bound
                          ? "本地监听 " + UdpManager.localPort
                          : "尚未绑定 UDP"
                    color: UdpManager.bound ? "#93c5fd" : "#64748b"
                    font.pixelSize: 13
                }

                PrimaryButton {
                    text: UdpManager.discovering ? "停止扫描" : "扫描局域网"
                    normalColor: UdpManager.discovering ? "#b45309" : "#2563eb"
                    pressedColor: UdpManager.discovering ? "#92400e" : "#1d4ed8"
                    onClicked: {
                        if (UdpManager.discovering)
                            UdpManager.stopDiscovery()
                        else
                            UdpManager.startDiscovery(3000)
                    }
                }

                PrimaryButton {
                    text: "清空结果"
                    normalColor: "#334155"
                    pressedColor: "#293548"
                    enabled: UdpManager.discoveredDeviceCount > 0
                    onClicked: UdpManager.clearDevices()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 14

            MetricCard {
                Layout.fillWidth: true
                title: "发现设备"
                valueText: String(UdpManager.discoveredDeviceCount)
                unitText: "台"
                captionText: UdpManager.stateText
                accentColor: "#60a5fa"
                available: UdpManager.discoveredDeviceCount > 0
            }

            MetricCard {
                Layout.fillWidth: true
                title: "接收数据报"
                valueText: String(UdpManager.datagramCount)
                unitText: "包"
                captionText: UdpManager.lastSender.length > 0
                             ? "最近来源 " + UdpManager.lastSender
                             : "等待 UDP 数据"
                accentColor: "#a78bfa"
                available: UdpManager.datagramCount > 0
            }

            MetricCard {
                Layout.fillWidth: true
                title: "UDP 往返"
                valueText: UdpManager.lastRoundTripMs >= 0
                           ? String(UdpManager.lastRoundTripMs)
                           : "--"
                unitText: "ms"
                captionText: UdpManager.lastRoundTripMs >= 0
                             ? "单次请求响应耗时"
                             : "选择设备后测速"
                accentColor: "#34d399"
                available: UdpManager.lastRoundTripMs >= 0
            }

            MetricCard {
                Layout.fillWidth: true
                title: "UDP 温湿度快照"
                valueText: UdpManager.sensorValid
                           ? UdpManager.temperature.toFixed(1) + " / "
                             + UdpManager.humidity.toFixed(1)
                           : "--"
                unitText: UdpManager.sensorValid ? "°C / %RH" : ""
                captionText: UdpManager.sensorValid
                             ? "更新时间 " + UdpManager.sensorUpdatedAt
                             : "UDP 只请求单次快照"
                accentColor: "#fb923c"
                available: UdpManager.sensorValid
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 620
                radius: 16
                color: "#0f1c2e"
                border.width: 1
                border.color: "#23344d"
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true

                        Text {
                            text: "局域网设备列表"
                            color: "#f8fafc"
                            font.pixelSize: 17
                            font.weight: Font.Bold
                        }

                        Item {
                            Layout.fillWidth: true
                        }

                        Text {
                            text: "广播端口 5001"
                            color: "#64748b"
                            font.pixelSize: 12
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        Text {
                            anchors.centerIn: parent
                            visible: UdpManager.discoveredDeviceCount === 0
                            text: UdpManager.discovering
                                  ? "正在向局域网广播查询……"
                                  : "点击“扫描局域网”自动寻找 ESP32"
                            color: "#64748b"
                            font.pixelSize: 14
                        }

                        ListView {
                            id: deviceList
                            anchors.fill: parent
                            visible: UdpManager.discoveredDeviceCount > 0
                            spacing: 10
                            clip: true
                            model: UdpManager.devices

                            delegate: Rectangle {
                                id: deviceCard

                                required property var modelData
                                required property int index

                                width: deviceList.width
                                height: 224
                                radius: 13
                                color: root.selectedDeviceIndex === index
                                       ? "#152b46"
                                       : "#101f32"
                                border.width: 1
                                border.color: root.selectedDeviceIndex === index
                                              ? "#3b82f6"
                                              : "#263a55"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 12

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        spacing: 5

                                        Text {
                                            text: modelData.name
                                            color: "#f8fafc"
                                            font.pixelSize: 17
                                            font.weight: Font.Bold
                                        }

                                        Text {
                                            text: modelData.ip + ":" + modelData.tcpPort
                                            color: "#93c5fd"
                                            font.pixelSize: 14
                                        }

                                        Text {
                                            text: "固件 " + modelData.version
                                                  + "  ·  RSSI " + modelData.rssi + " dBm"
                                            color: "#94a3b8"
                                            font.pixelSize: 12
                                        }

                                        Text {
                                            text: "运行 " + modelData.uptimeText
                                                  + "  ·  响应 " + modelData.responseMs + " ms"
                                            color: "#64748b"
                                            font.pixelSize: 12
                                        }

                                        Text {
                                            text: "设备 ID  " + modelData.id
                                            color: "#64748b"
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.preferredWidth: 150
                                        spacing: 7

                                        PrimaryButton {
                                            Layout.fillWidth: true
                                            text: "UDP 测速"
                                            normalColor: "#0f766e"
                                            pressedColor: "#115e59"
                                            onClicked: {
                                                root.selectedDeviceIndex = deviceCard.index
                                                UdpManager.sendPing(modelData.ip,
                                                                       modelData.udpPort)
                                            }
                                        }

                                        PrimaryButton {
                                            Layout.fillWidth: true
                                            text: "读取快照"
                                            normalColor: "#b45309"
                                            pressedColor: "#92400e"
                                            onClicked: {
                                                root.selectedDeviceIndex = deviceCard.index
                                                UdpManager.requestSensorSnapshot(modelData.ip,
                                                                                  modelData.udpPort)
                                            }
                                        }

                                        PrimaryButton {
                                            Layout.fillWidth: true
                                            text: "TCP 连接"
                                            normalColor: "#2563eb"
                                            pressedColor: "#1d4ed8"
                                            onClicked: {
                                                root.selectedDeviceIndex = deviceCard.index
                                                root.openTcpRequested(modelData.ip,
                                                                      modelData.tcpPort)
                                            }
                                        }

                                        PrimaryButton {
                                            Layout.fillWidth: true
                                            text: "Modbus 502"
                                            normalColor: "#0f766e"
                                            pressedColor: "#115e59"
                                            onClicked: {
                                                root.selectedDeviceIndex = deviceCard.index
                                                root.openModbusRequested(modelData.ip,
                                                                         modelData.modbusPort,
                                                                         modelData.modbusUnit)
                                            }
                                        }
                                    }
                                }

                                MouseArea {
                                    anchors.left: parent.left
                                    anchors.top: parent.top
                                    anchors.bottom: parent.bottom
                                    anchors.right: parent.right
                                    anchors.rightMargin: 176
                                    hoverEnabled: false
                                    onClicked: root.selectedDeviceIndex = deviceCard.index
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 620
                radius: 16
                color: "#0f1c2e"
                border.width: 1
                border.color: "#23344d"
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    Text {
                        text: "设备详情与数据报日志"
                        color: "#f8fafc"
                        font.pixelSize: 17
                        font.weight: Font.Bold
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: detailGrid.implicitHeight + 24
                        radius: 12
                        color: "#101f32"
                        border.width: 1
                        border.color: "#263a55"

                        GridLayout {
                            id: detailGrid
                            anchors.fill: parent
                            anchors.margins: 12
                            columns: 4
                            rowSpacing: 8
                            columnSpacing: 12

                            Text { text: "设备"; color: "#64748b"; font.pixelSize: 12 }
                            Text {
                                Layout.fillWidth: true
                                text: root.deviceValue("name", "--")
                                color: "#e2e8f0"
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                            Text { text: "最后发现"; color: "#64748b"; font.pixelSize: 12 }
                            Text {
                                Layout.fillWidth: true
                                text: root.deviceValue("lastSeen", "--")
                                color: "#e2e8f0"
                                font.pixelSize: 12
                            }

                            Text { text: "TCP"; color: "#64748b"; font.pixelSize: 12 }
                            Text {
                                Layout.fillWidth: true
                                text: root.deviceValue("ip", "--") + ":"
                                      + root.deviceValue("tcpPort", "--")
                                color: "#93c5fd"
                                font.pixelSize: 12
                            }
                            Text { text: "Modbus"; color: "#64748b"; font.pixelSize: 12 }
                            Text {
                                Layout.fillWidth: true
                                text: root.deviceValue("ip", "--") + ":"
                                      + root.deviceValue("modbusPort", "--")
                                      + " · Unit " + root.deviceValue("modbusUnit", "--")
                                color: "#6ee7b7"
                                font.pixelSize: 12
                            }
                            Text { text: "UDP"; color: "#64748b"; font.pixelSize: 12 }
                            Text {
                                Layout.fillWidth: true
                                text: root.deviceValue("ip", "--") + ":"
                                      + root.deviceValue("udpPort", "--")
                                color: "#c4b5fd"
                                font.pixelSize: 12
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: udpTip.implicitHeight + 24
                        radius: 12
                        color: "#172338"
                        border.width: 1
                        border.color: "#31435e"

                        Text {
                            id: udpTip
                            anchors.fill: parent
                            anchors.margins: 12
                            text: "支持 UDP 发现、TCP 维护和 Modbus TCP 采集控制。"
                            color: "#cbd5e1"
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 12
                        color: "#081526"
                        border.width: 1
                        border.color: "#1f324c"
                        clip: true

                        ListView {
                            id: logView
                            anchors.fill: parent
                            anchors.margins: 8
                            model: logModel
                            spacing: 2
                            clip: true

                            delegate: Rectangle {
                                required property string timeText
                                required property string directionText
                                required property string messageText

                                width: logView.width
                                height: Math.max(30, logText.implicitHeight + 10)
                                radius: 5
                                color: directionText === "ERROR"
                                       ? "#351522"
                                       : directionText === "TX"
                                         ? "#0d2445"
                                         : directionText === "RX"
                                           ? "#102b25"
                                           : "#101d30"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    spacing: 8

                                    Text {
                                        text: timeText
                                        color: "#64748b"
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                    }

                                    Text {
                                        text: directionText
                                        color: directionText === "ERROR"
                                               ? "#fda4af"
                                               : directionText === "TX"
                                                 ? "#93c5fd"
                                                 : directionText === "RX"
                                                   ? "#86efac"
                                                   : "#cbd5e1"
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                        font.weight: Font.Bold
                                    }

                                    Text {
                                        id: logText
                                        Layout.fillWidth: true
                                        text: messageText
                                        color: "#dbeafe"
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                        wrapMode: Text.WrapAnywhere
                                    }
                                }
                            }
                        }

                        Rectangle {
                            anchors.right: parent.right
                            anchors.rightMargin: 3
                            y: logView.contentHeight > logView.height
                               ? 3 + (parent.height - height - 6)
                                 * logView.contentY
                                 / Math.max(1, logView.contentHeight - logView.height)
                               : 3
                            width: 4
                            height: logView.contentHeight > logView.height
                                    ? Math.max(28,
                                               (parent.height - 6)
                                               * logView.height
                                               / logView.contentHeight)
                                    : 0
                            radius: 2
                            color: "#475569"
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            visible: UdpManager.lastError.length > 0
            implicitHeight: errorText.implicitHeight + 20
            radius: 10
            color: "#351522"
            border.width: 1
            border.color: "#be123c"

            Text {
                id: errorText
                anchors.fill: parent
                anchors.margins: 10
                text: UdpManager.lastError
                color: "#fda4af"
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }
        }
    }
}
