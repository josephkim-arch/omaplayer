import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import "Format.js" as Format

// A recent file on the start screen: its name, and how far in it stopped when
// opening it picks up from there.
Rectangle {
    id: recent

    required property var modelData
    readonly property color ink: theme.stageForeground
    readonly property real position: modelData.position || 0
    readonly property real duration: modelData.duration || 0
    readonly property bool started: settings.values["playback/resume"] === true && position > 1 && duration > 0

    signal picked(string path)

    implicitWidth: 330
    implicitHeight: 46
    radius: Math.min(6, theme.radius)
    color: mouse.containsMouse || removeMouse.containsMouse ? Qt.rgba(ink.r, ink.g, ink.b, 0.07) : "transparent"

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: recent.picked(recent.modelData.path)
    }

    Label {
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.right: remove.visible ? remove.left : parent.right
        anchors.rightMargin: 10
        y: 8
        text: recent.modelData.title || Format.fileName(recent.modelData.path)
        horizontalAlignment: Text.AlignLeft
        color: theme.stageForeground
        font.pixelSize: 12
        elide: Text.ElideMiddle
        textFormat: Text.PlainText
    }

    Rectangle {
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.right: clock.left
        anchors.rightMargin: 10
        anchors.verticalCenter: clock.verticalCenter
        visible: recent.started
        height: 3
        radius: Math.min(height / 2, theme.radius)
        color: Qt.rgba(recent.ink.r, recent.ink.g, recent.ink.b, 0.18)

        Rectangle {
            width: parent.width * Math.min(1, recent.position / recent.duration)
            height: parent.height
            radius: parent.radius
            color: theme.accent
        }
    }
    // Where it stopped, or how long it is when it starts from the top.
    Label {
        id: clock
        x: recent.started !== recent.LayoutMirroring.enabled ? parent.width - width - 10 : 10
        y: 26
        text: recent.started ? Format.time(recent.position) + " / " + Format.time(recent.duration)
            : recent.duration > 0 ? Format.time(recent.duration) : ""
        color: theme.stageMuted
        font.pixelSize: 10
    }

    IconImage {
        id: remove
        anchors.right: parent.right
        anchors.rightMargin: 10
        y: 9
        visible: mouse.containsMouse || removeMouse.containsMouse
        source: "qrc:/icons/close.svg"
        sourceSize: Qt.size(13, 13)
        color: removeMouse.containsMouse ? theme.stageForeground : theme.stageMuted

        MouseArea {
            id: removeMouse
            anchors.fill: parent
            anchors.margins: -6
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: settings.forgetRecent(recent.modelData.path)
        }
    }
}
