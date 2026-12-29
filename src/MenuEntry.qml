import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// A menu row: the action on the left, its key on the right, and a filled
// highlight under the pointer.
MenuItem {
    id: entry

    property string actionId
    property string keyLabel
    // Part of a list (tracks, devices) or an on/off option: room for a tick,
    // shown when this one is chosen or on. Not Qt's checkable, which flips
    // itself and drops the binding.
    property bool tickable: false
    property bool ticked: false
    // The first of a run of related rows: a line above sets it off.
    property bool startsSection: false
    readonly property int gap: startsSection ? 11 : 0
    // Its submenu is open with a row of its own highlighted: this row only
    // marks the way there.
    readonly property bool onTheWay: subMenu !== null && subMenu.visible && subMenu.currentIndex >= 0
    readonly property color ink: theme.foreground

    implicitHeight: 30 + gap
    implicitWidth: leftPadding + implicitContentWidth + rightPadding
    topPadding: gap
    bottomPadding: 0
    topInset: gap
    bottomInset: 0
    leftPadding: entry.tickable && !mirrored ? 30 : 14
    rightPadding: entry.tickable && mirrored ? 30 : 14
    onTriggered: if (actionId !== "") actions.trigger(actionId)

    contentItem: Item {
        implicitWidth: label.implicitWidth + (entry.keyLabel !== "" ? key.implicitWidth + 36 : 0) + (entry.subMenu ? 16 : 0)
        implicitHeight: label.implicitHeight

        Label {
            id: label
            anchors.left: parent.left
            anchors.right: entry.keyLabel !== "" ? key.left : parent.right
            anchors.rightMargin: entry.keyLabel !== "" ? 36 : entry.subMenu ? 16 : 0
            elide: Text.ElideRight
            anchors.verticalCenter: parent.verticalCenter
            text: entry.text
            horizontalAlignment: Text.AlignLeft
            color: entry.enabled ? theme.foreground : theme.muted
            font.pixelSize: 13
        }
        Label {
            id: key
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: entry.keyLabel
            // The muted colour is picked to read on the background, not on the
            // highlight.
            color: entry.highlighted ? Qt.rgba(entry.ink.r, entry.ink.g, entry.ink.b, 0.8) : theme.muted
            font.pixelSize: 12
        }
    }

    arrow: Label {
        x: entry.mirrored ? entry.leftPadding : entry.width - width - entry.rightPadding
        anchors.verticalCenter: parent.verticalCenter
        visible: entry.subMenu
        anchors.verticalCenterOffset: entry.gap / 2
        text: entry.mirrored ? "‹" : "›"
        color: entry.highlighted ? entry.ink : theme.muted
        font.pixelSize: 14
    }

    // A tick for what's chosen in a list or switched on.
    indicator: Label {
        x: entry.mirrored ? entry.width - width - 11 : 11
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: entry.gap / 2
        visible: entry.tickable && entry.ticked
        text: "✓"
        color: theme.accent
        font.pixelSize: 13
        font.bold: true
    }

    // The menus inset their rows evenly from the border, and the highlight's
    // corners are the border's less that inset, so the two curves run parallel.
    background: Rectangle {
        readonly property color fill: theme.selection
        implicitWidth: 220
        radius: Math.min(height / 2, Math.max(0, theme.radius - 6))
        color: !entry.highlighted ? "transparent" : Qt.rgba(fill.r, fill.g, fill.b, entry.onTheWay ? 0.45 : 1)

        Rectangle {
            visible: entry.startsSection
            x: 8
            y: -Math.ceil(entry.gap / 2)
            width: parent.width - 16
            height: 1
            color: Qt.rgba(entry.ink.r, entry.ink.g, entry.ink.b, 0.1)
        }
    }
}
