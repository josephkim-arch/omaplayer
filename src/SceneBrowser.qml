import QtQuick
import QtQuick.Controls
import "Format.js" as Format

Popup {
    id: browser

    readonly property int count: 12
    property real interval
    property int selected
    property int next

    function timeAt(index) {
        return interval < 1 ? index * interval : Math.floor(index * interval);
    }

    // One request at a time, sharing the timeline's worker and cache.
    function fill() {
        while (opened && next < count) {
            var cell = cells.itemAt(next);
            var url = thumbnailer.requestScene(cell.at, grid.Screen.devicePixelRatio);
            if (!url)
                return;
            cell.picture = url;
            ++next;
        }
    }

    function move(by) {
        if (selected + by >= 0 && selected + by < count)
            selected += by;
    }

    function jump(index) {
        player.seekTo(cells.itemAt(index).at, true);
        close();
    }

    parent: Overlay.overlay
    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 12
    topPadding: 20
    width: Math.min(parent ? parent.width - 32 : 1024, 1024)
    height: Math.min(parent ? parent.height - 32 : 540,
                     topPadding + bottomPadding + 3 * (grid.cellWidth * 9 / 16 + 22) + 2 * grid.spacing)

    background: TitledBox {
        title: qsTr("Scene Browser")
        stage: false
    }

    onAboutToShow: {
        interval = player.duration / count;
        selected = 0;
        while (selected + 1 < count && timeAt(selected + 1) <= player.position)
            ++selected;
        next = 0;
    }
    onOpened: {
        grid.forceActiveFocus();
        fill();
    }
    onAboutToHide: thumbnailer.clear()

    Connections {
        target: thumbnailer
        function onSceneReady(success) {
            if (!success)
                ++browser.next;
            browser.fill();
        }
    }
    Connections {
        target: player
        enabled: browser.visible
        function onPathChanged() { browser.close(); }
        function onFileLoaded() { browser.close(); }
        function onIdleChanged() { if (player.idle) browser.close(); }
        function onSeekableChanged() { if (!player.seekable) browser.close(); }
    }

    contentItem: Grid {
        id: grid
        columns: 4
        spacing: 8
        readonly property int cellWidth: Math.floor((width - 3 * spacing) / 4)

        Keys.onLeftPressed: browser.move(browser.mirrored ? 1 : -1)
        Keys.onRightPressed: browser.move(browser.mirrored ? -1 : 1)
        Keys.onUpPressed: browser.move(-columns)
        Keys.onDownPressed: browser.move(columns)
        Keys.onReturnPressed: browser.jump(browser.selected)
        Keys.onEnterPressed: browser.jump(browser.selected)

        Repeater {
            id: cells
            model: browser.visible ? browser.count : 0

            delegate: Rectangle {
                id: tile
                required property int index
                readonly property bool picked: index === browser.selected
                readonly property real at: browser.timeAt(index)
                property alias picture: image.source

                width: grid.cellWidth
                height: Math.floor((grid.height - 2 * grid.spacing) / 3)
                color: picked ? theme.accent : theme.stage
                // A pointer already over the popup shouldn't move the keyboard selection.
                border.width: pointer.containsMouse && !picked ? 1 : 0
                border.color: theme.stageForeground

                Image {
                    id: image
                    x: 2
                    y: 2
                    width: parent.width - 4
                    height: parent.height - 22
                    fillMode: Image.PreserveAspectFit
                    cache: false
                }

                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 2
                    text: browser.interval < 1 ? Format.precise(tile.at) : Format.time(tile.at)
                    font.pixelSize: 12
                    font.bold: tile.picked
                    color: tile.picked ? theme.accentForeground : theme.stageForeground
                }

                MouseArea {
                    id: pointer
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: browser.jump(tile.index)
                }
            }
        }
    }
}
