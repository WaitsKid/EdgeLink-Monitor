import QtQuick

Rectangle {
    id: root

    property string title: "Serial"
    property string subtitle: "本地串口"
    property bool selected: false

    signal clicked()

    implicitWidth: 176
    implicitHeight: 62
    radius: 12
    color: root.selected
           ? "#18365b"
           : pointer.pressed
             ? "#12263e"
             : "#0f1c2e"
    border.width: 1
    border.color: root.selected ? "#3b82f6" : "#23344d"

    Column {
        anchors.left: parent.left
        anchors.leftMargin: 16
        anchors.right: parent.right
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 3

        Text {
            width: parent.width
            text: root.title
            color: root.selected ? "#dbeafe" : "#e2e8f0"
            font.pixelSize: 15
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            text: root.subtitle
            color: root.selected ? "#93c5fd" : "#64748b"
            font.pixelSize: 12
            elide: Text.ElideRight
        }
    }

    MouseArea {
        id: pointer
        anchors.fill: parent
        hoverEnabled: false
        onClicked: root.clicked()
    }
}
