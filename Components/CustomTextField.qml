import QtQuick

Rectangle {
    id: root

    property alias text: editor.text
    property string placeholderText: ""
    property int maximumLength: 256
    property int echoMode: TextInput.Normal

    signal accepted()

    implicitWidth: 220
    implicitHeight: 44
    radius: 10
    color: root.enabled ? "#13243a" : "#101b2b"
    border.width: 1
    border.color: editor.activeFocus ? "#3b82f6" : "#2a3d57"
    opacity: root.enabled ? 1.0 : 0.72

    function clearText() {
        editor.clear()
    }

    function activateInput() {
        editor.forceActiveFocus()
    }

    Text {
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.right: parent.right
        anchors.rightMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        visible: editor.text.length === 0
        text: root.placeholderText
        color: "#64748b"
        font.pixelSize: 14
        elide: Text.ElideRight
    }

    TextInput {
        id: editor
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        color: root.enabled ? "#e2e8f0" : "#64748b"
        font.pixelSize: 14
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        enabled: root.enabled
        maximumLength: root.maximumLength
        echoMode: root.echoMode
        selectByMouse: true
        selectionColor: "#2563eb"
        selectedTextColor: "#f8fafc"
        onAccepted: root.accepted()
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.enabled
        hoverEnabled: false
        onPressed: function(mouse) {
            editor.forceActiveFocus()
            mouse.accepted = false
        }
    }
}
