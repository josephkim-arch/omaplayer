import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Segmented choices: the picked one filled with the accent.
Rectangle {
    id: group

    property var options: []
    property string value
    readonly property color ink: theme.foreground
    readonly property color accent: theme.accent

    signal picked(string next)

    implicitWidth: row.implicitWidth + 4
    implicitHeight: row.implicitHeight + 4
    radius: Math.max(6, theme.radius)
    color: "transparent"
    border.width: 1
    border.color: Qt.rgba(ink.r, ink.g, ink.b, 0.16)

    RowLayout {
        id: row
        anchors.centerIn: parent
        width: parent.width - 4
        spacing: 2

        Repeater {
            model: group.options
            delegate: Rectangle {
                id: option

                required property var modelData
                readonly property bool selected: String(modelData.value) === String(group.value)

                implicitWidth: optionText.implicitWidth + 20
                implicitHeight: Math.max(24, optionText.implicitHeight + 6)
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Math.max(4, theme.radius - 2)
                color: selected ? group.accent
                     : hover.hovered ? Qt.rgba(group.ink.r, group.ink.g, group.ink.b, 0.08) : "transparent"

                Label {
                    id: optionText
                    anchors.centerIn: parent
                    width: parent.width - 12
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                    text: option.modelData.label
                    color: option.selected ? theme.accentForeground
                                           : Qt.rgba(group.ink.r, group.ink.g, group.ink.b, 0.75)
                    font.pixelSize: 12
                    font.weight: option.selected ? Font.DemiBold : Font.Normal
                }

                HoverHandler {
                    id: hover
                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    onTapped: group.picked(String(option.modelData.value))
                }
            }
        }
    }
}
