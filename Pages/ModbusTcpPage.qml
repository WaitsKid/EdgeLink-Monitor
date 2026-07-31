import QtQuick
import QtQuick.Layouts
import "../Components"

Item {
    id: root

    property bool thresholdFieldsInitialized: false

    function formatUptime(totalSeconds) {
        const secondsValue = Number(totalSeconds)
        const days = Math.floor(secondsValue / 86400)
        const hours = Math.floor((secondsValue % 86400) / 3600)
        const minutes = Math.floor((secondsValue % 3600) / 60)
        const seconds = Math.floor(secondsValue % 60)

        function twoDigits(value) {
            return value < 10 ? "0" + value : String(value)
        }

        return days + "d "
                + twoDigits(hours) + ":"
                + twoDigits(minutes) + ":"
                + twoDigits(seconds)
    }

    function appendLog(direction, message) {
        transactionLog.insert(0, {
            timeText: Qt.formatTime(new Date(), "HH:mm:ss.zzz"),
            directionText: direction,
            messageText: message
        })

        while (transactionLog.count > 120)
            transactionLog.remove(transactionLog.count - 1)
    }

    function connectOrDisconnect() {
        if (ModbusTcpManager.connected || ModbusTcpManager.connecting) {
            ModbusTcpManager.disconnectFromDevice()
            return
        }

        const portValue = Number(portField.text)
        const unitValue = Number(unitField.text)
        ModbusTcpManager.connectToDevice(hostField.text,
                                         portValue,
                                         unitValue)
    }

    function applyThresholds() {
        const temperatureValue = Number(temperatureLimitField.text)
        const humidityValue = Number(humidityLimitField.text)

        if (isNaN(temperatureValue)
                || isNaN(humidityValue)) {
            root.appendLog("ERROR", "报警阈值必须是有效数字")
            return
        }

        const temperatureSent = ModbusTcpManager.writeTemperatureLimit(temperatureValue)
        const humiditySent = ModbusTcpManager.writeHumidityLimit(humidityValue)
        if (temperatureSent && humiditySent)
            root.appendLog("CONFIG", "阈值写入请求已发送")
    }

    Component.onCompleted: {
        hostField.text = TcpManager.host.length > 0
                ? TcpManager.host
                : "10.52.21.60"
        portField.text = "502"
        unitField.text = "1"
        temperatureLimitField.text = ModbusTcpManager.temperatureLimit.toFixed(1)
        humidityLimitField.text = ModbusTcpManager.humidityLimit.toFixed(1)
    }

    Connections {
        target: ModbusTcpManager

        function onLogMessage(direction, message) {
            root.appendLog(direction, message)
        }

        function onDeviceStateChanged() {
            if (ModbusTcpManager.connected
                    && !root.thresholdFieldsInitialized) {
                temperatureLimitField.text = ModbusTcpManager.temperatureLimit.toFixed(1)
                humidityLimitField.text = ModbusTcpManager.humidityLimit.toFixed(1)
                root.thresholdFieldsInitialized = true
            }
        }

        function onConnectionChanged() {
            if (!ModbusTcpManager.connected)
                root.thresholdFieldsInitialized = false
        }
    }

    ListModel {
        id: transactionLog
    }

    Rectangle {
        anchors.fill: parent
        color: "#07111f"
    }

    Flickable {
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 12
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: contentColumn
            width: root.width
            spacing: 14

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: connectionContent.implicitHeight + 32
                radius: 16
                color: "#0f1c2e"
                border.width: 1
                border.color: ModbusTcpManager.connected ? "#1f766e" : "#23344d"

                ColumnLayout {
                    id: connectionContent
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        ColumnLayout {
                            spacing: 3

                            Text {
                                text: "Modbus TCP 主站"
                                color: "#f8fafc"
                                font.pixelSize: 19
                                font.weight: Font.Bold
                            }

                            Text {
                                text: "TCP 502 · Unit ID · 自动轮询"
                                color: "#64748b"
                                font.pixelSize: 12
                            }
                        }

                        Item { Layout.fillWidth: true }

                        StatusBadge {
                            online: ModbusTcpManager.connected
                            onlineText: "Unit " + ModbusTcpManager.serverAddress + " 在线"
                            offlineText: ModbusTcpManager.connectionState
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        CustomTextField {
                            id: hostField
                            Layout.fillWidth: true
                            Layout.preferredWidth: 3
                            placeholderText: "ESP32 IP 地址"
                        }

                        CustomTextField {
                            id: portField
                            Layout.preferredWidth: 110
                            placeholderText: "端口"
                            maximumLength: 5
                        }

                        CustomTextField {
                            id: unitField
                            Layout.preferredWidth: 100
                            placeholderText: "Unit ID"
                            maximumLength: 3
                        }

                        PrimaryButton {
                            Layout.preferredWidth: 138
                            text: ModbusTcpManager.connected || ModbusTcpManager.connecting
                                  ? "断开 Modbus"
                                  : "连接 502"
                            normalColor: ModbusTcpManager.connected ? "#be123c" : "#2563eb"
                            pressedColor: ModbusTcpManager.connected ? "#9f1239" : "#1d4ed8"
                            onClicked: root.connectOrDisconnect()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        PrimaryButton {
                            text: ModbusTcpManager.autoPolling
                                  ? "自动轮询：开"
                                  : "自动轮询：关"
                            normalColor: ModbusTcpManager.autoPolling ? "#0f766e" : "#334155"
                            pressedColor: ModbusTcpManager.autoPolling ? "#115e59" : "#293548"
                            onClicked: ModbusTcpManager.autoPolling = !ModbusTcpManager.autoPolling
                        }

                        PrimaryButton {
                            text: "立即轮询"
                            enabled: ModbusTcpManager.connected
                                     && !ModbusTcpManager.pollCycleActive
                            onClicked: ModbusTcpManager.pollNow()
                        }

                        PrimaryButton {
                            text: "500 ms"
                            normalColor: ModbusTcpManager.pollIntervalMs === 500
                                         ? "#2563eb" : "#334155"
                            pressedColor: "#1d4ed8"
                            onClicked: ModbusTcpManager.pollIntervalMs = 500
                        }

                        PrimaryButton {
                            text: "1 s"
                            normalColor: ModbusTcpManager.pollIntervalMs === 1000
                                         ? "#2563eb" : "#334155"
                            pressedColor: "#1d4ed8"
                            onClicked: ModbusTcpManager.pollIntervalMs = 1000
                        }

                        PrimaryButton {
                            text: "2 s"
                            normalColor: ModbusTcpManager.pollIntervalMs === 2000
                                         ? "#2563eb" : "#334155"
                            pressedColor: "#1d4ed8"
                            onClicked: ModbusTcpManager.pollIntervalMs = 2000
                        }

                        Item { Layout.fillWidth: true }

                        Text {
                            text: ModbusTcpManager.requestPending
                                  ? "事务处理中"
                                  : "总请求 " + ModbusTcpManager.requestCount
                                    + " · 成功 " + ModbusTcpManager.successfulRequestCount
                                    + " · 失败 " + ModbusTcpManager.failedRequestCount
                            color: ModbusTcpManager.requestPending ? "#fbbf24" : "#64748b"
                            font.pixelSize: 12
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: ModbusTcpManager.lastError.length > 0
                        text: ModbusTcpManager.lastError
                        color: "#fb7185"
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                MetricCard {
                    Layout.fillWidth: true
                    title: "温度 · 30001"
                    valueText: ModbusTcpManager.sensorValid
                               ? ModbusTcpManager.temperature.toFixed(1)
                               : "--"
                    unitText: "°C"
                    captionText: "Input Register × 0.1"
                    accentColor: "#38bdf8"
                    available: ModbusTcpManager.sensorValid
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "湿度 · 30002"
                    valueText: ModbusTcpManager.sensorValid
                               ? ModbusTcpManager.humidity.toFixed(1)
                               : "--"
                    unitText: "%RH"
                    captionText: "Input Register × 0.1"
                    accentColor: "#2dd4bf"
                    available: ModbusTcpManager.sensorValid
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "Wi-Fi RSSI · 30003"
                    valueText: ModbusTcpManager.connected
                               ? String(ModbusTcpManager.rssi)
                               : "--"
                    unitText: "dBm"
                    captionText: ModbusTcpManager.wifiConnected
                                 ? "ESP32 Wi-Fi 在线"
                                 : "等待设备状态"
                    accentColor: "#a78bfa"
                    available: ModbusTcpManager.connected
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "UPTIME · 30004/5"
                    valueText: ModbusTcpManager.connected
                               ? root.formatUptime(ModbusTcpManager.uptimeSeconds)
                               : "--"
                    unitText: ""
                    captionText: "32 位秒计数，高低字组合"
                    accentColor: "#f59e0b"
                    available: ModbusTcpManager.connected
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: coilContent.implicitHeight + 32
                    radius: 16
                    color: "#0f1c2e"
                    border.width: 1
                    border.color: "#23344d"

                    ColumnLayout {
                        id: coilContent
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Text {
                            text: "线圈控制 · 0xxxx"
                            color: "#f8fafc"
                            font.pixelSize: 17
                            font.weight: Font.Bold
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "读取与写入线圈状态"
                            color: "#94a3b8"
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                Layout.fillWidth: true
                                text: "00001  继电器输出"
                                color: "#cbd5e1"
                                font.pixelSize: 13
                            }

                            StatusBadge {
                                online: ModbusTcpManager.relayOn
                                onlineText: "ON"
                                offlineText: "OFF"
                            }

                            PrimaryButton {
                                text: ModbusTcpManager.relayOn ? "关闭继电器" : "开启继电器"
                                enabled: ModbusTcpManager.connected
                                normalColor: ModbusTcpManager.relayOn ? "#be123c" : "#0f766e"
                                pressedColor: ModbusTcpManager.relayOn ? "#9f1239" : "#115e59"
                                onClicked: ModbusTcpManager.writeRelay(!ModbusTcpManager.relayOn)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                Layout.fillWidth: true
                                text: "00002  ST7789 自动轮播"
                                color: "#cbd5e1"
                                font.pixelSize: 13
                            }

                            StatusBadge {
                                online: ModbusTcpManager.displayAuto
                                onlineText: "AUTO"
                                offlineText: "MANUAL"
                            }

                            PrimaryButton {
                                text: ModbusTcpManager.displayAuto ? "关闭轮播" : "开启轮播"
                                enabled: ModbusTcpManager.connected
                                normalColor: "#334155"
                                pressedColor: "#293548"
                                onClicked: ModbusTcpManager.writeDisplayAuto(!ModbusTcpManager.displayAuto)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                Layout.fillWidth: true
                                text: "00003  ST7789 背光"
                                color: "#cbd5e1"
                                font.pixelSize: 13
                            }

                            StatusBadge {
                                online: ModbusTcpManager.backlightOn
                                onlineText: "亮"
                                offlineText: "灭"
                            }

                            PrimaryButton {
                                text: ModbusTcpManager.backlightOn ? "关闭背光" : "开启背光"
                                enabled: ModbusTcpManager.connected
                                normalColor: "#334155"
                                pressedColor: "#293548"
                                onClicked: ModbusTcpManager.writeBacklight(!ModbusTcpManager.backlightOn)
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: holdingContent.implicitHeight + 32
                    radius: 16
                    color: "#0f1c2e"
                    border.width: 1
                    border.color: "#23344d"

                    ColumnLayout {
                        id: holdingContent
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Text {
                            text: "保持寄存器配置 · 4xxxx"
                            color: "#f8fafc"
                            font.pixelSize: 17
                            font.weight: Font.Bold
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "读取与写入阈值配置"
                            color: "#94a3b8"
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                Layout.preferredWidth: 148
                                text: "40001 温度上限"
                                color: "#cbd5e1"
                                font.pixelSize: 13
                            }

                            CustomTextField {
                                id: temperatureLimitField
                                Layout.fillWidth: true
                                placeholderText: "30.0"
                                maximumLength: 8
                            }

                            Text {
                                text: "°C"
                                color: "#64748b"
                                font.pixelSize: 12
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                Layout.preferredWidth: 148
                                text: "40002 湿度上限"
                                color: "#cbd5e1"
                                font.pixelSize: 13
                            }

                            CustomTextField {
                                id: humidityLimitField
                                Layout.fillWidth: true
                                placeholderText: "75.0"
                                maximumLength: 8
                            }

                            Text {
                                text: "%RH"
                                color: "#64748b"
                                font.pixelSize: 12
                            }
                        }

                        PrimaryButton {
                            Layout.fillWidth: true
                            text: "写入 40001 / 40002"
                            enabled: ModbusTcpManager.connected
                            onClicked: root.applyThresholds()
                        }

                        Text {
                            text: "40003 当前页面 · " + ModbusTcpManager.displayPageName
                            color: "#cbd5e1"
                            font.pixelSize: 13
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Repeater {
                                model: [
                                    { label: "总览", value: 0 },
                                    { label: "网络", value: 1 },
                                    { label: "报警", value: 2 },
                                    { label: "诊断", value: 3 }
                                ]

                                delegate: PrimaryButton {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    text: modelData.label
                                    enabled: ModbusTcpManager.connected
                                    normalColor: ModbusTcpManager.displayPage === modelData.value
                                                 ? "#2563eb" : "#334155"
                                    pressedColor: "#1d4ed8"
                                    onClicked: ModbusTcpManager.writeDisplayPage(modelData.value)
                                }
                            }
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: alarmContent.implicitHeight + 32
                    radius: 16
                    color: "#0f1c2e"
                    border.width: 1
                    border.color: ModbusTcpManager.temperatureAlarm
                                  || ModbusTcpManager.humidityAlarm
                                  || ModbusTcpManager.sensorFault
                                  ? "#9f1239" : "#23344d"

                    ColumnLayout {
                        id: alarmContent
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        Text {
                            text: "离散输入状态 · 1xxxx"
                            color: "#f8fafc"
                            font.pixelSize: 17
                            font.weight: Font.Bold
                        }

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                Layout.fillWidth: true
                                text: "10001 温度高报警"
                                color: "#cbd5e1"
                                font.pixelSize: 13
                            }

                            StatusBadge {
                                online: !ModbusTcpManager.temperatureAlarm
                                onlineText: "正常"
                                offlineText: "报警"
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                Layout.fillWidth: true
                                text: "10002 湿度高报警"
                                color: "#cbd5e1"
                                font.pixelSize: 13
                            }

                            StatusBadge {
                                online: !ModbusTcpManager.humidityAlarm
                                onlineText: "正常"
                                offlineText: "报警"
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                Layout.fillWidth: true
                                text: "10003 DHT11 故障"
                                color: "#cbd5e1"
                                font.pixelSize: 13
                            }

                            StatusBadge {
                                online: !ModbusTcpManager.sensorFault
                                onlineText: "正常"
                                offlineText: "故障"
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                Layout.fillWidth: true
                                text: "10004 Wi-Fi 状态"
                                color: "#cbd5e1"
                                font.pixelSize: 13
                            }

                            StatusBadge {
                                online: ModbusTcpManager.wifiConnected
                                onlineText: "在线"
                                offlineText: "离线"
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: mapContent.implicitHeight + 32
                    radius: 16
                    color: "#091524"
                    border.width: 1
                    border.color: "#23344d"

                    ColumnLayout {
                        id: mapContent
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 8

                        Text {
                            text: "寄存器映射摘要"
                            color: "#f8fafc"
                            font.pixelSize: 17
                            font.weight: Font.Bold
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "00001 Relay · 00002 Auto · 00003 Backlight"
                            color: "#93c5fd"
                            font.pixelSize: 12
                            font.family: "Consolas"
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "10001 Temp Alarm · 10002 Hum Alarm · 10003 Sensor Fault · 10004 Wi-Fi"
                            color: "#fda4af"
                            font.pixelSize: 12
                            font.family: "Consolas"
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "30001 Temp×10 · 30002 Hum×10 · 30003 RSSI · 30004/5 Uptime · 30006 Flags"
                            color: "#67e8f9"
                            font.pixelSize: 12
                            font.family: "Consolas"
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "40001 Temp Limit×10 · 40002 Hum Limit×10 · 40003 Display Page"
                            color: "#c4b5fd"
                            font.pixelSize: 12
                            font.family: "Consolas"
                            wrapMode: Text.WordWrap
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 1
                            color: "#23344d"
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "最后刷新 " + (ModbusTcpManager.lastUpdatedAt.length > 0
                                                 ? ModbusTcpManager.lastUpdatedAt : "--")
                                  + " · RTT " + (ModbusTcpManager.roundTripMs >= 0
                                                 ? ModbusTcpManager.roundTripMs + " ms" : "--")
                            color: "#64748b"
                            font.pixelSize: 12
                        }

                        PrimaryButton {
                            Layout.fillWidth: true
                            text: "清空事务统计"
                            normalColor: "#334155"
                            pressedColor: "#293548"
                            onClicked: ModbusTcpManager.resetStatistics()
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 250
                radius: 16
                color: "#091524"
                border.width: 1
                border.color: "#23344d"
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true

                        Text {
                            text: "Modbus 事务事件流"
                            color: "#f8fafc"
                            font.pixelSize: 16
                            font.weight: Font.Bold
                        }

                        Item { Layout.fillWidth: true }

                        Text {
                            text: "读 " + ModbusTcpManager.readRequestCount
                                  + " · 写 " + ModbusTcpManager.writeRequestCount
                            color: "#64748b"
                            font.pixelSize: 12
                        }

                        PrimaryButton {
                            text: "清空日志"
                            normalColor: "#334155"
                            pressedColor: "#293548"
                            onClicked: transactionLog.clear()
                        }
                    }

                    ListView {
                        id: transactionView
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: transactionLog

                        delegate: RowLayout {
                            required property string timeText
                            required property string directionText
                            required property string messageText

                            width: transactionView.width
                            spacing: 10

                            Text {
                                Layout.preferredWidth: 96
                                text: timeText
                                color: "#475569"
                                font.pixelSize: 11
                                font.family: "Consolas"
                            }

                            Text {
                                Layout.preferredWidth: 72
                                text: directionText
                                color: directionText === "ERROR"
                                       ? "#fb7185"
                                       : directionText === "WRITE"
                                         ? "#c4b5fd"
                                         : directionText === "READ"
                                           ? "#67e8f9"
                                           : directionText === "ONLINE"
                                             ? "#86efac"
                                             : "#93c5fd"
                                font.pixelSize: 11
                                font.weight: Font.Bold
                            }

                            Text {
                                Layout.fillWidth: true
                                text: messageText
                                color: "#cbd5e1"
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                implicitHeight: 6
            }
        }
    }
}
