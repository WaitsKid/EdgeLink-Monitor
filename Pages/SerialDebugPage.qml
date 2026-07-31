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

    function currentPortName() {
        if (portCombo.currentIndex < 0)
            return ""

        return portCombo.currentText
    }

    Component.onCompleted: SerialManager.refreshPorts()

    Connections {
        target: SerialManager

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
            z: 10

            RowLayout {
                id: connectionLayout
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12

                Text {
                    text: "串口"
                    color: "#cbd5e1"
                    font.pixelSize: 14
                }

                CustomComboBox {
                    id: portCombo
                    Layout.preferredWidth: 170
                    model: SerialManager.availablePorts
                    emptyText: "未发现串口"
                    enabled: !SerialManager.connected
                }

                Text {
                    text: "波特率"
                    color: "#cbd5e1"
                    font.pixelSize: 14
                }

                CustomComboBox {
                    id: baudCombo
                    Layout.preferredWidth: 140
                    model: ["9600", "38400", "57600", "115200"]
                    currentIndex: 3
                    enabled: !SerialManager.connected
                }

                PrimaryButton {
                    text: "刷新串口"
                    normalColor: "#334155"
                    pressedColor: "#293548"
                    enabled: !SerialManager.connected
                    onClicked: SerialManager.refreshPorts()
                }

                PrimaryButton {
                    text: SerialManager.connected ? "断开设备" : "连接设备"
                    normalColor: SerialManager.connected ? "#be123c" : "#2563eb"
                    pressedColor: SerialManager.connected ? "#9f1239" : "#1d4ed8"
                    enabled: SerialManager.connected || portCombo.currentIndex >= 0
                    onClicked: {
                        if (SerialManager.connected) {
                            SerialManager.disconnectPort()
                        } else {
                            SerialManager.connectPort(root.currentPortName(),
                                                      Number(baudCombo.currentText))
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Text {
                    text: SerialManager.connected
                          ? "当前端口：" + SerialManager.portName
                          : "串口未连接"
                    color: SerialManager.connected ? "#86efac" : "#64748b"
                    font.pixelSize: 13
                }

                StatusBadge {
                    online: SerialManager.connected
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 14

            MetricCard {
                Layout.fillWidth: true
                title: "实时温度"
                valueText: SerialManager.sensorValid
                           ? SerialManager.temperature.toFixed(1)
                           : "--"
                unitText: "°C"
                captionText: SerialManager.sensorValid
                             ? "更新时间 " + SerialManager.sensorUpdatedAt
                             : "等待 DHT11 数据"
                accentColor: "#fb923c"
                available: SerialManager.sensorValid
            }

            MetricCard {
                Layout.fillWidth: true
                title: "实时湿度"
                valueText: SerialManager.sensorValid
                           ? SerialManager.humidity.toFixed(1)
                           : "--"
                unitText: "%RH"
                captionText: SerialManager.sensorValid
                             ? "更新时间 " + SerialManager.sensorUpdatedAt
                             : "等待 DHT11 数据"
                accentColor: "#38bdf8"
                available: SerialManager.sensorValid
            }

            MetricCard {
                Layout.fillWidth: true
                title: "继电器输出"
                valueText: SerialManager.relayCommandPending
                           ? "确认中"
                           : SerialManager.relayKnown
                             ? SerialManager.relayOn ? "已开启" : "已关闭"
                             : "未知"
                captionText: SerialManager.relayKnown
                             ? "GPIO26 · 更新 " + SerialManager.relayUpdatedAt
                             : "等待查询设备状态"
                accentColor: SerialManager.relayOn ? "#f59e0b" : "#94a3b8"
                available: SerialManager.relayKnown
            }

            MetricCard {
                Layout.fillWidth: true
                title: "采集状态"
                valueText: SerialManager.sensorStreaming
                           ? "实时采集"
                           : SerialManager.sensorValid
                             ? "单次完成"
                             : "等待启动"
                captionText: SerialManager.connected
                             ? "DHT11 · GPIO4 · 2 秒周期"
                             : "请先连接 ESP32"
                accentColor: "#34d399"
                available: SerialManager.connected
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
                            text: "通信日志"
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
                        text: "设备控制"
                        color: "#f8fafc"
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: SerialManager.lastError.length > 0 ? 34 : 0
                        visible: SerialManager.lastError.length > 0
                        radius: 8
                        color: "#3b1d2a"
                        border.width: 1
                        border.color: "#7f1d1d"

                        Text {
                            anchors.fill: parent
                            anchors.margins: 8
                            text: SerialManager.lastError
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
                            model: ["传感器", "继电器", "网络", "命令"]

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

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 12
                            visible: root.controlPageIndex === 0

                            Text {
                                Layout.fillWidth: true
                                text: "单次读取 / 2 秒周期采集"
                                color: "#94a3b8"
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "读取一次 DHT11"
                                enabled: SerialManager.connected
                                normalColor: "#1e3a5f"
                                pressedColor: "#172f4e"
                                onClicked: SerialManager.requestSensorReading()
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: SerialManager.sensorStreaming
                                      ? "停止实时采集"
                                      : "开始实时采集"
                                enabled: SerialManager.connected
                                normalColor: SerialManager.sensorStreaming
                                             ? "#9f1239"
                                             : "#047857"
                                pressedColor: SerialManager.sensorStreaming
                                              ? "#881337"
                                              : "#065f46"
                                onClicked: SerialManager.setSensorStreaming(
                                               !SerialManager.sensorStreaming)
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

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: relayStateText.implicitHeight + 24
                                radius: 10
                                color: "#101f33"
                                border.width: 1
                                border.color: SerialManager.relayKnown
                                              ? SerialManager.relayOn
                                                ? "#b7791f"
                                                : "#475569"
                                              : "#23344d"

                                Text {
                                    id: relayStateText
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    text: SerialManager.relayCommandPending
                                          ? "正在等待 ESP32 确认执行结果……"
                                          : SerialManager.relayKnown
                                            ? "设备确认：继电器" + (SerialManager.relayOn ? "已开启" : "已关闭")
                                            : "尚未获取继电器状态"
                                    color: SerialManager.relayOn ? "#fbbf24" : "#cbd5e1"
                                    font.pixelSize: 13
                                    wrapMode: Text.WordWrap
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "开启继电器"
                                enabled: SerialManager.connected
                                         && !SerialManager.relayCommandPending
                                normalColor: "#b45309"
                                pressedColor: "#92400e"
                                onClicked: SerialManager.setRelayState(true)
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "关闭继电器"
                                enabled: SerialManager.connected
                                         && !SerialManager.relayCommandPending
                                normalColor: "#475569"
                                pressedColor: "#334155"
                                onClicked: SerialManager.setRelayState(false)
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                PrimaryButton {
                                    Layout.fillWidth: true
                                    text: "切换状态"
                                    enabled: SerialManager.connected
                                             && !SerialManager.relayCommandPending
                                    normalColor: "#7c3aed"
                                    pressedColor: "#6d28d9"
                                    onClicked: SerialManager.toggleRelay()
                                }

                                PrimaryButton {
                                    Layout.fillWidth: true
                                    text: "查询状态"
                                    enabled: SerialManager.connected
                                             && !SerialManager.relayCommandPending
                                    normalColor: "#1e3a5f"
                                    pressedColor: "#172f4e"
                                    onClicked: SerialManager.requestRelayStatus()
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "低压测试，请勿接入市电"
                                color: "#fda4af"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }

                            Item {
                                Layout.fillHeight: true
                            }
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 10
                            visible: root.controlPageIndex === 2

                            Text {
                                Layout.fillWidth: true
                                text: "通过 USB 串口配置 ESP32 Wi-Fi"
                                color: "#94a3b8"
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: networkStateText.implicitHeight + 22
                                radius: 10
                                color: "#101f33"
                                border.width: 1
                                border.color: SerialManager.wifiConnected
                                              ? "#047857"
                                              : SerialManager.wifiConnecting
                                                ? "#b45309"
                                                : "#23344d"

                                Text {
                                    id: networkStateText
                                    anchors.fill: parent
                                    anchors.margins: 11
                                    text: SerialManager.wifiStateText
                                          + (SerialManager.wifiConnected
                                             ? "\nIP：" + SerialManager.wifiIp
                                               + "    TCP：" + SerialManager.tcpPort
                                               + "    RSSI：" + SerialManager.wifiRssi + " dBm"
                                             : "")
                                    color: SerialManager.wifiConnected ? "#86efac" : "#cbd5e1"
                                    font.pixelSize: 13
                                    wrapMode: Text.WordWrap
                                }
                            }

                            CustomTextField {
                                id: wifiSsidField
                                Layout.fillWidth: true
                                placeholderText: "Wi-Fi 名称（SSID）"
                                maximumLength: 64
                                enabled: SerialManager.connected && !SerialManager.wifiConnecting
                            }

                            CustomTextField {
                                id: wifiPasswordField
                                Layout.fillWidth: true
                                placeholderText: "Wi-Fi 密码"
                                maximumLength: 64
                                echoMode: TextInput.Password
                                enabled: SerialManager.connected && !SerialManager.wifiConnecting
                                onAccepted: wifiConnectButton.clicked()
                            }

                            PrimaryButton {
                                id: wifiConnectButton
                                Layout.fillWidth: true
                                text: SerialManager.wifiConnecting ? "正在连接……" : "写入配置并连接"
                                enabled: SerialManager.connected
                                         && !SerialManager.wifiConnecting
                                         && wifiSsidField.text.trim().length > 0
                                normalColor: "#0369a1"
                                pressedColor: "#075985"
                                onClicked: {
                                    if (SerialManager.configureWifi(wifiSsidField.text,
                                                                   wifiPasswordField.text)) {
                                        wifiPasswordField.clearText()
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                PrimaryButton {
                                    Layout.fillWidth: true
                                    text: "查询网络"
                                    enabled: SerialManager.connected
                                    normalColor: "#1e3a5f"
                                    pressedColor: "#172f4e"
                                    onClicked: SerialManager.requestWifiStatus()
                                }

                                PrimaryButton {
                                    Layout.fillWidth: true
                                    text: "断开 Wi-Fi"
                                    enabled: SerialManager.connected
                                             && (SerialManager.wifiConnected
                                                 || SerialManager.wifiConnecting)
                                    normalColor: "#7f1d1d"
                                    pressedColor: "#681717"
                                    onClicked: SerialManager.disconnectWifi()
                                }
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "清除已保存的 Wi-Fi"
                                enabled: SerialManager.connected && !SerialManager.wifiConnecting
                                normalColor: "#475569"
                                pressedColor: "#334155"
                                onClicked: SerialManager.forgetWifi()
                            }

                            Item {
                                Layout.fillHeight: true
                            }
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 12
                            visible: root.controlPageIndex === 3

                            Text {
                                Layout.fillWidth: true
                                text: "自定义串口命令（自动追加换行）"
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
                                    enabled: SerialManager.connected
                                    onClicked: SerialManager.sendCommand(modelData)
                                }
                            }

                            CustomTextField {
                                id: commandField
                                Layout.fillWidth: true
                                placeholderText: "输入自定义命令"
                                enabled: SerialManager.connected
                                onAccepted: sendButton.clicked()
                            }

                            PrimaryButton {
                                id: sendButton
                                Layout.fillWidth: true
                                text: "发送自定义命令"
                                enabled: SerialManager.connected
                                         && commandField.text.trim().length > 0
                                onClicked: {
                                    if (SerialManager.sendCommand(commandField.text)) {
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
