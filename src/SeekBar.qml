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
    readonly property var markers: player.markers

    // The chapter at a moment, for the hover label.
    function chapterAt(seconds) {
        var title = "";
        for (var i = 0; i < markers.length && markers[i].time <= seconds; ++i) {
            if (markers[i].bookmark && markers[i].time === seconds)
                return qsTr("Bookmark %1").arg(markers[i].bookmark);
            if (!markers[i].bookmark)
                title = markers[i].title || "";
        }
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

        // Chapter ticks and bookmark diamonds sit just above the timeline.
        Repeater {
            model: bar.usable ? bar.markers : []
            delegate: Rectangle {
                required property var modelData
                readonly property bool bookmark: !!modelData.bookmark
                visible: bookmark || modelData.time > 0
                x: bar.xAt(modelData.time) - width / 2
                y: bookmark ? 1 - height : (parent.height - height) / 2
                width: bookmark ? 8 : 2
                height: bookmark ? 8 : track.height + 6
                rotation: bookmark ? 45 : 0
                color: bookmark ? theme.accent : Qt.rgba(bar.ink.r, bar.ink.g, bar.ink.b, 0.75)
                border.width: bookmark ? 1 : 0
                border.color: theme.stage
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
        readonly property real at: mouse.pressed ? bar.target : mouse.valueAt(mouse.mouseX)
        readonly property string title: visible ? bar.chapterAt(at) : ""
        // While dragging, the video itself shows where you are.
        readonly property bool wanted: visible && !mouse.pressed && !win.sceneOpen && settings.values["video/thumbnails"] === true

        function ask() {
            if (wanted)
                thumbnailer.request(at, Screen.devicePixelRatio);
        }

        // Once the pointer's place is known too: it arrives after the news that
        // it's here, and the picture at 0:00 isn't wanted.
        onAtChanged: Qt.callLater(ask)
        onWantedChanged: wanted ? Qt.callLater(ask) : thumbnailer.clear()

        visible: bar.usable && (mouse.containsMouse || mouse.pressed) && !win.sceneOpen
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
            text: (mouse.pressed && mouse.fine ? Format.precise(preview.at) : Format.time(preview.at))
                  + (preview.title ? "  ·  " + preview.title : "")
            color: theme.stageForeground
            font.pixelSize: 12
        }
    }

    MouseArea {
        id: mouse

        property real wheelDelta: 0
        property bool fine: false
        property bool relative: false
        property real lastX

        anchors.fill: parent
        // Hiding the hit area also cancels a drag when the file ends.
        visible: bar.usable
        hoverEnabled: true
        preventStealing: true
        cursorShape: Qt.PointingHandCursor

        function valueAt(x) {
            var at = bar.duration * Math.max(0, Math.min(1, x / width));
            // A diamond is a click target. Drag below it for uninterrupted scrubbing.
            if (mouseY < track.y + 1) {
                var distance = 6;
                for (var marker of bar.markers) {
                    var dx = Math.abs(bar.xAt(marker.time) - x);
                    if (marker.bookmark && dx < distance) {
                        at = marker.time;
                        distance = dx;
                    }
                }
            }
            return at;
        }

        // Shift starts from the playhead, even on a two-hour film. Switching
        // precision mid-drag must never jump to the pointer's absolute time.
        function drag(event) {
            fine = !!(event.modifiers & Qt.ShiftModifier);
            relative = relative || fine;
            const range = fine ? Math.min(120, bar.duration / 10) : bar.duration;
            const next = bar.target + (event.x - lastX) * range / width;
            bar.target = relative ? Math.max(0, Math.min(bar.duration, next)) : valueAt(event.x);
            lastX = event.x;
        }

        onPressed: (event) => {
            settle.stop();
            fine = relative = !!(event.modifiers & Qt.ShiftModifier);
            lastX = event.x;
            bar.target = fine ? bar.shown : valueAt(event.x);
            bar.holding = true;
            if (!fine)
                player.seekTo(bar.target, false);
        }
        onPositionChanged: (event) => {
            if (!pressed)
                return;
            drag(event);
            if (!scrub.running)
                scrub.start();
        }
        onReleased: (event) => {
            drag(event);
            scrub.stop();
            player.seekTo(bar.target, true);
            settle.restart();
        }
        onCanceled: {
            scrub.stop();
            bar.holding = false;
        }
        onWheel: (wheel) => {
            wheelDelta += wheel.angleDelta.y;
            while (Math.abs(wheelDelta) >= 120) {
                actions.trigger(wheelDelta > 0 ? "seek-forward" : "seek-back");
                wheelDelta -= wheelDelta > 0 ? 120 : -120;
            }
        }
    }

    // Only fine scrubbing decodes exact frames while dragging.
    Timer {
        id: scrub
        interval: 60
        onTriggered: player.seekTo(bar.target, mouse.fine)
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
