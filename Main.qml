import QtQuick
import QtQuick.Window
import "Pages"

Window {
    width: 1360
    height: 900
    minimumWidth: 1120
    minimumHeight: 700
    visible: true
    title: qsTr("EdgeLink Monitor")
    color: "#07111f"

    ProtocolWorkspace {
        anchors.fill: parent
    }
}
