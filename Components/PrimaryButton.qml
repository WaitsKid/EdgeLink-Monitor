import QtQuick

Rectangle {
    id: root

    property string text: "按钮"
    property color normalColor: "#2563eb"
    property color pressedColor: Qt.darker(normalColor, 1.12)
    property color disabledColor: "#334155"
    property color textColor: "#f8fafc"
    property color disabledTextColor: "#94a3b8"

    signal clicked()

    implicitWidth: 118
    implicitHeight: 42
    radius: 10
    color: !root.enabled
           ? root.disabledColor
           : pointer.pressed
             ? root.pressedColor
             : root.normalColor
    opacity: root.enabled ? 1.0 : 0.72

    Text {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        text: root.text
        color: root.enabled ? root.textColor : root.disabledTextColor
        font.pixelSize: 14
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    MouseArea {
        id: pointer
        anchors.fill: parent
        enabled: root.enabled
        hoverEnabled: false
        onClicked: root.clicked()
    }
}
