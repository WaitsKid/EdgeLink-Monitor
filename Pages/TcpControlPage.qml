import QtQuick
import QtQuick.Layouts
import "../Components"

Item {
    id: root

    property int controlPageIndex: 0

    function appendLog(direction, message) {
        logModel.append({
            "timeText": Qt.formatTime(new Date(), "HH:mm:ss.zzz"),
            "directionText": direction,
            "messageText": message
        })

        if (logModel.count > 500)
            logModel.remove(0, logModel.count - 500)

        logView.positionViewAtEnd()
    }

    Connections {
        target: TcpManager

        function onLogMessage(direction, message) {
            root.appendLog(direction, message)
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
            implicitHeight: connectionLayout.implicitHeight + 32
            radius: 16
            color: "#0f1c2e"
            border.width: 1
            border.color: "#23344d"

            RowLayout {
                id: connectionLayout
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12

                Text {
                    text: "设备 IP"
                    color: "#cbd5e1"
                    font.pixelSize: 14
                }

                CustomTextField {
                    id: hostField
                    Layout.preferredWidth: 190
                    text: SerialManager.wifiIp
                    placeholderText: "例如 192.168.1.20"
                    maximumLength: 64
                    enabled: !TcpManager.connected && !TcpManager.connecting
                }

                Text {
                    text: "端口"
                    color: "#cbd5e1"
                    font.pixelSize: 14
                }

                CustomTextField {
                    id: portField
                    Layout.preferredWidth: 100
                    text: String(SerialManager.tcpPort > 0 ? SerialManager.tcpPort : 5000)
                    placeholderText: "5000"
                    maximumLength: 5
                    enabled: !TcpManager.connected && !TcpManager.connecting
                    onAccepted: connectButton.clicked()
                }

                PrimaryButton {
                    id: connectButton
                    text: TcpManager.connected
                          ? "断开 TCP"
                          : TcpManager.connecting
                            ? "连接中……"
                            : "连接 TCP"
                    normalColor: TcpManager.connected ? "#be123c" : "#2563eb"
                    pressedColor: TcpManager.connected ? "#9f1239" : "#1d4ed8"
                    enabled: TcpManager.connected
                             || (!TcpManager.connecting
                                 && hostField.text.trim().length > 0
                                 && portField.text.trim().length > 0)
                    onClicked: {
                        if (TcpManager.connected) {
                            TcpManager.disconnectFromDevice()
                        } else {
                            TcpManager.connectToDevice(hostField.text,
                                                       Number(portField.text))
                        }
                    }
                }

                PrimaryButton {
                    text: "PING 测速"
                    normalColor: "#334155"
                    pressedColor: "#293548"
                    enabled: TcpManager.connected
                    onClicked: TcpManager.requestPing()
                }

                Item {
                    Layout.fillWidth: true
                }

                Text {
                    text: TcpManager.connected
                          ? TcpManager.host + ":" + TcpManager.port
                          : TcpManager.connecting
                            ? "正在建立长连接"
                            : "等待 TCP 连接"
                    color: TcpManager.connected ? "#86efac" : "#64748b"
                    font.pixelSize: 13
                }

                StatusBadge {
                    online: TcpManager.connected
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 14

            MetricCard {
                Layout.fillWidth: true
                title: "TCP 温度"
                valueText: TcpManager.sensorValid
                           ? TcpManager.temperature.toFixed(1)
                           : "--"
                unitText: "°C"
                captionText: TcpManager.sensorValid
                             ? "更新时间 " + TcpManager.sensorUpdatedAt
                             : "等待网络数据"
                accentColor: "#fb923c"
                available: TcpManager.sensorValid
            }

            MetricCard {
                Layout.fillWidth: true
                title: "TCP 湿度"
                valueText: TcpManager.sensorValid
                           ? TcpManager.humidity.toFixed(1)
                           : "--"
                unitText: "%RH"
                captionText: TcpManager.sensorValid
                             ? "更新时间 " + TcpManager.sensorUpdatedAt
                             : "等待网络数据"
                accentColor: "#38bdf8"
                available: TcpManager.sensorValid
            }

            MetricCard {
                Layout.fillWidth: true
                title: "继电器输出"
                valueText: TcpManager.relayCommandPending
                           ? "确认中"
                           : TcpManager.relayKnown
                             ? TcpManager.relayOn ? "已开启" : "已关闭"
                             : "未知"
                captionText: TcpManager.relayKnown
                             ? "TCP 确认 · " + TcpManager.relayUpdatedAt
                             : "等待设备状态"
                accentColor: TcpManager.relayOn ? "#f59e0b" : "#94a3b8"
                available: TcpManager.relayKnown
            }

            MetricCard {
                Layout.fillWidth: true
                title: "链路健康"
                valueText: TcpManager.connected
                           ? TcpManager.heartbeatHealthy ? "正常" : "等待心跳"
                           : "离线"
                captionText: TcpManager.roundTripMs >= 0
                             ? "PING 往返 " + TcpManager.roundTripMs + " ms"
                             : TcpManager.lastHeartbeatAt.length > 0
                               ? "心跳 " + TcpManager.lastHeartbeatAt
                               : "8 秒心跳超时保护"
                accentColor: TcpManager.heartbeatHealthy ? "#34d399" : "#94a3b8"
                available: TcpManager.connected
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 18

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 620
                radius: 16
                color: "#0f1c2e"
                border.width: 1
                border.color: "#23344d"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true

                        Text {
                            text: "TCP 通信日志"
                            color: "#f8fafc"
                            font.pixelSize: 18
                            font.weight: Font.DemiBold
                        }

                        Item {
                            Layout.fillWidth: true
                        }

                        PrimaryButton {
                            implicitWidth: 72
                            implicitHeight: 34
                            text: "清空"
                            normalColor: "#26374d"
                            pressedColor: "#1d2c3e"
                            onClicked: logModel.clear()
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ListView {
                            id: logView
                            anchors.fill: parent
                            anchors.rightMargin: 10
                            clip: true
                            spacing: 6
                            model: logModel
                            boundsBehavior: Flickable.StopAtBounds

                            delegate: Rectangle {
                                required property string timeText
                                required property string directionText
                                required property string messageText

                                width: logView.width
                                height: logRow.implicitHeight + 14
                                radius: 8
                                color: directionText === "ERROR" ? "#3b1d2a" : "#101f33"

                                RowLayout {
                                    id: logRow
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 12

                                    Text {
                                        text: timeText
                                        color: "#64748b"
                                        font.family: "Consolas"
                                        font.pixelSize: 12
                                    }

                                    Text {
                                        text: directionText
                                        color: directionText === "TX"
                                               ? "#93c5fd"
                                               : directionText === "RX"
                                                 ? "#86efac"
                                                 : directionText === "ERROR"
                                                   ? "#fda4af"
                                                   : "#cbd5e1"
                                        font.family: "Consolas"
                                        font.pixelSize: 12
                                        font.weight: Font.Bold
                                        Layout.preferredWidth: 58
                                    }

                                    Text {
                                        text: messageText
                                        color: "#e2e8f0"
                                        font.family: "Consolas"
                                        font.pixelSize: 13
                                        wrapMode: Text.WrapAnywhere
                                        Layout.fillWidth: true
                                    }
                                }
                            }
                        }

                        Rectangle {
                            width: 4
                            radius: 2
                            color: "#4b6483"
                            visible: logView.contentHeight > logView.height
                            height: Math.max(28,
                                             logView.height * logView.visibleArea.heightRatio)
                            anchors.right: parent.right
                            y: (parent.height - height) * logView.visibleArea.yPosition
                        }
                    }
                }
            }

            Rectangle {
                Layout.preferredWidth: 390
                Layout.fillHeight: true
                radius: 16
                color: "#0f1c2e"
                border.width: 1
                border.color: "#23344d"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    Text {
                        text: "网络设备控制"
                        color: "#f8fafc"
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: TcpManager.lastError.length > 0 ? 34 : 0
                        visible: TcpManager.lastError.length > 0
                        radius: 8
                        color: "#3b1d2a"
                        border.width: 1
                        border.color: "#7f1d1d"

                        Text {
                            anchors.fill: parent
                            anchors.margins: 8
                            text: TcpManager.lastError
                            color: "#fda4af"
                            font.pixelSize: 12
                            elide: Text.ElideRight
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Repeater {
                            model: ["传感器", "继电器", "命令"]

                            PrimaryButton {
                                required property int index
                                required property string modelData
                                Layout.fillWidth: true
                                implicitHeight: 34
                                text: modelData
                                normalColor: root.controlPageIndex === index
                                             ? "#1d4ed8"
                                             : "#26374d"
                                pressedColor: root.controlPageIndex === index
                                              ? "#1e40af"
                                              : "#1d2c3e"
                                onClicked: root.controlPageIndex = index
                            }
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 12
                            visible: root.controlPageIndex === 0

                            Text {
                                Layout.fillWidth: true
                                text: "Wi-Fi TCP 长连接"
                                color: "#94a3b8"
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "读取一次 DHT11"
                                enabled: TcpManager.connected
                                normalColor: "#1e3a5f"
                                pressedColor: "#172f4e"
                                onClicked: TcpManager.requestSensorReading()
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: TcpManager.sensorStreaming
                                      ? "停止 TCP 实时采集"
                                      : "开始 TCP 实时采集"
                                enabled: TcpManager.connected
                                normalColor: TcpManager.sensorStreaming
                                             ? "#9f1239"
                                             : "#047857"
                                pressedColor: TcpManager.sensorStreaming
                                              ? "#881337"
                                              : "#065f46"
                                onClicked: TcpManager.setSensorStreaming(
                                               !TcpManager.sensorStreaming)
                            }

                            Item {
                                Layout.fillHeight: true
                            }
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 12
                            visible: root.controlPageIndex === 1

                            Text {
                                Layout.fillWidth: true
                                text: "继电器状态以设备返回结果为准"
                                color: "#94a3b8"
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "开启继电器"
                                enabled: TcpManager.connected
                                         && !TcpManager.relayCommandPending
                                normalColor: "#b45309"
                                pressedColor: "#92400e"
                                onClicked: TcpManager.setRelayState(true)
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "关闭继电器"
                                enabled: TcpManager.connected
                                         && !TcpManager.relayCommandPending
                                normalColor: "#475569"
                                pressedColor: "#334155"
                                onClicked: TcpManager.setRelayState(false)
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                PrimaryButton {
                                    Layout.fillWidth: true
                                    text: "切换状态"
                                    enabled: TcpManager.connected
                                             && !TcpManager.relayCommandPending
                                    normalColor: "#7c3aed"
                                    pressedColor: "#6d28d9"
                                    onClicked: TcpManager.toggleRelay()
                                }

                                PrimaryButton {
                                    Layout.fillWidth: true
                                    text: "查询状态"
                                    enabled: TcpManager.connected
                                             && !TcpManager.relayCommandPending
                                    normalColor: "#1e3a5f"
                                    pressedColor: "#172f4e"
                                    onClicked: TcpManager.requestRelayStatus()
                                }
                            }

                            Item {
                                Layout.fillHeight: true
                            }
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 12
                            visible: root.controlPageIndex === 2

                            Text {
                                Layout.fillWidth: true
                                text: "按换行符分帧接收 TCP 消息"
                                color: "#94a3b8"
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                            }

                            Repeater {
                                model: ["PING", "STATUS", "DEVICE_INFO"]

                                PrimaryButton {
                                    required property string modelData
                                    Layout.fillWidth: true
                                    text: modelData
                                    normalColor: "#26374d"
                                    pressedColor: "#1d2c3e"
                                    enabled: TcpManager.connected
                                    onClicked: {
                                        if (modelData === "PING")
                                            TcpManager.requestPing()
                                        else
                                            TcpManager.sendCommand(modelData)
                                    }
                                }
                            }

                            CustomTextField {
                                id: commandField
                                Layout.fillWidth: true
                                placeholderText: "输入 TCP 自定义命令"
                                enabled: TcpManager.connected
                                onAccepted: sendButton.clicked()
                            }

                            PrimaryButton {
                                id: sendButton
                                Layout.fillWidth: true
                                text: "发送 TCP 命令"
                                enabled: TcpManager.connected
                                         && commandField.text.trim().length > 0
                                onClicked: {
                                    if (TcpManager.sendCommand(commandField.text)) {
                                        commandField.clearText()
                                        commandField.activateInput()
                                    }
                                }
                            }

                            Item {
                                Layout.fillHeight: true
                            }
                        }
                    }
                }
            }
        }
    }
}
