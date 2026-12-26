import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Format.js" as Format

// The bar: the timeline across the top, transport on the left, the
// clock beside it, and sound, screen, and the menu on the right. Docked under
// the video in a window; floating over it in fullscreen.
Item {
    id: bar

    property bool floating: false
    property bool fullscreen: false
    property bool playlistOpen: false
    readonly property bool showRemaining: settings.values["interface/remaining"] === true
    readonly property bool hovered: hover.hovered
    readonly property color ink: theme.stageForeground

    // What steps aside when the bar gets narrow, in this order. Play, the
    // clock, fullscreen, and the menu always stay, and the menu has the rest.
    // Widths are the ones things want, shown or not, so hiding one never
    // changes the answer.
    readonly property var stepAside: {
        var gap = controls.spacing;
        var button = playButton.implicitWidth + gap;
        var chip = function (index) {
            var item = chips.count > index ? chips.itemAt(index) : null;
            return item && item.modelData.shown ? item.implicitWidth + 8 + gap : 0;
        };
        var order = [
            ["volumeNumber", 30 + 6 + gap], ["open", button], ["stop", button], ["volumeBar", 88 + gap],
            ["total", total.implicitWidth], ["sleep", chip(3)], ["audioDelay", chip(2)], ["subDelay", chip(1)], ["speed", chip(0)],
            ["neighbours", 2 * button], ["playlist", button], ["mute", button]
        ];
        // The ones that stay, and some air between the two sides.
        var wanted = 3 * button + 12 + elapsed.implicitWidth + gap + 12;
        order.forEach(function (part) { wanted += part[1]; });
        var hidden = {};
        for (var i = 0; i < order.length && wanted > controls.width; ++i) {
            hidden[order[i][0]] = true;
            wanted -= order[i][1];
        }
        return hidden;
    }

    signal menuRequested(Item source)

    implicitHeight: 64

    Material.theme: Material.Dark
    Material.foreground: theme.stageForeground
    Material.accent: theme.accent

    HoverHandler {
        id: hover
    }

    // Swallows clicks so they don't reach the video underneath.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: (wheel) => wheel.accepted = true
    }

    Rectangle {
        anchors.fill: parent
        color: theme.stage
        opacity: bar.floating ? 0.9 : 1
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        color: Qt.rgba(bar.ink.r, bar.ink.g, bar.ink.b, 0.08)
    }

    SeekBar {
        id: seekBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        anchors.topMargin: 4
    }

    RowLayout {
        id: controls
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        anchors.bottomMargin: 4
        height: 36
        spacing: 2

        BarButton {
            id: playButton
            iconName: player.paused || player.idle ? "play" : "pause"
            actionId: "play-pause"
        }
        BarButton {
            visible: !bar.stepAside.stop
            iconName: "stop"
            actionId: "stop"
        }
        BarButton {
            visible: !bar.stepAside.neighbours
            iconName: "previous"
            actionId: "previous-file"
        }
        BarButton {
            visible: !bar.stepAside.neighbours
            iconName: "next"
            actionId: "next-file"
        }
        BarButton {
            visible: !bar.stepAside.open
            iconName: "open"
            actionId: "open-file"
        }

        // Elapsed and total; a click swaps elapsed for remaining.
        Row {
            Layout.leftMargin: 12
            spacing: 0

            Label {
                id: elapsed
                text: bar.showRemaining && player.duration > 0
                      ? "-" + Format.time(player.duration - player.position)
                      : Format.time(player.position)
                color: player.idle ? theme.stageMuted : theme.stageForeground
                font.pixelSize: 13
                font.features: { "tnum": 1 }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: settings.set("interface/remaining", !bar.showRemaining)
                }
            }
            Label {
                id: total
                visible: !bar.stepAside.total
                text: " / " + Format.time(player.duration)
                color: theme.stageMuted
                font.pixelSize: 13
                font.features: { "tnum": 1 }
            }
        }

        // Only what's off its default shows here, and a click puts it back.
        Repeater {
            id: chips
            model: [
                { name: "speed", shown: Math.abs(player.speed - 1) > 0.001, text: Number(player.speed).toLocaleString(Qt.locale(), 'f', 2) + "×", action: "speed-reset" },
                { name: "subDelay", shown: Math.abs(player.subDelay) > 0.001, text: qsTr("sub %1 s").arg((player.subDelay > 0 ? "+" : "") + Number(player.subDelay).toLocaleString(Qt.locale(), 'f', 1)), action: "sub-sync-reset" },
                { name: "audioDelay", shown: Math.abs(player.audioDelay) > 0.001, text: qsTr("audio %1 s").arg((player.audioDelay > 0 ? "+" : "") + Number(player.audioDelay).toLocaleString(Qt.locale(), 'f', 2)), action: "audio-sync-reset" },
                { name: "sleep", shown: player.sleepTimer !== 0, text: player.sleepTimer < 0 ? qsTr("sleep at the end") : qsTr("sleep %1 min").arg(player.sleepLeft), action: "" },
            ]
            delegate: Rectangle {
                required property var modelData
                visible: modelData.shown && !bar.stepAside[modelData.name]
                Layout.leftMargin: 8
                implicitWidth: chipText.implicitWidth + 12
                implicitHeight: 20
                radius: Math.min(3, theme.radius)
                color: "transparent"
                border.width: 1
                border.color: theme.accent

                Label {
                    id: chipText
                    anchors.centerIn: parent
                    text: modelData.text
                    color: theme.accent
                    font.pixelSize: 11
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: modelData.name === "sleep" ? player.setSleepTimer(0) : actions.trigger(modelData.action)
                }
            }
        }

        Item {
            Layout.fillWidth: true
        }

        BarButton {
            visible: !bar.stepAside.mute
            iconName: player.muted ? "volume-muted" : "volume"
            actionId: "mute"
            lit: player.muted
        }
        VolumeBar {
            visible: !bar.stepAside.volumeBar
            Layout.preferredWidth: 88
        }
        Label {
            visible: !bar.stepAside.volumeNumber
            Layout.preferredWidth: 30
            Layout.leftMargin: 6
            text: Math.round(player.volume)
            color: theme.stageMuted
            font.pixelSize: 12
            font.features: { "tnum": 1 }
        }
        BarButton {
            visible: !bar.stepAside.playlist
            iconName: "playlist"
            actionId: "playlist"
            lit: bar.playlistOpen
        }
        BarButton {
            iconName: bar.fullscreen ? "fullscreen-exit" : "fullscreen"
            actionId: "fullscreen"
        }
        BarButton {
            id: menuButton
            iconName: "menu"
            tip: qsTr("Menu")
            onClicked: bar.menuRequested(menuButton)
        }
    }
}
