import QtQuick
import QtQuick.Controls

// Says a stream is loading, so a held-up picture doesn't look frozen. It waits
// a moment first: a quick seek or a local file never shows it. The cursor
// blinks like the mark's, which costs two redraws a second, not sixty.
Card {
    id: buffering

    readonly property bool wanted: player.error === "" && (player.opening || player.buffering)
    property bool cursorOn: true

    onWantedChanged: {
        if (!wanted)
            visible = false;
    }

    visible: false
    implicitWidth: row.implicitWidth + 32
    implicitHeight: row.implicitHeight + 20

    Timer {
        interval: 500
        running: buffering.wanted
        onTriggered: {
            buffering.cursorOn = true;
            buffering.visible = true;
        }
    }
    Timer {
        interval: 530
        repeat: true
        running: buffering.visible
        onTriggered: buffering.cursorOn = !buffering.cursorOn
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 8

        Label {
            text: player.opening ? qsTr("Opening…")
                : player.bufferingPercent >= 0 ? qsTr("Buffering… %1%").arg(player.bufferingPercent)
                : qsTr("Buffering…")
            color: theme.stageForeground
            font.pixelSize: 14
            font.bold: true
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 8
            height: 15
            color: theme.accent
            opacity: buffering.cursorOn ? 1 : 0
        }
    }
}
