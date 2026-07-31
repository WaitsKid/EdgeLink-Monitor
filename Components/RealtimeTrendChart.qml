import QtQuick
import QtQuick.Layouts
import QtCharts

Rectangle {
    id: root

    property int windowMinutes: 5
    property bool paused: false
    property double frozenEndMs: Date.now()
    property bool tooltipVisible: false
    property string tooltipTitle: ""
    property string tooltipValue: ""
    property string tooltipTime: ""
    property real tooltipX: 0
    property real tooltipY: 0

    implicitHeight: 430
    radius: 16
    color: "#0f1c2e"
    border.width: 1
    border.color: "#23344d"
    clip: true

    function temperatureAxisMinimum() {
        if (TelemetryManager.chartPointCount === 0)
            return 0
        const lowest = Math.min(TelemetryManager.temperatureMinimum,
                                TelemetryManager.temperatureHighThreshold)
        return Math.floor(lowest - 2)
    }

    function temperatureAxisMaximum() {
        if (TelemetryManager.chartPointCount === 0)
            return 50
        const highest = Math.max(TelemetryManager.temperatureMaximum,
                                 TelemetryManager.temperatureHighThreshold)
        return Math.ceil(highest + 2)
    }

    function humidityAxisMinimum() {
        if (TelemetryManager.chartPointCount === 0)
            return 0
        const lowest = Math.min(TelemetryManager.humidityMinimum,
                                TelemetryManager.humidityHighThreshold)
        return Math.max(0, Math.floor(lowest - 5))
    }

    function humidityAxisMaximum() {
        if (TelemetryManager.chartPointCount === 0)
            return 100
        const highest = Math.max(TelemetryManager.humidityMaximum,
                                 TelemetryManager.humidityHighThreshold)
        return Math.min(100, Math.ceil(highest + 5))
    }

    function refreshTimeAxis() {
        const endMs = root.paused ? root.frozenEndMs : Date.now()
        if (!root.paused)
            root.frozenEndMs = endMs

        timeAxis.min = new Date(endMs - root.windowMinutes * 60 * 1000)
        timeAxis.max = new Date(endMs)
        root.refreshThresholdSeries()
    }

    function setPausedState(value) {
        if (value && !root.paused)
            root.frozenEndMs = Date.now()
        root.paused = value
        root.refreshTimeAxis()
    }

    function refreshThresholdSeries() {
        if (!timeAxis.min || !timeAxis.max)
            return

        const startMs = timeAxis.min.getTime()
        const endMs = timeAxis.max.getTime()

        temperatureThresholdSeries.clear()
        temperatureThresholdSeries.append(startMs,
                                          TelemetryManager.temperatureHighThreshold)
        temperatureThresholdSeries.append(endMs,
                                          TelemetryManager.temperatureHighThreshold)

        humidityThresholdSeries.clear()
        humidityThresholdSeries.append(startMs,
                                       TelemetryManager.humidityHighThreshold)
        humidityThresholdSeries.append(endMs,
                                       TelemetryManager.humidityHighThreshold)
    }

    function showTooltip(title, point, state, series, unit) {
        if (!state) {
            root.tooltipVisible = false
            return
        }

        const chartPosition = chart.mapToPosition(point, series)
        root.tooltipTitle = title
        root.tooltipValue = Number(point.y).toFixed(1) + " " + unit
        root.tooltipTime = Qt.formatDateTime(new Date(point.x), "HH:mm:ss")
        root.tooltipX = Math.max(10,
                                Math.min(root.width - tooltip.width - 10,
                                         chart.x + chartPosition.x + 12))
        root.tooltipY = Math.max(10,
                                Math.min(root.height - tooltip.height - 10,
                                         chart.y + chartPosition.y - tooltip.height - 10))
        root.tooltipVisible = true
    }

    onWindowMinutesChanged: refreshTimeAxis()
    onPausedChanged: refreshTimeAxis()

    Component.onCompleted: refreshTimeAxis()

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && !root.paused
        onTriggered: root.refreshTimeAxis()
    }

    Connections {
        target: TelemetryManager

        function onCurrentSampleChanged() {
            if (!root.paused)
                root.refreshTimeAxis()
        }

        function onThresholdsChanged() {
            root.refreshThresholdSeries()
        }
    }

    ChartView {
        id: chart
        anchors.fill: parent
        anchors.margins: 10
        antialiasing: true
        backgroundColor: "transparent"
        plotAreaColor: "#0b1727"
        dropShadowEnabled: false
        animationOptions: ChartView.NoAnimation
        legend.visible: true
        legend.alignment: Qt.AlignTop

        DateTimeAxis {
            id: timeAxis
            format: root.windowMinutes <= 5 ? "HH:mm:ss" : "HH:mm"
            tickCount: root.windowMinutes <= 5 ? 7 : 9
            titleText: "采样时间"
            labelsColor: "#94a3b8"
            gridLineColor: "#20324a"
            minorGridLineColor: "#17263a"
        }

        ValueAxis {
            id: temperatureAxis
            min: root.temperatureAxisMinimum()
            max: root.temperatureAxisMaximum()
            tickCount: 6
            labelFormat: "%.1f"
            titleText: "温度 °C"
            labelsColor: "#7dd3fc"
            gridLineColor: "#20324a"
            minorGridLineColor: "#17263a"
        }

        ValueAxis {
            id: humidityAxis
            min: root.humidityAxisMinimum()
            max: root.humidityAxisMaximum()
            tickCount: 6
            labelFormat: "%.0f"
            titleText: "湿度 %RH"
            labelsColor: "#6ee7b7"
            gridVisible: false
        }

        SplineSeries {
            id: temperatureSeries
            name: "温度"
            axisX: timeAxis
            axisY: temperatureAxis
            color: "#38bdf8"
            width: 2.6
            pointsVisible: TelemetryManager.chartPointCount <= 30
            onHovered: function(point, state) {
                root.showTooltip("温度", point, state,
                                 temperatureSeries, "°C")
            }
        }

        VXYModelMapper {
            model: TelemetryManager.chartModel
            series: temperatureSeries
            xColumn: 0
            yColumn: 1
        }

        SplineSeries {
            id: humiditySeries
            name: "湿度"
            axisX: timeAxis
            axisYRight: humidityAxis
            color: "#34d399"
            width: 2.6
            pointsVisible: TelemetryManager.chartPointCount <= 30
            onHovered: function(point, state) {
                root.showTooltip("湿度", point, state,
                                 humiditySeries, "%RH")
            }
        }

        VXYModelMapper {
            model: TelemetryManager.chartModel
            series: humiditySeries
            xColumn: 0
            yColumn: 2
        }

        LineSeries {
            id: temperatureThresholdSeries
            name: "温度上限"
            axisX: timeAxis
            axisY: temperatureAxis
            color: "#f59e0b"
            width: 1.2
        }

        LineSeries {
            id: humidityThresholdSeries
            name: "湿度上限"
            axisX: timeAxis
            axisYRight: humidityAxis
            color: "#fb7185"
            width: 1.2
        }
    }

    Rectangle {
        id: tooltip
        visible: root.tooltipVisible
        x: root.tooltipX
        y: root.tooltipY
        width: Math.max(138, tooltipContent.implicitWidth + 24)
        height: 66
        radius: 9
        color: "#172a43"
        border.width: 1
        border.color: "#3b82f6"
        z: 20

        Column {
            id: tooltipContent
            anchors.centerIn: parent
            spacing: 3

            Text {
                text: root.tooltipTitle + " · " + root.tooltipTime
                color: "#94a3b8"
                font.pixelSize: 11
            }

            Text {
                text: root.tooltipValue
                color: "#f8fafc"
                font.pixelSize: 15
                font.weight: Font.Bold
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 18
        anchors.bottomMargin: 14
        width: statusText.implicitWidth + 20
        height: 28
        radius: 14
        color: root.paused ? "#422006" : "#123c34"
        border.width: 1
        border.color: root.paused ? "#d97706" : "#2dd4bf"
        z: 10

        Text {
            id: statusText
            anchors.centerIn: parent
            text: root.paused ? "画面已暂停 · 采集仍继续" : "实时追踪"
            color: root.paused ? "#fed7aa" : "#99f6e4"
            font.pixelSize: 11
            font.weight: Font.DemiBold
        }
    }
}
