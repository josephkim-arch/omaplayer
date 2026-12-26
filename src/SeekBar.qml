import QtQuick
import QtQuick.Controls
import QtQuick.Window
import "Format.js" as Format

// The timeline. Dragging scrubs on keyframes for speed and lands exactly on
// release; the wheel steps like the arrow keys.
Item {
    id: bar

    readonly property real duration: player.duration
    readonly property bool usable: !player.idle && player.seekable && duration > 0
    readonly property bool active: usable && (mouse.containsMouse || mouse.pressed)
    // 0 at rest, 1 under the pointer: the track thickens and the playhead
    // grows as it goes between them.
    property real grow: active ? 1 : 0
    property real target: 0
    // Shows the target until mpv has caught up, so the playhead never jumps back.
    property bool holding: false
    readonly property real shown: holding ? target : player.position
    readonly property real fraction: duration > 0 ? Math.max(0, Math.min(1, shown / duration)) : 0
    readonly property color ink: theme.stageForeground
    readonly property var chapters: player.chapters

    // The chapter at a moment, for the hover label.
    function chapterAt(seconds) {
        var title = "";
        chapters.forEach(function (chapter) {
            if (chapter.time <= seconds)
                title = chapter.title || "";
        });
        return title;
    }

    // Where a moment sits along the track.
    function xAt(seconds) {
        return duration > 0 ? track.width * Math.max(0, Math.min(1, seconds / duration)) : 0;
    }

    implicitHeight: 22

    Behavior on grow {
        NumberAnimation { duration: 110; easing.type: Easing.OutCubic }
    }

    Rectangle {
        id: track
        anchors.left: parent.left
        anchors.right: parent.right
        // On whole pixels at both ends, so it's sharp whenever it's still.
        y: Math.floor((bar.height - 3) / 2) - bar.grow
        height: 3 + 3 * bar.grow
        radius: Math.min(height / 2, theme.radius)
        color: Qt.rgba(bar.ink.r, bar.ink.g, bar.ink.b, 0.18)

        // How far a stream has been read ahead.
        Rectangle {
            visible: bar.usable && player.buffered > bar.shown
            width: bar.usable ? parent.width * Math.min(1, player.buffered / bar.duration) : 0
            height: parent.height
            radius: parent.radius
            color: Qt.rgba(bar.ink.r, bar.ink.g, bar.ink.b, 0.25)
        }

        // The stretch A-B repeat plays over and over.
        Rectangle {
            readonly property color tint: theme.accent
            visible: bar.usable && player.loopStart >= 0 && player.loopEnd > player.loopStart
            x: bar.xAt(player.loopStart)
            width: bar.xAt(player.loopEnd) - x
            height: parent.height + 10
            y: (parent.height - height) / 2
            color: Qt.rgba(tint.r, tint.g, tint.b, 0.25)
        }

        Rectangle {
            width: parent.width * bar.fraction
            height: parent.height
            radius: parent.radius
            color: theme.accent
        }

        // Where each chapter starts, as the Windows players mark them.
        Repeater {
            model: bar.duration > 0 ? bar.chapters.filter(function (chapter) { return chapter.time > 0; }) : []
            delegate: Rectangle {
                required property var modelData
                x: track.width * modelData.time / bar.duration - width / 2
                y: (parent.height - height) / 2
                width: 2
                height: track.height + 6
                color: Qt.rgba(bar.ink.r, bar.ink.g, bar.ink.b, 0.75)
            }
        }

        // Its ends, drawn as the brackets on the keys that set them.
        Repeater {
            model: 2
            delegate: Item {
                id: bracket

                required property int index
                readonly property bool opening: index === 0
                readonly property real at: opening ? player.loopStart : player.loopEnd

                visible: bar.usable && at >= 0 && at <= bar.duration
                x: bar.xAt(at) - (opening ? 0 : width)
                y: (parent.height - height) / 2
                width: 5
                height: track.height + 12

                Rectangle {
                    x: bracket.opening ? 0 : parent.width - width
                    width: 2
                    height: parent.height
                    color: theme.accent
                }
                Rectangle {
                    width: parent.width
                    height: 2
                    color: theme.accent
                }
                Rectangle {
                    y: parent.height - height
                    width: parent.width
                    height: 2
                    color: theme.accent
                }
            }
        }
    }

    Rectangle {
        visible: bar.grow > 0
        scale: bar.grow
        width: 13
        height: 13
        radius: width / 2
        x: track.width * bar.fraction - width / 2
        y: track.y + (track.height - height) / 2
        color: theme.accent
    }

    // What's under the pointer: the picture there, once there is one, over the
    // time and the chapter.
    Rectangle {
        id: preview

        readonly property bool pictured: thumbnailer.source !== "" && !mouse.pressed
        readonly property real at: bar.duration * Math.max(0, Math.min(1, mouse.mouseX / bar.width))
        // While dragging, the video itself shows where you are.
        readonly property bool wanted: visible && !mouse.pressed && settings.values["video/thumbnails"] === true

        function ask() {
            if (wanted)
                thumbnailer.request(at, Screen.devicePixelRatio);
        }

        // Once the pointer's place is known too: it arrives after the news that
        // it's here, and the picture at 0:00 isn't wanted.
        onAtChanged: Qt.callLater(ask)
        onWantedChanged: wanted ? Qt.callLater(ask) : thumbnailer.clear()

        visible: bar.usable && mouse.containsMouse
        width: Math.max(pictured ? picture.width + 8 : 0, hoverTime.width + 14)
        height: (pictured ? picture.height + 4 : 0) + hoverTime.implicitHeight + 8
        x: Math.max(0, Math.min(bar.width - width, mouse.mouseX - width / 2))
        y: -height - 8
        radius: Math.min(4, theme.radius)
        color: theme.stage
        border.color: Qt.rgba(bar.ink.r, bar.ink.g, bar.ink.b, 0.15)

        Image {
            id: picture
            anchors.horizontalCenter: parent.horizontalCenter
            y: 4
            visible: preview.pictured
            width: thumbnailer.size.width
            height: thumbnailer.size.height
            source: thumbnailer.source
            cache: false
        }

        Label {
            id: hoverTime
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 4
            // A long chapter title doesn't stretch the box past its picture.
            width: Math.min(implicitWidth, Math.max(240, preview.pictured ? picture.width : 0) - 6, bar.width - 14)
            elide: Text.ElideRight
            text: Format.time(preview.at) + (bar.chapterAt(preview.at) !== "" ? "  ·  " + bar.chapterAt(preview.at) : "")
            color: theme.stageForeground
            font.family: "monospace"
            font.pixelSize: 12
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: bar.usable
        hoverEnabled: true
        preventStealing: true
        cursorShape: Qt.PointingHandCursor

        function valueAt(x) {
            return bar.duration * Math.max(0, Math.min(1, x / width));
        }

        onPressed: (event) => {
            bar.target = valueAt(event.x);
            bar.holding = true;
            player.seekTo(bar.target, false);
        }
        onPositionChanged: (event) => {
            if (!pressed)
                return;
            bar.target = valueAt(event.x);
            if (!scrub.running)
                scrub.start();
        }
        onReleased: (event) => {
            bar.target = valueAt(event.x);
            scrub.stop();
            player.seekTo(bar.target, true);
            settle.restart();
        }
        onWheel: (wheel) => actions.trigger(wheel.angleDelta.y > 0 ? "seek-forward" : "seek-back")
    }

    // Keyframe seeks while dragging, at most every 60 ms.
    Timer {
        id: scrub
        interval: 60
        onTriggered: player.seekTo(bar.target, false)
    }

    Timer {
        id: settle
        interval: 800
        onTriggered: bar.holding = false
    }

    Connections {
        target: player
        function onPositionChanged() {
            if (bar.holding && !mouse.pressed && Math.abs(player.position - bar.target) < 0.5)
                bar.holding = false;
        }
    }
}
