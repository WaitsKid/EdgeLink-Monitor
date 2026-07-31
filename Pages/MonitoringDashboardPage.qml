import QtQuick
import QtQuick.Layouts
import "../Components"

Item {
    id: root

    property string statusMessage: ""

    function sendThresholdsToDevice(temperatureValue, humidityValue) {
        const temperatureCommand = "ALARM_TEMP:" + temperatureValue.toFixed(1)
        const humidityCommand = "ALARM_HUM:" + humidityValue.toFixed(1)

        if (TcpManager.connected) {
            return TcpManager.sendCommand(temperatureCommand)
                    && TcpManager.sendCommand(humidityCommand)
        }

        if (SerialManager.connected) {
            return SerialManager.sendCommand(temperatureCommand)
                    && SerialManager.sendCommand(humidityCommand)
        }

        return false
    }

    function applyThresholds() {
        const temperatureValue = Number(temperatureThresholdField.text)
        const humidityValue = Number(humidityThresholdField.text)

        if (isNaN(temperatureValue) || temperatureValue < -20 || temperatureValue > 80) {
            root.statusMessage = "温度阈值必须位于 -20 到 80 °C"
            return
        }
        if (isNaN(humidityValue) || humidityValue < 0 || humidityValue > 100) {
            root.statusMessage = "湿度阈值必须位于 0 到 100 %RH"
            return
        }

        TelemetryManager.temperatureHighThreshold = temperatureValue
        TelemetryManager.humidityHighThreshold = humidityValue

        const synced = root.sendThresholdsToDevice(temperatureValue,
                                                   humidityValue)
        root.statusMessage = synced
                             ? "上位机阈值已保存，并同步到 ESP32 本地报警"
                             : "报警阈值已保存"
    }

    Rectangle {
        anchors.fill: parent
        color: "#07111f"
    }

    Flickable {
        id: monitorFlick
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: contentColumn.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: contentColumn
            width: monitorFlick.width
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                MetricCard {
                    Layout.fillWidth: true
                    title: "当前温度"
                    valueText: TelemetryManager.hasCurrentSample
                               ? TelemetryManager.latestTemperature.toFixed(1)
                               : "--"
                    unitText: "°C"
                    captionText: TelemetryManager.hasCurrentSample
                                 ? TelemetryManager.latestProtocol + " · "
                                   + TelemetryManager.latestTimestamp
                                 : "等待 Serial / TCP / UDP 数据"
                    accentColor: "#38bdf8"
                    available: TelemetryManager.hasCurrentSample
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "当前湿度"
                    valueText: TelemetryManager.hasCurrentSample
                               ? TelemetryManager.latestHumidity.toFixed(1)
                               : "--"
                    unitText: "%RH"
                    captionText: "上限 "
                                 + TelemetryManager.humidityHighThreshold.toFixed(1)
                                 + " %RH"
                    accentColor: "#34d399"
                    available: TelemetryManager.hasCurrentSample
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "一小时样本"
                    valueText: String(TelemetryManager.totalSampleCount)
                    unitText: "条"
                    captionText: "SQLite 滚动保留最近 "
                                 + TelemetryManager.retentionMinutes + " 分钟"
                    accentColor: "#a78bfa"
                    available: TelemetryManager.totalSampleCount > 0
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "未确认报警"
                    valueText: String(TelemetryManager.activeAlarmCount)
                    unitText: "条"
                    captionText: TelemetryManager.activeAlarmCount > 0
                                 ? "请检查并确认报警"
                                 : "当前无待处理报警"
                    accentColor: "#fb7185"
                    available: TelemetryManager.activeAlarmCount > 0
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 500
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 900
                    radius: 16
                    color: "#0f1c2e"
                    border.width: 1
                    border.color: "#23344d"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            ColumnLayout {
                                spacing: 2

                                Text {
                                    text: "实时趋势"
                                    color: "#f8fafc"
                                    font.pixelSize: 18
                                    font.weight: Font.Bold
                                }

                                Text {
                                    text: "温湿度曲线 · 最近 1 小时"
                                    color: "#64748b"
                                    font.pixelSize: 11
                                }
                            }

                            Item { Layout.fillWidth: true }

                            Repeater {
                                model: [1, 5, 15, 60]

                                delegate: Rectangle {
                                    required property int modelData
                                    width: modelData === 60 ? 62 : 52
                                    height: 34
                                    radius: 8
                                    color: trendChart.windowMinutes === modelData
                                           ? "#1d4ed8"
                                           : rangePointer.pressed
                                             ? "#172f4d"
                                             : "#13243a"
                                    border.width: 1
                                    border.color: trendChart.windowMinutes === modelData
                                                  ? "#60a5fa"
                                                  : "#2a3d57"

                                    Text {
                                        anchors.centerIn: parent
                                        text: modelData + " 分"
                                        color: trendChart.windowMinutes === modelData
                                               ? "#dbeafe"
                                               : "#94a3b8"
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                    }

                                    MouseArea {
                                        id: rangePointer
                                        anchors.fill: parent
                                        hoverEnabled: false
                                        onClicked: trendChart.windowMinutes = modelData
                                    }
                                }
                            }

                            PrimaryButton {
                                Layout.preferredWidth: 126
                                Layout.preferredHeight: 34
                                text: trendChart.paused ? "恢复实时追踪" : "暂停画面"
                                normalColor: trendChart.paused ? "#15803d" : "#b45309"
                                pressedColor: trendChart.paused ? "#166534" : "#92400e"
                                onClicked: trendChart.setPausedState(!trendChart.paused)
                            }
                        }

                        RealtimeTrendChart {
                            id: trendChart
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            windowMinutes: 5
                        }
                    }
                }

                ColumnLayout {
                    Layout.preferredWidth: 310
                    Layout.minimumWidth: 280
                    Layout.fillHeight: true
                    spacing: 12

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 176
                        radius: 14
                        color: "#0f1c2e"
                        border.width: 1
                        border.color: "#23344d"

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            Text {
                                text: "近一小时统计"
                                color: "#f8fafc"
                                font.pixelSize: 16
                                font.weight: Font.Bold
                            }

                            RowLayout {
                                Layout.fillWidth: true

                                Text { text: "温度"; color: "#7dd3fc"; font.pixelSize: 12 }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: TelemetryManager.chartPointCount > 0
                                          ? TelemetryManager.temperatureMinimum.toFixed(1)
                                            + " / "
                                            + TelemetryManager.temperatureAverage.toFixed(1)
                                            + " / "
                                            + TelemetryManager.temperatureMaximum.toFixed(1)
                                            + " °C"
                                          : "--"
                                    color: "#e2e8f0"
                                    font.pixelSize: 12
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "最小 / 平均 / 最大"
                                color: "#475569"
                                font.pixelSize: 10
                                horizontalAlignment: Text.AlignRight
                            }

                            RowLayout {
                                Layout.fillWidth: true

                                Text { text: "湿度"; color: "#6ee7b7"; font.pixelSize: 12 }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: TelemetryManager.chartPointCount > 0
                                          ? TelemetryManager.humidityMinimum.toFixed(1)
                                            + " / "
                                            + TelemetryManager.humidityAverage.toFixed(1)
                                            + " / "
                                            + TelemetryManager.humidityMaximum.toFixed(1)
                                            + " %RH"
                                          : "--"
                                    color: "#e2e8f0"
                                    font.pixelSize: 12
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "曲线点数：" + TelemetryManager.chartPointCount
                                color: "#64748b"
                                font.pixelSize: 11
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 210
                        radius: 14
                        color: "#0f1c2e"
                        border.width: 1
                        border.color: "#23344d"

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 9

                            Text {
                                text: "报警阈值"
                                color: "#f8fafc"
                                font.pixelSize: 16
                                font.weight: Font.Bold
                            }

                            CustomTextField {
                                id: temperatureThresholdField
                                Layout.fillWidth: true
                                text: TelemetryManager.temperatureHighThreshold.toFixed(1)
                                placeholderText: "温度上限 °C"
                                maximumLength: 6
                            }

                            CustomTextField {
                                id: humidityThresholdField
                                Layout.fillWidth: true
                                text: TelemetryManager.humidityHighThreshold.toFixed(1)
                                placeholderText: "湿度上限 %RH"
                                maximumLength: 6
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "保存阈值并刷新曲线"
                                normalColor: "#2563eb"
                                pressedColor: "#1d4ed8"
                                onClicked: root.applyThresholds()
                            }
                        }
                    }

                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 142
                radius: 14
                color: "#0f1c2e"
                border.width: 1
                border.color: "#23344d"

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 18

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 320
                        spacing: 5

                        Text {
                            text: "历史数据"
                            color: "#f8fafc"
                            font.pixelSize: 17
                            font.weight: Font.Bold
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "自动保留最近 "
                                  + TelemetryManager.retentionMinutes
                                  + " 分钟的采样与报警；设置表永久保留。"
                            color: "#94a3b8"
                            font.pixelSize: 12
                            wrapMode: Text.Wrap
                        }

                        Text {
                            Layout.fillWidth: true
                            text: TelemetryManager.databasePath
                            color: "#64748b"
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                        }
                    }

                    ColumnLayout {
                        Layout.preferredWidth: 580
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            PrimaryButton {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 36
                                text: "打开目录"
                                normalColor: "#334155"
                                pressedColor: "#1e293b"
                                onClicked: {
                                    if (!TelemetryManager.openDatabaseDirectory())
                                        root.statusMessage = "无法打开数据库目录"
                                }
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 36
                                text: "复制路径"
                                normalColor: "#334155"
                                pressedColor: "#1e293b"
                                onClicked: {
                                    if (TelemetryManager.copyDatabasePath())
                                        root.statusMessage = "数据库路径已复制"
                                }
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 36
                                text: "立即清理"
                                normalColor: "#475569"
                                pressedColor: "#334155"
                                onClicked: {
                                    TelemetryManager.enforceRetentionNow()
                                    root.statusMessage = "一小时滚动保留策略已立即执行"
                                }
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 36
                                text: "清空历史"
                                normalColor: "#be123c"
                                pressedColor: "#9f1239"
                                enabled: TelemetryManager.totalSampleCount > 0
                                onClicked: {
                                    if (TelemetryManager.clearHistory())
                                        root.statusMessage = "采样历史已清空"
                                }
                            }
                        }

                        PrimaryButton {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 36
                            text: TelemetryManager.databaseRecordingEnabled
                                  ? "暂停 SQLite 记录"
                                  : "恢复 SQLite 记录"
                            normalColor: TelemetryManager.databaseRecordingEnabled
                                         ? "#b45309"
                                         : "#15803d"
                            pressedColor: TelemetryManager.databaseRecordingEnabled
                                          ? "#92400e"
                                          : "#166534"
                            onClicked: {
                                TelemetryManager.databaseRecordingEnabled =
                                    !TelemetryManager.databaseRecordingEnabled
                                root.statusMessage = TelemetryManager.databaseRecordingEnabled
                                                     ? "SQLite 记录已恢复"
                                                     : "SQLite 记录已暂停，实时曲线仍继续"
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                radius: 12
                color: root.statusMessage.length > 0
                       || TelemetryManager.lastError.length > 0
                       ? "#10233a"
                       : "#0d1929"
                border.width: 1
                border.color: TelemetryManager.lastError.length > 0
                              ? "#9f1239"
                              : "#23344d"

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    text: TelemetryManager.lastError.length > 0
                          ? TelemetryManager.lastError
                          : root.statusMessage.length > 0
                            ? root.statusMessage
                            : "数据库运行正常 · 仅保留最近一小时数据"
                    color: TelemetryManager.lastError.length > 0
                           ? "#fda4af"
                           : "#93c5fd"
                    font.pixelSize: 11
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 300
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 16
                    color: "#0f1c2e"
                    border.width: 1
                    border.color: "#23344d"
                    clip: true

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 9

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                text: "最近采样记录"
                                color: "#f8fafc"
                                font.pixelSize: 16
                                font.weight: Font.Bold
                            }

                            Item { Layout.fillWidth: true }

                            Text {
                                text: "最多显示 120 条"
                                color: "#64748b"
                                font.pixelSize: 11
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 30
                            radius: 7
                            color: "#14263d"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 10

                                Text { Layout.preferredWidth: 165; text: "时间"; color: "#94a3b8"; font.pixelSize: 11 }
                                Text { Layout.preferredWidth: 70; text: "协议"; color: "#94a3b8"; font.pixelSize: 11 }
                                Text { Layout.preferredWidth: 88; text: "温度"; color: "#94a3b8"; font.pixelSize: 11 }
                                Text { Layout.preferredWidth: 88; text: "湿度"; color: "#94a3b8"; font.pixelSize: 11 }
                                Item { Layout.fillWidth: true }
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            Text {
                                anchors.centerIn: parent
                                visible: TelemetryManager.recentSamples.length === 0
                                text: "暂无采样记录"
                                color: "#64748b"
                                font.pixelSize: 14
                            }

                            ListView {
                                id: historyList
                                anchors.fill: parent
                                visible: TelemetryManager.recentSamples.length > 0
                                clip: true
                                spacing: 2
                                model: TelemetryManager.recentSamples

                                delegate: Rectangle {
                                    required property var modelData
                                    required property int index
                                    width: historyList.width
                                    height: 34
                                    radius: 6
                                    color: index % 2 === 0 ? "#101f32" : "#0d1929"

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 10

                                        Text {
                                            Layout.preferredWidth: 165
                                            text: modelData.timestamp
                                            color: "#94a3b8"
                                            font.pixelSize: 11
                                        }

                                        Text {
                                            Layout.preferredWidth: 70
                                            text: modelData.protocol
                                            color: modelData.protocol === "TCP"
                                                   ? "#60a5fa"
                                                   : modelData.protocol === "UDP"
                                                     ? "#c084fc"
                                                     : "#fbbf24"
                                            font.pixelSize: 11
                                            font.weight: Font.DemiBold
                                        }

                                        Text {
                                            Layout.preferredWidth: 88
                                            text: Number(modelData.temperature).toFixed(1) + " °C"
                                            color: "#7dd3fc"
                                            font.pixelSize: 11
                                        }

                                        Text {
                                            Layout.preferredWidth: 88
                                            text: Number(modelData.humidity).toFixed(1) + " %RH"
                                            color: "#6ee7b7"
                                            font.pixelSize: 11
                                        }

                                        Item { Layout.fillWidth: true }
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 16
                    color: "#0f1c2e"
                    border.width: 1
                    border.color: TelemetryManager.activeAlarmCount > 0
                                  ? "#9f1239"
                                  : "#23344d"
                    clip: true

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 9

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                text: "近一小时报警中心"
                                color: "#f8fafc"
                                font.pixelSize: 16
                                font.weight: Font.Bold
                            }

                            Item { Layout.fillWidth: true }

                            PrimaryButton {
                                Layout.preferredWidth: 108
                                Layout.preferredHeight: 32
                                text: "清理已确认"
                                normalColor: "#334155"
                                pressedColor: "#1e293b"
                                onClicked: TelemetryManager.clearAcknowledgedAlarms()
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            Text {
                                anchors.centerIn: parent
                                visible: TelemetryManager.recentAlarms.length === 0
                                text: "暂无报警事件"
                                color: "#64748b"
                                font.pixelSize: 14
                            }

                            ListView {
                                id: alarmList
                                anchors.fill: parent
                                visible: TelemetryManager.recentAlarms.length > 0
                                clip: true
                                spacing: 7
                                model: TelemetryManager.recentAlarms

                                delegate: Rectangle {
                                    required property var modelData
                                    width: alarmList.width
                                    height: 96
                                    radius: 10
                                    color: modelData.acknowledged ? "#101f32" : "#28151d"
                                    border.width: 1
                                    border.color: modelData.acknowledged ? "#263a55" : "#9f1239"

                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 4

                                        RowLayout {
                                            Layout.fillWidth: true

                                            Text {
                                                text: modelData.severity === "HIGH"
                                                      ? "高优先级"
                                                      : "中优先级"
                                                color: modelData.severity === "HIGH"
                                                       ? "#fb7185"
                                                       : "#fbbf24"
                                                font.pixelSize: 11
                                                font.weight: Font.Bold
                                            }

                                            Item { Layout.fillWidth: true }

                                            Text {
                                                text: modelData.protocol + " · " + modelData.timestamp
                                                color: "#64748b"
                                                font.pixelSize: 10
                                                elide: Text.ElideLeft
                                                Layout.maximumWidth: 250
                                            }
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.message
                                            color: modelData.acknowledged ? "#94a3b8" : "#f8fafc"
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true

                                            Text {
                                                text: modelData.acknowledged ? "已确认" : "等待确认"
                                                color: modelData.acknowledged ? "#34d399" : "#fda4af"
                                                font.pixelSize: 11
                                            }

                                            Item { Layout.fillWidth: true }

                                            PrimaryButton {
                                                Layout.preferredWidth: 80
                                                Layout.preferredHeight: 28
                                                visible: !modelData.acknowledged
                                                text: "确认报警"
                                                normalColor: "#be123c"
                                                pressedColor: "#9f1239"
                                                onClicked: TelemetryManager.acknowledgeAlarm(modelData.id)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            visible: monitorFlick.contentHeight > monitorFlick.height
            anchors.right: parent.right
            anchors.rightMargin: 2
            y: monitorFlick.visibleArea.yPosition * monitorFlick.height
            width: 4
            height: Math.max(30,
                             monitorFlick.visibleArea.heightRatio * monitorFlick.height)
            radius: 2
            color: "#3b82f6"
        }
    }
}
