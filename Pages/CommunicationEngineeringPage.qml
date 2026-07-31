import QtQuick
import QtQuick.Layouts
import "../Components"

Item {
    id: root

    function formatBytes(value) {
        if (value < 1024)
            return value + " B"
        if (value < 1024 * 1024)
            return (value / 1024).toFixed(1) + " KB"
        return (value / 1024 / 1024).toFixed(2) + " MB"
    }

    function appendLog(direction, message) {
        engineeringLog.append({
            "timeText": Qt.formatTime(new Date(), "HH:mm:ss.zzz"),
            "directionText": direction,
            "messageText": message
        })

        if (engineeringLog.count > 240)
            engineeringLog.remove(0, engineeringLog.count - 240)

        logView.positionViewAtEnd()
    }

    Connections {
        target: TcpManager

        function onLogMessage(direction, message) {
            root.appendLog(direction, message)
        }
    }

    ListModel {
        id: engineeringLog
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
            spacing: 14

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: headerLayout.implicitHeight + 32
                radius: 16
                color: "#0f1c2e"
                border.width: 1
                border.color: TcpManager.connected
                              ? "#1f6f55"
                              : TcpManager.reconnectScheduled || TcpManager.connecting
                                ? "#8a5a22"
                                : "#23344d"

                RowLayout {
                    id: headerLayout
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 14

                    ColumnLayout {
                        spacing: 4

                        Text {
                            text: "链路诊断"
                            color: "#f8fafc"
                            font.pixelSize: 20
                            font.weight: Font.Bold
                        }

                        Text {
                            text: "自动重连 · 请求队列 · 响应匹配 · 异常恢复"
                            color: "#94a3b8"
                            font.pixelSize: 13
                        }
                    }

                    Item { Layout.fillWidth: true }

                    ColumnLayout {
                        Layout.preferredWidth: 230
                        spacing: 3

                        Text {
                            Layout.fillWidth: true
                            text: TcpManager.connectionHealth
                            color: TcpManager.connected
                                   ? "#86efac"
                                   : TcpManager.reconnectScheduled || TcpManager.connecting
                                     ? "#fdba74"
                                     : "#94a3b8"
                            font.pixelSize: 17
                            font.weight: Font.Bold
                            horizontalAlignment: Text.AlignRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: TcpManager.host.length > 0
                                  ? TcpManager.host + ":" + TcpManager.port
                                  : "尚未保存 TCP 端点"
                            color: "#64748b"
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignRight
                        }
                    }

                    PrimaryButton {
                        text: TcpManager.autoReconnectEnabled
                              ? "自动重连：开"
                              : "自动重连：关"
                        normalColor: TcpManager.autoReconnectEnabled
                                     ? "#0f766e"
                                     : "#475569"
                        pressedColor: TcpManager.autoReconnectEnabled
                                      ? "#115e59"
                                      : "#334155"
                        onClicked: TcpManager.autoReconnectEnabled =
                                       !TcpManager.autoReconnectEnabled
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                MetricCard {
                    Layout.fillWidth: true
                    title: "连接状态"
                    valueText: TcpManager.connectionHealth
                    unitText: ""
                    captionText: TcpManager.reconnectScheduled
                                 ? "第 " + TcpManager.reconnectAttempt
                                   + " 次重连，剩余 "
                                   + Math.ceil(TcpManager.reconnectRemainingMs / 1000)
                                   + " 秒"
                                 : TcpManager.connected
                                   ? "最近心跳 " + TcpManager.lastHeartbeatAt
                                   : "等待建立 TCP 会话"
                    accentColor: TcpManager.connected ? "#34d399" : "#fb923c"
                    available: TcpManager.connected
                               || TcpManager.connecting
                               || TcpManager.reconnectScheduled
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "请求队列"
                    valueText: String(TcpManager.commandQueueDepth)
                    unitText: "项"
                    captionText: TcpManager.pendingSequence > 0
                                 ? "在途 REQ #" + TcpManager.pendingSequence
                                   + " · " + TcpManager.pendingCommand
                                 : "当前没有在途请求"
                    accentColor: "#60a5fa"
                    available: TcpManager.commandQueueDepth > 0
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "TCP 往返"
                    valueText: TcpManager.roundTripMs >= 0
                               ? String(TcpManager.roundTripMs)
                               : "--"
                    unitText: "ms"
                    captionText: "由队列化 PING / PONG 计算"
                    accentColor: "#a78bfa"
                    available: TcpManager.roundTripMs >= 0
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "恢复次数"
                    valueText: String(TcpManager.reconnectCount)
                    unitText: "次"
                    captionText: TcpManager.reconnectAttempt > 0
                                 ? "当前尝试 " + TcpManager.reconnectAttempt
                                 : "指数退避上限 15 秒"
                    accentColor: "#f59e0b"
                    available: TcpManager.reconnectCount > 0
                               || TcpManager.reconnectAttempt > 0
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                MetricCard {
                    Layout.fillWidth: true
                    title: "发送流量"
                    valueText: root.formatBytes(TcpManager.bytesSent)
                    unitText: ""
                    captionText: TcpManager.linesSent + " 条协议行"
                    accentColor: "#38bdf8"
                    available: TcpManager.bytesSent > 0
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "接收流量"
                    valueText: root.formatBytes(TcpManager.bytesReceived)
                    unitText: ""
                    captionText: TcpManager.linesReceived + " 条协议行"
                    accentColor: "#2dd4bf"
                    available: TcpManager.bytesReceived > 0
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "请求完成"
                    valueText: String(TcpManager.completedRequestCount)
                    unitText: "项"
                    captionText: "失败 " + TcpManager.failedRequestCount
                                 + " · 重试 " + TcpManager.retryCount
                    accentColor: "#4ade80"
                    available: TcpManager.completedRequestCount > 0
                }

                MetricCard {
                    Layout.fillWidth: true
                    title: "异常统计"
                    valueText: String(TcpManager.timeoutCount
                                      + TcpManager.socketErrorCount
                                      + TcpManager.protocolErrorCount)
                    unitText: "项"
                    captionText: "超时 " + TcpManager.timeoutCount
                                 + " · Socket " + TcpManager.socketErrorCount
                                 + " · 协议 " + TcpManager.protocolErrorCount
                    accentColor: "#fb7185"
                    available: TcpManager.timeoutCount > 0
                               || TcpManager.socketErrorCount > 0
                               || TcpManager.protocolErrorCount > 0
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 2
                    implicitHeight: queueControl.implicitHeight + 32
                    radius: 16
                    color: "#0f1c2e"
                    border.width: 1
                    border.color: "#23344d"

                    ColumnLayout {
                        id: queueControl
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Text {
                            text: "请求队列"
                            color: "#f8fafc"
                            font.pixelSize: 17
                            font.weight: Font.Bold
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "请求按序发送，并根据响应前缀完成匹配。"
                            color: "#94a3b8"
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "批量请求"
                                enabled: TcpManager.connected
                                onClicked: {
                                    TcpManager.requestPing()
                                    TcpManager.requestStatus()
                                    TcpManager.requestSensorReading()
                                    TcpManager.requestRelayStatus()
                                }
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "单次 PING"
                                normalColor: "#0f766e"
                                pressedColor: "#115e59"
                                enabled: TcpManager.connected
                                onClicked: TcpManager.requestPing()
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "查询状态"
                                normalColor: "#334155"
                                pressedColor: "#293548"
                                enabled: TcpManager.connected
                                onClicked: TcpManager.requestStatus()
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "重复响应过滤：" + TcpManager.duplicateLineCount
                                  + " 条 · 当前在途："
                                  + (TcpManager.pendingSequence > 0
                                     ? "REQ #" + TcpManager.pendingSequence
                                       + " " + TcpManager.pendingCommand
                                     : "无")
                            color: "#64748b"
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: faultControl.implicitHeight + 32
                    radius: 16
                    color: "#0f1c2e"
                    border.width: 1
                    border.color: "#4a2938"

                    ColumnLayout {
                        id: faultControl
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        Text {
                            text: "连接恢复"
                            color: "#f8fafc"
                            font.pixelSize: 17
                            font.weight: Font.Bold
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "断开当前 TCP 会话，用于检查自动重连。"
                            color: "#94a3b8"
                            font.pixelSize: 13
                            wrapMode: Text.WordWrap
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "断开连接"
                                normalColor: "#be123c"
                                pressedColor: "#9f1239"
                                enabled: TcpManager.connected
                                onClicked: TcpManager.simulateConnectionDrop()
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "模拟心跳超时"
                                normalColor: "#b45309"
                                pressedColor: "#92400e"
                                enabled: TcpManager.connected
                                onClicked: TcpManager.simulateHeartbeatTimeout()
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "重新连接"
                                normalColor: "#2563eb"
                                pressedColor: "#1d4ed8"
                                enabled: TcpManager.host.length > 0
                                         && !TcpManager.connected
                                         && !TcpManager.connecting
                                onClicked: TcpManager.reconnectNow()
                            }

                            PrimaryButton {
                                Layout.fillWidth: true
                                text: "清空统计"
                                normalColor: "#334155"
                                pressedColor: "#293548"
                                onClicked: TcpManager.resetEngineeringStatistics()
                            }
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
                            text: "通信事件"
                            color: "#f8fafc"
                            font.pixelSize: 16
                            font.weight: Font.Bold
                        }

                        Item { Layout.fillWidth: true }

                        Text {
                            text: engineeringLog.count + " 条"
                            color: "#64748b"
                            font.pixelSize: 12
                        }

                        PrimaryButton {
                            text: "清空日志"
                            normalColor: "#334155"
                            pressedColor: "#293548"
                            onClicked: engineeringLog.clear()
                        }
                    }

                    ListView {
                        id: logView
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: engineeringLog

                        delegate: RowLayout {
                            required property string timeText
                            required property string directionText
                            required property string messageText

                            width: logView.width
                            spacing: 10

                            Text {
                                Layout.preferredWidth: 92
                                text: timeText
                                color: "#475569"
                                font.pixelSize: 11
                                font.family: "Consolas"
                            }

                            Text {
                                Layout.preferredWidth: 70
                                text: directionText
                                color: directionText === "ERROR" || directionText === "FAULT"
                                       ? "#fb7185"
                                       : directionText === "RECOVER" || directionText === "RETRY"
                                         ? "#fdba74"
                                         : directionText === "MATCH"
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
                implicitHeight: 4
            }
        }
    }
}
