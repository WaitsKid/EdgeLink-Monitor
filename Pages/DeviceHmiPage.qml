import QtQuick
import QtQuick.Layouts
import "../Components"

Item {
    id: root

    property int transportMode: 0
    property string devicePage: "OVERVIEW"
    property bool displayAuto: true
    property bool backlightOn: true
    property bool temperatureAlarm: false
    property bool humidityAlarm: false
    property bool sensorFault: false
    property real deviceTemperatureLimit: TelemetryManager.temperatureHighThreshold
    property real deviceHumidityLimit: TelemetryManager.humidityHighThreshold
    property double deviceUptimeMs: 0
    property string firmwareVersion: "1.6.0"
    property string lastDeviceCommand: "--"
    property string statusMessage: "连接 Serial 或 TCP 后查询设备屏幕状态"

    function parseField(line, key) {
        const marker = key + "="
        const markerIndex = line.indexOf(marker)
        if (markerIndex < 0)
            return ""

        const valueStart = markerIndex + marker.length
        const separatorIndex = line.indexOf(";", valueStart)
        return separatorIndex < 0
                ? line.substring(valueStart)
                : line.substring(valueStart, separatorIndex)
    }

    function routeName() {
        if (root.transportMode === 1)
            return "TCP"
        if (root.transportMode === 2)
            return "Serial"
        if (TcpManager.connected)
            return "TCP"
        if (SerialManager.connected)
            return "Serial"
        return "未连接"
    }

    function routeReady() {
        if (root.transportMode === 1)
            return TcpManager.connected
        if (root.transportMode === 2)
            return SerialManager.connected
        return TcpManager.connected || SerialManager.connected
    }

    function sendDeviceCommand(command) {
        let sent = false

        if (root.transportMode === 1) {
            sent = TcpManager.sendCommand(command)
        } else if (root.transportMode === 2) {
            sent = SerialManager.sendCommand(command)
        } else if (TcpManager.connected) {
            sent = TcpManager.sendCommand(command)
        } else if (SerialManager.connected) {
            sent = SerialManager.sendCommand(command)
        }

        if (!sent) {
            root.statusMessage = "命令未发送：请先连接 Serial 或 TCP"
            return false
        }

        root.lastDeviceCommand = command
        root.statusMessage = root.routeName() + " 已发送 " + command
        return true
    }

    function selectPage(pageName) {
        if (root.sendDeviceCommand("DISPLAY_PAGE:" + pageName))
            root.devicePage = pageName
    }

    function queryDeviceState() {
        const displaySent = root.sendDeviceCommand("DISPLAY_STATUS")
        if (displaySent)
            root.sendDeviceCommand("ALARM_STATUS")
    }

    function syncThresholds() {
        const temperatureValue = Number(temperatureLimitField.text)
        const humidityValue = Number(humidityLimitField.text)

        if (isNaN(temperatureValue) || temperatureValue < -20 || temperatureValue > 80) {
            root.statusMessage = "温度阈值必须位于 -20 到 80 °C"
            return
        }

        if (isNaN(humidityValue) || humidityValue < 0 || humidityValue > 100) {
            root.statusMessage = "湿度阈值必须位于 0 到 100 %RH"
            return
        }

        if (!root.sendDeviceCommand("ALARM_TEMP:" + temperatureValue.toFixed(1)))
            return

        if (!root.sendDeviceCommand("ALARM_HUM:" + humidityValue.toFixed(1)))
            return

        root.deviceTemperatureLimit = temperatureValue
        root.deviceHumidityLimit = humidityValue
        root.statusMessage = "报警阈值已保存到设备"
    }

    function handleDeviceLine(line) {
        if (line.startsWith("DISPLAY:LOCKED")) {
            root.devicePage = "ALARM"
            root.statusMessage = "活动报警：设备屏幕已切换到 ALARM"
            return
        }

        if (line.startsWith("DISPLAY:")) {
            const pageValue = root.parseField(line, "PAGE")
            const autoValue = root.parseField(line, "AUTO")
            const backlightValue = root.parseField(line, "BACKLIGHT")
            const uptimeValue = Number(root.parseField(line, "UPTIME"))
            const firmwareValue = root.parseField(line, "FW")

            if (pageValue.length > 0)
                root.devicePage = pageValue
            if (autoValue.length > 0)
                root.displayAuto = autoValue === "ON"
            if (backlightValue.length > 0)
                root.backlightOn = backlightValue === "ON"
            if (!isNaN(uptimeValue))
                root.deviceUptimeMs = uptimeValue
            if (firmwareValue.length > 0)
                root.firmwareVersion = firmwareValue

            root.statusMessage = "已读取 ESP32 屏幕状态"
            return
        }

        if (line.startsWith("ALARM:STATUS")) {
            root.temperatureAlarm = root.parseField(line, "TEMP_HIGH") === "1"
            root.humidityAlarm = root.parseField(line, "HUM_HIGH") === "1"
            root.sensorFault = root.parseField(line, "SENSOR_FAULT") === "1"

            const temperatureLimitValue = Number(root.parseField(line, "TEMP_LIMIT"))
            const humidityLimitValue = Number(root.parseField(line, "HUM_LIMIT"))

            if (!isNaN(temperatureLimitValue)) {
                root.deviceTemperatureLimit = temperatureLimitValue
                temperatureLimitField.text = temperatureLimitValue.toFixed(1)
            }

            if (!isNaN(humidityLimitValue)) {
                root.deviceHumidityLimit = humidityLimitValue
                humidityLimitField.text = humidityLimitValue.toFixed(1)
            }

            root.statusMessage = "已读取 ESP32 本地报警状态"
            return
        }

        if (line.startsWith("ALARM:CONFIG")) {
            root.statusMessage = "ESP32 已确认并保存报警阈值"
            return
        }

    }

    function formatUptime(milliseconds) {
        const totalSeconds = Math.floor(milliseconds / 1000)
        const days = Math.floor(totalSeconds / 86400)
        const hours = Math.floor((totalSeconds % 86400) / 3600)
        const minutes = Math.floor((totalSeconds % 3600) / 60)
        const seconds = totalSeconds % 60

        function twoDigits(value) {
            return value < 10 ? "0" + value : String(value)
        }

        return days + "d "
                + twoDigits(hours) + ":"
                + twoDigits(minutes) + ":"
                + twoDigits(seconds)
    }

    function previewTemperature() {
        if (TelemetryManager.hasCurrentSample)
            return TelemetryManager.latestTemperature.toFixed(1)
        if (ModbusTcpManager.sensorValid)
            return ModbusTcpManager.temperature.toFixed(1)
        if (TcpManager.sensorValid)
            return TcpManager.temperature.toFixed(1)
        if (SerialManager.sensorValid)
            return SerialManager.temperature.toFixed(1)
        return "--"
    }

    function previewHumidity() {
        if (TelemetryManager.hasCurrentSample)
            return TelemetryManager.latestHumidity.toFixed(1)
        if (ModbusTcpManager.sensorValid)
            return ModbusTcpManager.humidity.toFixed(1)
        if (TcpManager.sensorValid)
            return TcpManager.humidity.toFixed(1)
        if (SerialManager.sensorValid)
            return SerialManager.humidity.toFixed(1)
        return "--"
    }

    function previewRelayOn() {
        if (ModbusTcpManager.connected)
            return ModbusTcpManager.relayOn
        if (TcpManager.relayKnown)
            return TcpManager.relayOn
        if (SerialManager.relayKnown)
            return SerialManager.relayOn
        return false
    }

    Connections {
        target: SerialManager
        function onLineReceived(line) {
            root.handleDeviceLine(line)
        }
    }

    Connections {
        target: TcpManager
        function onLineReceived(line) {
            root.handleDeviceLine(line)
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "#07111f"
    }

    Flickable {
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: contentColumn.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: contentColumn
            width: root.width
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                MetricCard {
                    Layout.fillWidth: true
                    title: "控制通道"
                    valueText: root.routeName()
                    unitText: ""
                    captionText: root.transportMode === 0
                                 ? "自动优先 TCP，失败后使用 Serial"
                                 : "已锁定指定通信通道"
                    accentColor: "#38bdf8"
                    available: root.routeReady()
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "设备页面"
                    valueText: root.devicePage
                    unitText: ""
                    captionText: root.displayAuto ? "五秒自动轮播" : "远程手动页面"
                    accentColor: "#a78bfa"
                    available: root.routeReady()
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "屏幕背光"
                    valueText: root.backlightOn ? "ON" : "OFF"
                    unitText: ""
                    captionText: "GPIO32 PWM/开关控制"
                    accentColor: "#fbbf24"
                    available: root.backlightOn
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "本地报警"
                    valueText: root.temperatureAlarm
                               || root.humidityAlarm
                               || root.sensorFault
                               ? "ACTIVE" : "NORMAL"
                    unitText: ""
                    captionText: "ESP32 独立判断，不依赖电脑在线"
                    accentColor: "#fb7185"
                    available: root.temperatureAlarm
                               || root.humidityAlarm
                               || root.sensorFault
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 660
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 760
                    radius: 16
                    color: "#0f1c2e"
                    border.width: 1
                    border.color: "#23344d"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true

                            ColumnLayout {
                                spacing: 2

                                Text {
                                    text: "ST7789 设备界面"
                                    color: "#f8fafc"
                                    font.pixelSize: 18
                                    font.weight: Font.Bold
                                }

                                Text {
                                    text: "状态、网络、报警与诊断"
                                    color: "#64748b"
                                    font.pixelSize: 11
                                }
                            }

                            Item { Layout.fillWidth: true }

                            StatusBadge {
                                online: root.routeReady()
                                onlineText: "控制链路可用"
                                offlineText: "等待连接"
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            Rectangle {
                                id: previewScreen
                                width: Math.min(parent.width, parent.height) - 16
                                height: width
                                anchors.centerIn: parent
                                radius: 12
                                color: root.backlightOn ? "#020617" : "#000000"
                                border.width: root.temperatureAlarm
                                              || root.humidityAlarm
                                              || root.sensorFault ? 5 : 2
                                border.color: root.temperatureAlarm
                                              || root.humidityAlarm
                                              || root.sensorFault
                                              ? "#ef4444" : "#334155"
                                clip: true
                                opacity: root.backlightOn ? 1.0 : 0.32

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    height: 46
                                    color: root.devicePage === "ALARM"
                                           ? "#991b1b" : "#0c4a6e"

                                    Text {
                                        anchors.left: parent.left
                                        anchors.leftMargin: 14
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: "EDGELINK"
                                        color: "#f8fafc"
                                        font.pixelSize: 18
                                        font.weight: Font.Bold
                                        font.family: "Consolas"
                                    }

                                    Text {
                                        anchors.right: parent.right
                                        anchors.rightMargin: 14
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: root.devicePage
                                        color: "#bae6fd"
                                        font.pixelSize: 13
                                        font.family: "Consolas"
                                    }
                                }

                                Item {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.topMargin: 62
                                    anchors.bottom: parent.bottom
                                    anchors.bottomMargin: 36
                                    anchors.leftMargin: 18
                                    anchors.rightMargin: 18

                                    Item {
                                        width: parent.width
                                        height: parent.height
                                        visible: root.devicePage === "OVERVIEW"

                                        Text {
                                            x: 0
                                            y: 0
                                            text: "TEMP"
                                            color: "#7dd3fc"
                                            font.pixelSize: 15
                                            font.family: "Consolas"
                                        }

                                        Text {
                                            x: 0
                                            y: 22
                                            text: root.previewTemperature() + " C"
                                            color: "#f8fafc"
                                            font.pixelSize: 38
                                            font.weight: Font.Bold
                                            font.family: "Consolas"
                                        }

                                        Text {
                                            x: parent.width / 2
                                            y: 0
                                            text: "HUM"
                                            color: "#6ee7b7"
                                            font.pixelSize: 15
                                            font.family: "Consolas"
                                        }

                                        Text {
                                            x: parent.width / 2
                                            y: 22
                                            text: root.previewHumidity() + " %"
                                            color: "#f8fafc"
                                            font.pixelSize: 38
                                            font.weight: Font.Bold
                                            font.family: "Consolas"
                                        }

                                        Rectangle {
                                            x: 0
                                            y: 92
                                            width: parent.width
                                            height: 52
                                            radius: 8
                                            color: root.previewRelayOn()
                                                   ? "#14532d" : "#172033"
                                            border.width: 1
                                            border.color: root.previewRelayOn()
                                                          ? "#22c55e" : "#475569"

                                            Text {
                                                anchors.centerIn: parent
                                                text: "RELAY  "
                                                      + (root.previewRelayOn()
                                                         ? "ON" : "OFF")
                                                color: root.previewRelayOn()
                                                       ? "#bbf7d0" : "#cbd5e1"
                                                font.pixelSize: 20
                                                font.weight: Font.Bold
                                                font.family: "Consolas"
                                            }
                                        }

                                        Text {
                                            x: 0
                                            y: 160
                                            text: root.temperatureAlarm
                                                  || root.humidityAlarm
                                                  || root.sensorFault
                                                  ? "ALARM ACTIVE"
                                                  : "SYSTEM NORMAL"
                                            color: root.temperatureAlarm
                                                   || root.humidityAlarm
                                                   || root.sensorFault
                                                   ? "#f87171" : "#34d399"
                                            font.pixelSize: 18
                                            font.weight: Font.Bold
                                            font.family: "Consolas"
                                        }
                                    }

                                    Item {
                                        width: parent.width
                                        height: parent.height
                                        visible: root.devicePage === "NETWORK"

                                        Column {
                                            width: parent.width
                                            spacing: 12

                                            Text {
                                                text: "SSID  "
                                                      + (SerialManager.wifiSsid.length > 0
                                                         ? SerialManager.wifiSsid : "--")
                                                color: "#e2e8f0"
                                                font.pixelSize: 17
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                text: "IP    "
                                                      + (SerialManager.wifiIp.length > 0
                                                         ? SerialManager.wifiIp
                                                         : TcpManager.host.length > 0
                                                           ? TcpManager.host : "--")
                                                color: "#e2e8f0"
                                                font.pixelSize: 17
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                text: "RSSI  "
                                                      + (SerialManager.wifiRssi !== 0
                                                         ? SerialManager.wifiRssi + " dBm"
                                                         : "--")
                                                color: "#e2e8f0"
                                                font.pixelSize: 17
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                text: "TCP   "
                                                      + (TcpManager.connected
                                                         ? "CLIENT ONLINE"
                                                         : "WAITING")
                                                color: TcpManager.connected
                                                       ? "#34d399" : "#fbbf24"
                                                font.pixelSize: 17
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                text: "UDP   PORT 5001"
                                                color: "#7dd3fc"
                                                font.pixelSize: 17
                                                font.family: "Consolas"
                                            }
                                        }
                                    }

                                    Item {
                                        width: parent.width
                                        height: parent.height
                                        visible: root.devicePage === "ALARM"

                                        Column {
                                            width: parent.width
                                            spacing: 10

                                            Text {
                                                text: root.temperatureAlarm
                                                      || root.humidityAlarm
                                                      || root.sensorFault
                                                      ? "LOCAL ALARM" : "SYSTEM NORMAL"
                                                color: root.temperatureAlarm
                                                       || root.humidityAlarm
                                                       || root.sensorFault
                                                       ? "#f87171" : "#34d399"
                                                font.pixelSize: 26
                                                font.weight: Font.Bold
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                text: "TEMP "
                                                      + root.previewTemperature()
                                                      + " / "
                                                      + root.deviceTemperatureLimit.toFixed(1)
                                                      + " C"
                                                color: root.temperatureAlarm
                                                       ? "#fca5a5" : "#e2e8f0"
                                                font.pixelSize: 18
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                text: "HUM  "
                                                      + root.previewHumidity()
                                                      + " / "
                                                      + root.deviceHumidityLimit.toFixed(1)
                                                      + " %"
                                                color: root.humidityAlarm
                                                       ? "#fca5a5" : "#e2e8f0"
                                                font.pixelSize: 18
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                text: "DHT11 "
                                                      + (root.sensorFault
                                                         ? "FAULT" : "OK")
                                                color: root.sensorFault
                                                       ? "#fca5a5" : "#34d399"
                                                font.pixelSize: 18
                                                font.family: "Consolas"
                                            }
                                        }
                                    }

                                    Item {
                                        width: parent.width
                                        height: parent.height
                                        visible: root.devicePage === "DIAGNOSTICS"

                                        Column {
                                            width: parent.width
                                            spacing: 10

                                            Text {
                                                text: "FW       " + root.firmwareVersion
                                                color: "#e2e8f0"
                                                font.pixelSize: 17
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                text: "UPTIME   "
                                                      + root.formatUptime(root.deviceUptimeMs)
                                                color: "#e2e8f0"
                                                font.pixelSize: 17
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                text: "CHANNEL  " + root.routeName()
                                                color: "#7dd3fc"
                                                font.pixelSize: 17
                                                font.family: "Consolas"
                                            }

                                            Text {
                                                width: parent.width
                                                text: "LAST CMD " + root.lastDeviceCommand
                                                color: "#e2e8f0"
                                                font.pixelSize: 15
                                                font.family: "Consolas"
                                                elide: Text.ElideRight
                                            }

                                            Text {
                                                text: "LOCAL DB 1H ROLLING"
                                                color: "#a78bfa"
                                                font.pixelSize: 15
                                                font.family: "Consolas"
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: 28
                                    color: "#0f172a"

                                    Text {
                                        anchors.centerIn: parent
                                        text: (root.displayAuto ? "AUTO" : "MANUAL")
                                              + "  |  "
                                              + root.formatUptime(root.deviceUptimeMs)
                                        color: "#94a3b8"
                                        font.pixelSize: 12
                                        font.family: "Consolas"
                                    }
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.preferredWidth: 430
                    Layout.minimumWidth: 400
                    Layout.fillHeight: true
                    spacing: 12

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 116
                        radius: 14
                        color: "#0f1c2e"
                        border.width: 1
                        border.color: "#23344d"

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            Text {
                                text: "通信通道"
                                color: "#f8fafc"
                                font.pixelSize: 16
                                font.weight: Font.Bold
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Repeater {
                                    model: ["自动", "TCP", "Serial"]

                                    delegate: PrimaryButton {
                                        required property int index
                                        required property string modelData
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 36
                                        text: modelData
                                        normalColor: root.transportMode === index
                                                     ? "#1d4ed8" : "#334155"
                                        pressedColor: root.transportMode === index
                                                      ? "#1e40af" : "#1e293b"
                                        onClicked: root.transportMode = index
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 210
                        radius: 14
                        color: "#0f1c2e"
                        border.width: 1
                        border.color: "#23344d"

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            Text {
                                text: "远程屏幕控制"
                                color: "#f8fafc"
                                font.pixelSize: 16
                                font.weight: Font.Bold
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                rowSpacing: 8
                                columnSpacing: 8

                                Repeater {
                                    model: [
                                        { label: "监控总览", page: "OVERVIEW" },
                                        { label: "网络状态", page: "NETWORK" },
                                        { label: "报警页面", page: "ALARM" },
                                        { label: "维护诊断", page: "DIAGNOSTICS" }
                                    ]

                                    delegate: PrimaryButton {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 38
                                        text: modelData.label
                                        normalColor: root.devicePage === modelData.page
                                                     ? "#1d4ed8" : "#334155"
                                        pressedColor: root.devicePage === modelData.page
                                                      ? "#1e40af" : "#1e293b"
                                        onClicked: root.selectPage(modelData.page)
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                PrimaryButton {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 38
                                    text: root.displayAuto ? "关闭自动轮播" : "开启自动轮播"
                                    normalColor: root.displayAuto ? "#b45309" : "#15803d"
                                    pressedColor: root.displayAuto ? "#92400e" : "#166534"
                                    onClicked: {
                                        const nextState = !root.displayAuto
                                        if (root.sendDeviceCommand("DISPLAY_AUTO:"
                                                                   + (nextState ? "ON" : "OFF")))
                                            root.displayAuto = nextState
                                    }
                                }

                                PrimaryButton {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 38
                                    text: root.backlightOn ? "关闭背光" : "开启背光"
                                    normalColor: root.backlightOn ? "#475569" : "#15803d"
                                    pressedColor: root.backlightOn ? "#334155" : "#166534"
                                    onClicked: {
                                        const nextState = !root.backlightOn
                                        if (root.sendDeviceCommand("DISPLAY_BACKLIGHT:"
                                                                   + (nextState ? "ON" : "OFF")))
                                            root.backlightOn = nextState
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 174
                        radius: 14
                        color: "#0f1c2e"
                        border.width: 1
                        border.color: "#23344d"

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            Text {
                                text: "ESP32 本地报警阈值"
                                color: "#f8fafc"
                                font.pixelSize: 16
                                font.weight: Font.Bold
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                CustomTextField {
                                    id: temperatureLimitField
                                    Layout.fillWidth: true
                                    text: TelemetryManager.temperatureHighThreshold.toFixed(1)
                                    placeholderText: "温度上限 °C"
                                    maximumLength: 6
                                }

                                CustomTextField {
                                    id: humidityLimitField
                                    Layout.fillWidth: true
                                    text: TelemetryManager.humidityHighThreshold.toFixed(1)
                                    placeholderText: "湿度上限 %RH"
                                    maximumLength: 6
                                }
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 38
                                text: "保存到设备"
                                normalColor: "#7c3aed"
                                pressedColor: "#6d28d9"
                                onClicked: root.syncThresholds()
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "设备离线时仍可独立报警。"
                                color: "#64748b"
                                font.pixelSize: 11
                                wrapMode: Text.Wrap
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 122
                        radius: 14
                        color: "#0f1c2e"
                        border.width: 1
                        border.color: "#23344d"

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true

                                Text {
                                    text: "状态与诊断"
                                    color: "#f8fafc"
                                    font.pixelSize: 16
                                    font.weight: Font.Bold
                                }

                                Item { Layout.fillWidth: true }

                                PrimaryButton {
                                    Layout.preferredWidth: 116
                                    Layout.preferredHeight: 34
                                    text: "查询设备"
                                    normalColor: "#2563eb"
                                    pressedColor: "#1d4ed8"
                                    onClicked: root.queryDeviceState()
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: root.statusMessage
                                color: root.routeReady() ? "#93c5fd" : "#fda4af"
                                font.pixelSize: 12
                                wrapMode: Text.Wrap
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "固件 " + root.firmwareVersion
                                      + " · UPTIME "
                                      + root.formatUptime(root.deviceUptimeMs)
                                color: "#64748b"
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }


        }
    }
}
