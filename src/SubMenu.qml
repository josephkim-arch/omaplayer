import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// Every box of the right-click menu: the master menu and each submenu.
Menu {
    id: menu

    property int minimumWidth: 240
    // As wide as the longest row, so a label never runs into its key. Track
    // titles can be any length; those elide.
    readonly property real widestRow: {
        var widest = 0;
        for (var i = 0; i < count; ++i) {
            // Qt 6.4's QML compiler otherwise reads the returned pointer as a value.
            const row = itemAt(i) as Item;
            if (row)
                widest = Math.max(widest, row.implicitWidth);
        }
        // Whole pixels, or the rows' right corners get clipped.
        return Math.min(Math.ceil(widest), 480);
    }

    // The same gap on every side of the highlight, border included.
    padding: 6
    topPadding: 6
    bottomPadding: 6
    contentWidth: widestRow
    // Keeps a submenu's border clear of its parent's.
    overlap: -4
    delegate: MenuEntry {}

    background: Rectangle {
        implicitWidth: menu.minimumWidth
        color: theme.background
        radius: theme.radius
        border.width: 2
        border.color: theme.accent
    }
}
