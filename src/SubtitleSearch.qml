import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import "Format.js" as Format

Popup {
    id: dialog

    property var lines: []
    property bool reading: false
    property var track
    readonly property color ink: theme.foreground

    parent: Overlay.overlay
    anchors.centerIn: Overlay.overlay
    width: Math.min(620, parent.width - 24)
    height: Math.min(460, parent.height - 24)
    padding: 16
    modal: true
    focus: true
    background: Card { stage: false }

    function filter() {
        const words = Format.plain(field.displayText).trim().split(/\s+/);
        const matches = words[0] ? lines.filter(line => words.every(word => line.key.includes(word))) : lines;
        results.model = matches;
        // Start on the line at the playhead. Typing starts at the first hit.
        let row = 0;
        if (!words[0]) {
            const now = player.position;
            while (row + 1 < matches.length && matches[row].end <= now)
                ++row;
        }
        results.currentIndex = matches.length ? row : -1;
        if (matches.length)
            results.positionViewAtIndex(row, ListView.Center);
    }

    function choose(index, loop) {
        if (index < 0 || index >= results.count)
            return;
        const line = results.model[index];
        if (loop)
            player.loopRange(line.start, line.end);
        else
            player.seekTo(line.start, true);
        close();
    }

    onOpened: {
        track = player.get("sid");
        field.forceActiveFocus();
        reading = true;
        player.readSubtitleLines();
    }
    onClosed: {
        player.cancelSubtitleRead();
        lines = [];
        field.clear();
        results.model = [];
    }

    Connections {
        target: player
        enabled: dialog.visible
        function onPathChanged() { dialog.close(); }
        function onIdleChanged() { if (player.idle) dialog.close(); }
        function onTracksChanged() { if (dialog.track !== player.get("sid")) dialog.close(); }
        function onSubDelayChanged() { dialog.close(); }
        function onSubtitleLinesReady(cues) {
            dialog.lines = cues.map(line => ({ start: line.start, end: line.end, text: line.text,
                                               key: Format.plain(line.text) }));
            dialog.reading = false;
            dialog.filter();
        }
    }

    contentItem: Item {
        TextField {
            id: field
            anchors.left: parent.left
            anchors.right: counter.left
            anchors.rightMargin: counter.text ? 12 : 0
            placeholderText: qsTr("Find in subtitles")
            placeholderTextColor: theme.muted
            color: theme.foreground
            Material.accent: theme.accent
            font.pixelSize: 15
            horizontalAlignment: TextInput.AlignLeft
            onDisplayTextChanged: dialog.filter()
            Keys.onEscapePressed: dialog.close()
            Keys.onDownPressed: results.incrementCurrentIndex()
            Keys.onUpPressed: results.decrementCurrentIndex()
            Keys.onReturnPressed: event => dialog.choose(results.currentIndex, event.modifiers & Qt.ShiftModifier)
            Keys.onEnterPressed: event => dialog.choose(results.currentIndex, event.modifiers & Qt.ShiftModifier)
        }

        Label {
            id: counter
            anchors.right: parent.right
            anchors.verticalCenter: field.verticalCenter
            text: results.count ? (results.currentIndex + 1) + " / " + results.count : ""
            color: theme.muted
            font.pixelSize: 12
        }

        ListView {
            id: results
            anchors.top: field.bottom
            anchors.bottom: hints.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 6
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            delegate: Rectangle {
                id: row
                required property int index
                required property var modelData
                readonly property color tint: ListView.isCurrentItem ? theme.accent : theme.foreground
                width: results.width - 8
                height: Math.max(36, words.implicitHeight + 14)
                radius: Math.min(6, theme.radius)
                color: Qt.rgba(tint.r, tint.g, tint.b, ListView.isCurrentItem ? 0.15 : mouse.containsMouse ? 0.06 : 0)

                Label {
                    id: timecode
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    y: 10
                    text: Format.time(row.modelData.start)
                    font.pixelSize: 12
                    color: row.ListView.isCurrentItem ? theme.accent : theme.muted
                }
                Label {
                    id: words
                    anchors.left: timecode.right
                    anchors.leftMargin: Math.max(14, 72 - timecode.width)
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.text
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: theme.foreground
                    font.pixelSize: 14
                }
                MouseArea {
                    id: mouse
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    hoverEnabled: true
                    onClicked: event => dialog.choose(row.index, event.modifiers & Qt.ShiftModifier)
                }
            }
        }
        Label {
            anchors.centerIn: parent
            width: parent.width - 20
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            visible: !results.count
            text: dialog.reading ? qsTr("Reading subtitles…") : dialog.lines.length
                  ? qsTr("No matches") : qsTr("Select a text subtitle track in a local file.")
            font.pixelSize: 14
            color: theme.muted
        }
        Row {
            id: hints
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            spacing: 8
            visible: results.count > 0 && width <= parent.width
            KeyCap { text: "Enter" }
            Label { text: qsTr("Jump"); color: theme.muted; font.pixelSize: 12 }
            KeyCap { text: "Shift+Enter" }
            Label { text: qsTr("Loop line"); color: theme.muted; font.pixelSize: 12 }
        }
    }
}
