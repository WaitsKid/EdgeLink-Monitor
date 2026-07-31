import QtQuick

Item {
    id: root

    property var model: []
    property int currentIndex: -1
    readonly property string currentText: {
        if (currentIndex < 0 || !model || currentIndex >= model.length)
            return ""

        return String(model[currentIndex])
    }
    property string emptyText: "暂无选项"
    property bool expanded: false
    property int itemHeight: 40

    signal activated(int index, string text)

    implicitWidth: 180
    implicitHeight: 42
    z: expanded ? 1000 : 0

    function normalizeCurrentIndex() {
        if (!model || model.length === 0) {
            currentIndex = -1
            expanded = false
            return
        }

        if (currentIndex < 0 || currentIndex >= model.length)
            currentIndex = 0
    }

    onModelChanged: normalizeCurrentIndex()
    onEnabledChanged: {
        if (!enabled)
            expanded = false

        arrow.requestPaint()
    }
    Component.onCompleted: normalizeCurrentIndex()

    Rectangle {
        id: fieldBackground
        anchors.fill: parent
        radius: 10
        color: root.enabled ? "#13243a" : "#101b2b"
        border.width: 1
        border.color: root.expanded ? "#3b82f6" : "#2a3d57"

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 14
            anchors.right: arrow.left
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: root.currentText.length > 0 ? root.currentText : root.emptyText
            color: root.currentText.length > 0 ? "#e2e8f0" : "#64748b"
            font.pixelSize: 14
            elide: Text.ElideRight
        }

        Canvas {
            id: arrow
            width: 14
            height: 8
            anchors.right: parent.right
            anchors.rightMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            rotation: root.expanded ? 180 : 0

            onPaint: {
                const context = getContext("2d")
                context.clearRect(0, 0, width, height)
                context.beginPath()
                context.moveTo(1, 1)
                context.lineTo(width / 2, height - 1)
                context.lineTo(width - 1, 1)
                context.lineWidth = 2
                context.strokeStyle = root.enabled ? "#94a3b8" : "#475569"
                context.stroke()
            }
        }

        MouseArea {
            anchors.fill: parent
            enabled: root.enabled && root.model && root.model.length > 0
            hoverEnabled: false
            onClicked: root.expanded = !root.expanded
        }
    }

    Rectangle {
        id: popupPanel
        anchors.top: parent.bottom
        anchors.topMargin: 6
        width: parent.width
        height: Math.min(200, optionList.contentHeight + 8)
        visible: root.expanded
        radius: 10
        color: "#102036"
        border.width: 1
        border.color: "#2a3d57"
        clip: true
        z: 20

        ListView {
            id: optionList
            anchors.fill: parent
            anchors.margins: 4
            model: root.model
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            delegate: Rectangle {
                required property var modelData
                required property int index

                width: optionList.width
                height: root.itemHeight
                radius: 7
                color: index === root.currentIndex ? "#1e3a5f" : "transparent"

                Text {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    text: String(modelData)
                    color: index === root.currentIndex ? "#bfdbfe" : "#dbeafe"
                    font.pixelSize: 14
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: false
                    onClicked: {
                        root.currentIndex = index
                        root.expanded = false
                        root.activated(index, String(modelData))
                    }
                }
            }
        }

        Rectangle {
            width: 4
            radius: 2
            color: "#4b6483"
            visible: optionList.contentHeight > optionList.height
            height: Math.max(24,
                             optionList.height * optionList.visibleArea.heightRatio)
            x: popupPanel.width - width - 3
            y: 4 + (popupPanel.height - height - 8)
               * optionList.visibleArea.yPosition
        }
    }
}
