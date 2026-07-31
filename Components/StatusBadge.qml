import QtQuick

Rectangle {
    id: root

    property bool online: false
    property string onlineText: "设备在线"
    property string offlineText: "设备离线"

    implicitWidth: statusText.implicitWidth + 42
    implicitHeight: 34
    radius: 17
    color: online ? "#123c34" : "#3f2630"
    border.width: 1
    border.color: online ? "#2dd4bf" : "#fb7185"

    Row {
        anchors.centerIn: parent
        spacing: 9

        Rectangle {
            width: 9
            height: 9
            radius: 4.5
            anchors.verticalCenter: parent.verticalCenter
            color: root.online ? "#2dd4bf" : "#fb7185"
        }

        Text {
            id: statusText
            text: root.online ? root.onlineText : root.offlineText
            color: root.online ? "#99f6e4" : "#fecdd3"
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }
    }
}
