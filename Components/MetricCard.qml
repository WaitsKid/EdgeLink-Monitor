import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    property string title: "指标"
    property string valueText: "--"
    property string unitText: ""
    property string captionText: "等待数据"
    property color accentColor: "#60a5fa"
    property bool available: false

    implicitHeight: 112
    radius: 14
    color: "#0f1c2e"
    border.width: 1
    border.color: root.available ? Qt.rgba(root.accentColor.r,
                                           root.accentColor.g,
                                           root.accentColor.b,
                                           0.58)
                                       : "#23344d"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 5

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: root.title
                color: "#94a3b8"
                font.pixelSize: 13
            }

            Item {
                Layout.fillWidth: true
            }

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: root.available ? root.accentColor : "#475569"
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 7

            Text {
                text: root.valueText
                color: root.available ? "#f8fafc" : "#64748b"
                font.pixelSize: 29
                font.weight: Font.Bold
            }

            Text {
                text: root.unitText
                visible: text.length > 0
                color: root.available ? root.accentColor : "#64748b"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 5
            }
        }

        Text {
            Layout.fillWidth: true
            text: root.captionText
            color: "#64748b"
            font.pixelSize: 12
            elide: Text.ElideRight
        }
    }
}
