import QtQuick
import QtQuick.Layouts
import "../Components"

Item {
    id: root

    property int currentProtocolIndex: 0

    function recordSerialSample() {
        if (SerialManager.sensorValid) {
            TelemetryManager.recordSample("Serial",
                                          SerialManager.temperature,
                                          SerialManager.humidity)
        }
    }

    function recordTcpSample() {
        if (TcpManager.sensorValid) {
            TelemetryManager.recordSample("TCP",
                                          TcpManager.temperature,
                                          TcpManager.humidity)
        }
    }

    function recordUdpSample() {
        if (UdpManager.sensorValid) {
            TelemetryManager.recordSample("UDP",
                                          UdpManager.temperature,
                                          UdpManager.humidity)
        }
    }

    function recordModbusSample() {
        if (ModbusTcpManager.sensorValid) {
            TelemetryManager.recordSample("Modbus TCP",
                                          ModbusTcpManager.temperature,
                                          ModbusTcpManager.humidity)
        }
    }

    Connections {
        target: SerialManager
        function onSensorDataChanged() { root.recordSerialSample() }
    }

    Connections {
        target: TcpManager
        function onSensorDataChanged() { root.recordTcpSample() }
    }

    Connections {
        target: UdpManager
        function onSensorDataChanged() { root.recordUdpSample() }
    }

    Connections {
        target: ModbusTcpManager
        function onSensorDataChanged() { root.recordModbusSample() }
    }

    Rectangle {
        anchors.fill: parent
        color: "#07111f"
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 18

        RowLayout {
            Layout.fillWidth: true
            spacing: 18

            ColumnLayout {
                spacing: 4

                Text {
                    text: "EdgeLink Monitor"
                    color: "#f8fafc"
                    font.pixelSize: 28
                    font.weight: Font.Bold
                }

                Text {
                    text: "ESP32 多协议设备监控与远程控制"
                    color: "#94a3b8"
                    font.pixelSize: 14
                }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                implicitWidth: deviceBadgeText.implicitWidth + 30
                implicitHeight: 34
                radius: 17
                color: "#17382e"
                border.width: 1
                border.color: "#28745e"

                Text {
                    id: deviceBadgeText
                    anchors.centerIn: parent
                    text: "Serial · TCP · UDP · Modbus TCP"
                    color: "#a7f3d0"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }
            }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.preferredHeight: 62
            clip: true
            contentWidth: navigationRow.implicitWidth
            contentHeight: height
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.HorizontalFlick

            Row {
                id: navigationRow
                height: parent.height
                spacing: 12

                NavigationTab {
                    title: "Serial"
                    subtitle: "USB 串口维护"
                    selected: root.currentProtocolIndex === 0
                    onClicked: root.currentProtocolIndex = 0
                }

                NavigationTab {
                    title: "TCP"
                    subtitle: "自定义长连接"
                    selected: root.currentProtocolIndex === 1
                    onClicked: root.currentProtocolIndex = 1
                }

                NavigationTab {
                    title: "UDP"
                    subtitle: "局域网设备发现"
                    selected: root.currentProtocolIndex === 2
                    onClicked: root.currentProtocolIndex = 2
                }

                NavigationTab {
                    title: "Modbus TCP"
                    subtitle: "寄存器采集与控制"
                    selected: root.currentProtocolIndex === 3
                    onClicked: root.currentProtocolIndex = 3
                }

                NavigationTab {
                    title: "Monitor"
                    subtitle: "趋势 / 历史 / 报警"
                    selected: root.currentProtocolIndex === 4
                    onClicked: root.currentProtocolIndex = 4
                }

                NavigationTab {
                    title: "Device HMI"
                    subtitle: "ST7789 本地屏幕"
                    selected: root.currentProtocolIndex === 5
                    onClicked: root.currentProtocolIndex = 5
                }

                NavigationTab {
                    title: "Diagnostics"
                    subtitle: "链路诊断与恢复"
                    selected: root.currentProtocolIndex === 6
                    onClicked: root.currentProtocolIndex = 6
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            SerialDebugPage {
                anchors.fill: parent
                visible: root.currentProtocolIndex === 0
            }

            TcpControlPage {
                anchors.fill: parent
                visible: root.currentProtocolIndex === 1
            }

            UdpDiscoveryPage {
                anchors.fill: parent
                visible: root.currentProtocolIndex === 2
                onOpenTcpRequested: function(host, port) {
                    root.currentProtocolIndex = 1
                    TcpManager.connectToDevice(host, port)
                }

                onOpenModbusRequested: function(host, port, unitId) {
                    root.currentProtocolIndex = 3
                    ModbusTcpManager.connectToDevice(host, port, unitId)
                }
            }

            ModbusTcpPage {
                anchors.fill: parent
                visible: root.currentProtocolIndex === 3
            }

            MonitoringDashboardPage {
                anchors.fill: parent
                visible: root.currentProtocolIndex === 4
            }

            DeviceHmiPage {
                anchors.fill: parent
                visible: root.currentProtocolIndex === 5
            }

            CommunicationEngineeringPage {
                anchors.fill: parent
                visible: root.currentProtocolIndex === 6
            }
        }
    }
}
