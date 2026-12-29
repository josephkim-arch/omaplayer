import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import "Format.js" as Format

// The playlist, docked beside the picture: what's queued, what's playing,
// and the buttons that reorder the evening.
Rectangle {
    id: panel

    readonly property color ink: theme.stageForeground
    readonly property int rowHeight: 34

    // Only the entries with every word of this in their name, if there's any.
    readonly property var words: Format.plain(filter.displayText).split(/\s+/).filter(function (word) { return word !== ""; })
    readonly property bool filtering: words.length > 0
    // The keys are for typing, not for the player.
    readonly property bool typing: filter.activeFocus
    readonly property bool menuOpen: rowMenu.visible

    signal closeRequested()

    function find() {
        filterBox.asked = true;
        filter.forceActiveFocus();
        filter.selectAll();
    }

    function matches(entry) {
        var text = Format.plain(name(entry) + " " + Format.fileName(String(entry.filename || "")));
        return words.every(function (word) { return text.indexOf(word) >= 0; });
    }

    function shade(alpha) {
        return Qt.rgba(ink.r, ink.g, ink.b, alpha);
    }

    function name(entry) {
        if (entry.title)
            return entry.title;
        var file = String(entry.filename || "");
        return file.indexOf("://") > 0 ? file : Format.fileName(file);
    }

    color: theme.stage

    // Swallows clicks and the wheel so they don't reach the picture.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: (wheel) => wheel.accepted = true
    }

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: panel.shade(0.08)
    }

    Item {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 44

        Label {
            id: heading
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            visible: implicitWidth + (counter.visible ? counter.implicitWidth + 10 : 0) <= header.width - buttons.width - 24
            text: qsTr("Playlist").toLocaleUpperCase()
            color: theme.stageMuted
            font.pixelSize: 10
            font.weight: Font.DemiBold
            font.letterSpacing: text === text.toLocaleLowerCase() ? 0 : 1.4
        }
        Label {
            id: counter
            anchors.left: heading.visible ? heading.right : parent.left
            anchors.leftMargin: heading.visible ? 10 : 8
            anchors.right: buttons.left
            anchors.rightMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            visible: player.playlistCount > 0
            horizontalAlignment: Text.AlignLeft
            text: player.playlistPosition >= 0 ? (player.playlistPosition + 1) + " / " + player.playlistCount
                                               : player.playlistCount
            color: theme.stageForeground
            font.pixelSize: 11
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 9
            elide: Text.ElideRight
        }

        Row {
            id: buttons
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            spacing: 0

            BarButton {
                iconName: "add"
                tip: qsTr("Add Files…")
                implicitWidth: 30
                implicitHeight: 30
                icon.width: 16
                icon.height: 16
                onClicked: picker.openMedia(true)
            }
            BarButton {
                iconName: "shuffle"
                actionId: "shuffle"
                implicitWidth: 30
                implicitHeight: 30
                icon.width: 16
                icon.height: 16
            }
            BarButton {
                iconName: "repeat"
                actionId: "repeat"
                lit: player.repeat
                implicitWidth: 30
                implicitHeight: 30
                icon.width: 16
                icon.height: 16
            }
            BarButton {
                iconName: "close"
                tip: qsTr("Close")
                implicitWidth: 30
                implicitHeight: 30
                icon.width: 16
                icon.height: 16
                onClicked: panel.closeRequested()
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        height: 1
        color: panel.shade(0.08)
    }

    // Removing a match can shorten the list. Keep the search there to clear.
    Item {
        id: filterBox
        property bool asked: false
        readonly property bool shown: asked || player.playlistCount >= 10 || panel.typing || panel.filtering

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        height: shown ? 43 : 0
        visible: shown

        Rectangle {
            anchors.fill: parent
            anchors.leftMargin: 11
            anchors.rightMargin: 10
            anchors.topMargin: 9
            anchors.bottomMargin: 4
            radius: Math.min(theme.radius, height / 2)
            color: panel.shade(0.05)
            border.width: 1
            border.color: filter.activeFocus ? theme.accent : panel.shade(0.16)

            IconImage {
                id: filterIcon
                anchors.left: parent.left
                anchors.leftMargin: 9
                anchors.verticalCenter: parent.verticalCenter
                source: "qrc:/icons/search.svg"
                sourceSize: Qt.size(13, 13)
                color: theme.stageMuted
            }

            TextInput {
                id: filter
                anchors.left: filterIcon.right
                anchors.right: found.left
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                verticalAlignment: TextInput.AlignVCenter
                horizontalAlignment: TextInput.AlignLeft
                color: panel.ink
                selectionColor: theme.accent
                selectedTextColor: theme.accentForeground
                font.family: theme.fontFamily
                font.pixelSize: 12
                clip: true

                function leave() {
                    text = "";
                    filterBox.asked = false;
                    focus = false;
                }

                Keys.onEscapePressed: leave()
                Keys.onUpPressed: list.pick(list.picked - 1)
                Keys.onDownPressed: list.pick(list.picked + 1)
                Keys.onReturnPressed: (event) => list.playPicked(event.modifiers & Qt.ShiftModifier)
                Keys.onEnterPressed: (event) => list.playPicked(event.modifiers & Qt.ShiftModifier)

                Label {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    visible: filter.displayText === ""
                    text: qsTr("Find in playlist")
                    horizontalAlignment: Text.AlignLeft
                    elide: Text.ElideRight
                    color: theme.stageMuted
                    font.pixelSize: 12
                }
            }

            // How many there are, and the way back to all of them.
            Label {
                id: found
                anchors.right: clear.left
                anchors.rightMargin: panel.filtering ? 6 : 0
                anchors.verticalCenter: parent.verticalCenter
                text: panel.filtering ? list.count : ""
                color: theme.stageMuted
                font.pixelSize: 11
            }
            IconImage {
                id: clear
                anchors.right: parent.right
                anchors.rightMargin: 9
                anchors.verticalCenter: parent.verticalCenter
                visible: filter.displayText !== ""
                source: "qrc:/icons/close.svg"
                sourceSize: Qt.size(13, 13)
                color: clearMouse.containsMouse ? theme.stageForeground : theme.stageMuted

                MouseArea {
                    id: clearMouse
                    anchors.fill: parent
                    anchors.margins: -6
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: filter.leave()
                }
            }
        }
    }

    // Rows are rebuilt when the playlist changes. Keep the menu tied to
    // the same entry even if it moves while the menu is open.
    SubMenu {
        id: rowMenu
        minimumWidth: 160
        property var entryId: null
        readonly property int at: entryId === null ? -1 : player.playlist.findIndex(entry => entry.id === entryId)
        onAtChanged: if (at < 0 && visible) close()
        onClosed: entryId = null

        MenuEntry {
            text: qsTr("Play Now")
            keyLabel: panel.filtering ? "Enter" : ""
            onTriggered: player.playIndex(rowMenu.at)
        }
        MenuEntry {
            text: qsTr("Play Next")
            keyLabel: panel.filtering ? "Shift+Enter" : ""
            enabled: !player.idle && player.playlistPosition >= 0 && rowMenu.at !== player.playlistPosition
                     && rowMenu.at !== player.playlistPosition + 1
            onTriggered: player.playNext(rowMenu.at)
        }
        MenuEntry {
            text: qsTr("Remove from Playlist")
            startsSection: true
            onTriggered: player.removeIndex(rowMenu.at)
        }
    }

    // One entry as it looks, in the list and under the pointer while it's
    // dragged.
    component EntryRow: Rectangle {
        id: row

        property var entry: ({})
        property int place: 0
        property bool playing: false
        property bool hovered: false
        // Return plays this one.
        property bool picked: false
        property alias closer: remove

        height: panel.rowHeight
        color: picked ? panel.shade(0.12) : hovered ? panel.shade(0.07) : "transparent"

        Rectangle {
            visible: row.playing
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: 6
            anchors.bottomMargin: 6
            width: 2
            color: theme.accent
        }

        Label {
            id: number
            anchors.left: parent.left
            anchors.leftMargin: 14
            anchors.verticalCenter: parent.verticalCenter
            width: 26
            text: row.place + 1
            color: row.playing ? theme.accent : theme.stageMuted
            font.pixelSize: 11
            horizontalAlignment: Text.AlignRight
        }

        Label {
            anchors.left: number.right
            anchors.leftMargin: 12
            anchors.right: remove.left
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            text: panel.name(row.entry)
            horizontalAlignment: Text.AlignLeft
            elide: Text.ElideMiddle
            color: row.playing ? theme.stageForeground : panel.shade(0.75)
            font.pixelSize: 12
            font.weight: row.playing ? Font.DemiBold : Font.Normal
        }

        IconImage {
            id: remove
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            visible: row.hovered
            source: "qrc:/icons/close.svg"
            sourceSize: Qt.size(13, 13)
            color: theme.stageMuted
        }
    }

    Item {
        id: stack

        // The entry being dragged, by mpv's id for it, where it was, and where
        // it would land. The handler is here and not on the rows because they
        // are made anew whenever mpv reports the playlist.
        property var dragged: null
        property int from: -1
        property int to: -1
        // Where in the row it was picked up.
        property real grip: 0
        // Let go, and waiting for mpv to report the new order: the rows stay
        // where they'll be, so nothing jumps back for a frame.
        property bool settling: false
        readonly property bool dragging: dragged !== null && !settling

        // Where the row at an index sits while the dragged one is elsewhere.
        function placeOf(index) {
            if (dragged === null)
                return index;
            if (index === from)
                return to;
            if (from < index && index <= to)
                return index - 1;
            if (to <= index && index < from)
                return index + 1;
            return index;
        }

        function begin(y, x) {
            var index = list.indexAt(x, y + list.contentY);
            if (index < 0 || list.count < 2 || panel.filtering)
                return;
            grip = y + list.contentY - index * panel.rowHeight;
            to = index;
            from = index;
            settling = false;
            dragged = player.playlist[index];
        }

        function aim() {
            if (dragging)
                to = Math.max(0, Math.min(list.count - 1, Math.round((floating.y + list.contentY) / panel.rowHeight)));
        }

        function drop() {
            if (!dragging)
                return;
            if (to === from) {
                dragged = null;
                return;
            }
            settling = true;
            settled.restart();
            player.moveIndex(from, to);
        }

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: filterBox.bottom
        anchors.bottom: parent.bottom
        anchors.topMargin: 6
        anchors.leftMargin: 1
        clip: true

        Connections {
            target: player
            function onPlaylistChanged() {
                if (stack.dragged !== null) {
                    // mpv has moved it, or it moved on its own under the
                    // pointer (a shuffle, a file taken out): either way this
                    // drag is over.
                    var now = player.playlist[stack.settling ? stack.to : stack.from];
                    var same = now !== undefined && now.id === stack.dragged.id;
                    if (stack.settling === same)
                        stack.dragged = null;
                }
                list.refresh(true);
            }
        }

        Timer {
            id: settled
            interval: 500
            onTriggered: if (stack.settling) stack.dragged = null
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: (point) => {
                const index = list.indexAt(point.position.x, point.position.y + list.contentY);
                if (index < 0)
                    return;
                if (panel.filtering)
                    list.picked = index;
                rowMenu.entryId = list.model[index].entry.id;
                rowMenu.popup(stack, point.position.x, point.position.y);
            }
        }

        DragHandler {
            id: drag
            target: null
            // The scroll bar has its own dragging. Touch scrolls, as ever.
            // Among a few that match, a place in the list means nothing.
            enabled: !scrollBar.hovered && !scrollBar.pressed && !panel.filtering
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            cursorShape: Qt.ClosedHandCursor
            onActiveChanged: {
                if (active)
                    stack.begin(centroid.pressPosition.y, centroid.pressPosition.x);
                else
                    stack.drop();
            }
        }

        // Held near an edge, the list scrolls on.
        Timer {
            readonly property real past: floating.y < panel.rowHeight / 2 ? floating.y - panel.rowHeight / 2
                                       : Math.max(0, floating.y - (stack.height - panel.rowHeight * 1.5))
            interval: 16
            repeat: true
            running: stack.dragging && past !== 0
            onTriggered: list.contentY = Math.max(0, Math.min(Math.max(0, list.contentHeight - list.height),
                                                              list.contentY + past * 0.4))
        }

        ListView {
            id: list
            anchors.fill: parent
            clip: true
            // Set by refresh(): a new model starts at the top, and the list
            // should stay where it was scrolled to.
            model: []
            boundsBehavior: Flickable.StopAtBounds

            // mpv's id for what was playing at the last refresh.
            property var playingId

            // The match Return plays, while something's being looked for.
            property int picked: 0

            function pick(index) {
                if (!panel.filtering || count === 0)
                    return;
                picked = Math.max(0, Math.min(count - 1, index));
                positionViewAtIndex(picked, ListView.Contain);
            }

            function playPicked(next) {
                if (panel.filtering && picked < count) {
                    if (next) {
                        player.playNext(model[picked].at);
                        return;
                    }
                    player.playIndex(model[picked].at);
                }
                if (count > 0)
                    filter.leave();
            }

            // Other words: the best place to look is the top, and with none
            // it's what's playing.
            function look() {
                picked = 0;
                refresh();
                if (panel.filtering)
                    contentY = 0;
                else if (player.playlistPosition >= 0)
                    positionViewAtIndex(player.playlistPosition, ListView.Contain);
            }

            // Rows are the entries with their places in the playlist.
            function refresh(keepPick) {
                var y = contentY, entries = player.playlist;
                const selected = keepPick && panel.filtering && picked < count ? model[picked].entry.id : null;
                var rows = entries.map(function (entry, index) { return { entry: entry, at: index }; });
                model = panel.filtering ? rows.filter(function (row) { return panel.matches(row.entry); }) : rows;
                picked = Math.max(0, Math.min(picked, count - 1));
                forceLayout();
                contentY = Math.max(0, Math.min(y, contentHeight - height));
                if (selected !== null) {
                    const index = model.findIndex(row => row.entry.id === selected);
                    if (index >= 0 && index !== picked)
                        pick(index);
                }
                // Another file started: bring it into view. Moving the one
                // that's playing isn't that.
                for (var i = 0; i < entries.length; ++i) {
                    if (entries[i].current && entries[i].id !== playingId) {
                        playingId = entries[i].id;
                        if (stack.dragged === null && !panel.filtering)
                            positionViewAtIndex(i, ListView.Contain);
                    }
                }
            }

            Component.onCompleted: {
                // Dragging with the mouse moves a row; the wheel scrolls.
                if ("acceptedButtons" in list)
                    list.acceptedButtons = Qt.NoButton;
                refresh();
            }
            Connections {
                target: panel
                function onWordsChanged() { list.look(); }
            }
            // The panel gets its size after it's made.
            onHeightChanged: if (player.playlistPosition >= 0 && stack.dragged === null && !panel.filtering) positionViewAtIndex(player.playlistPosition, ListView.Contain)

            ScrollBar.vertical: ScrollBar { id: scrollBar }

            onContentYChanged: stack.aim()

            delegate: Item {
                id: entry

                required property var modelData
                required property int index
                readonly property int at: modelData.at

                width: list.width
                height: panel.rowHeight

                EntryRow {
                    id: shown
                    width: parent.width
                    entry: entry.modelData.entry
                    place: panel.filtering ? entry.at : stack.placeOf(entry.index)
                    playing: entry.at === player.playlistPosition
                    hovered: rowHover.hovered && stack.dragged === null
                    // Its place is kept open while it's under the pointer.
                    visible: !(stack.dragging && entry.index === stack.from)
                    y: panel.filtering ? 0 : (place - entry.index) * panel.rowHeight
                    picked: panel.menuOpen ? entry.at === rowMenu.at : panel.filtering && panel.typing && entry.index === list.picked

                    Behavior on y {
                        enabled: stack.dragging
                        NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
                    }

                    closer.color: removeHover.hovered ? theme.stageForeground : theme.stageMuted

                    Item {
                        anchors.fill: shown.closer
                        visible: shown.closer.visible

                        HoverHandler {
                            id: removeHover
                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: player.removeIndex(entry.at)
                        }
                    }
                }

                HoverHandler {
                    id: rowHover
                }
                TapHandler {
                    // A press on the × reaches the row as well, and by then
                    // another file may have taken this one's place.
                    enabled: !removeHover.hovered
                    onDoubleTapped: player.playIndex(entry.at)
                    onSingleTapped: {
                        // The matches stay, to pick another; the keys are the
                        // player's again.
                        filter.focus = false;
                        if (entry.at !== player.playlistPosition)
                            player.playIndex(entry.at);
                    }
                }
            }
        }

        // The dragged row, under the pointer.
        Rectangle {
            id: floating
            visible: stack.dragging
            width: parent.width
            height: panel.rowHeight
            y: Math.max(0, Math.min(stack.height - height, drag.centroid.position.y - stack.grip))
            color: theme.stage
            onYChanged: stack.aim()

            EntryRow {
                width: parent.width
                entry: stack.dragged || {}
                place: stack.to
                playing: stack.from === player.playlistPosition
                color: panel.shade(0.12)
            }
            Rectangle {
                anchors.fill: parent
                color: "transparent"
                border.width: 1
                border.color: theme.accent
                radius: Math.min(4, theme.radius)
            }
        }

        Label {
            anchors.centerIn: parent
            visible: list.count === 0
            width: parent.width - 48
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: panel.filtering ? qsTr("Nothing matches. Try another word.") : qsTr("Nothing queued. Drop files here, or add them with +.")
            color: theme.stageMuted
            font.pixelSize: 12
        }
    }
}
