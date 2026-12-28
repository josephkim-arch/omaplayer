import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

// A song has no picture to show, so its cover, its name, and who it's by
// take the picture's place.
Rectangle {
    id: view

    readonly property color ink: theme.stageForeground
    // Low and wide, as when tiled: the words go beside the cover.
    readonly property bool beside: height < 460 && width > height * 1.3
    readonly property int room: beside ? Math.min(height - 48, width * 0.42)
                                       : Math.min(height * 0.58, width * 0.72, 720, height - words.implicitHeight - page.rowSpacing - 40)
    // A song with lyrics keeps their place between lines, so nothing jumps.
    readonly property bool hasLyrics: player.tracks.some(function (track) { return track.type === "sub" && track.selected; })
    readonly property int titleSize: Math.round(Math.max(16, Math.min(34, height * 0.04)))
    readonly property int lineSize: Math.round(Math.max(13, titleSize * 0.62))

    color: theme.stage

    FontMetrics {
        id: lyricLine
        font.family: theme.fontFamily
        font.pixelSize: view.lineSize
        font.bold: true
    }

    GridLayout {
        id: page
        anchors.centerIn: parent
        columns: view.beside ? 2 : 1
        columnSpacing: 28
        rowSpacing: Math.round(Math.max(16, view.height * 0.04))

        Item {
            id: art
            readonly property bool shown: cover.status === Image.Ready
            readonly property real ratio: shown && cover.implicitHeight > 0 ? cover.implicitWidth / cover.implicitHeight : 1
            Layout.alignment: Qt.AlignHCenter | Qt.AlignVCenter
            implicitWidth: Math.round(Math.max(0, view.room * Math.min(1, ratio)))
            implicitHeight: Math.round(Math.max(0, view.room * Math.min(1, 1 / ratio)))

            Rectangle {
                anchors.fill: parent
                visible: !art.shown
                radius: theme.radius
                color: Qt.rgba(view.ink.r, view.ink.g, view.ink.b, 0.05)

                IconImage {
                    anchors.centerIn: parent
                    source: "qrc:/icons/music.svg"
                    sourceSize: Qt.size(width, height)
                    width: Math.round(art.width * 0.36)
                    height: width
                    color: theme.stageMuted
                }
            }

            Image {
                id: cover
                anchors.fill: parent
                source: music.cover
                asynchronous: true
                Component.onCompleted: {
                    if ("retainWhileLoading" in cover)
                        cover.retainWhileLoading = true;
                }
                cache: false
                smooth: true
                mipmap: true
            }

            // Hyprland's rounding, by covering the corners in the colour
            // around them.
            Rectangle {
                readonly property int edge: Math.ceil(theme.radius * 0.5) + 1
                visible: art.shown && theme.radius > 0
                anchors.fill: parent
                anchors.margins: -edge
                radius: theme.radius + edge
                color: "transparent"
                border.width: edge
                border.color: view.color
            }
        }

        ColumnLayout {
            id: words
            Layout.alignment: Qt.AlignHCenter | Qt.AlignVCenter
            Layout.maximumWidth: view.beside ? view.width - art.width - 28 - 48 : Math.min(view.width - 48, 900)
            spacing: Math.round(view.titleSize * 0.3)

            component Line: Label {
                Layout.fillWidth: true
                visible: text !== ""
                horizontalAlignment: view.beside ? Text.AlignLeft : Text.AlignHCenter
                elide: Text.ElideRight
                textFormat: Text.PlainText
                color: view.ink
                font.pixelSize: view.lineSize
            }

            Line {
                text: music.title
                wrapMode: Text.Wrap
                maximumLineCount: 2
                font.pixelSize: view.titleSize
                font.bold: true
            }
            Line { text: music.artist }
            Line {
                text: music.album
                color: theme.stageMuted
            }
            // Lyrics, when there's a file of them beside the song.
            Line {
                Layout.topMargin: view.titleSize * 0.5
                Layout.preferredHeight: Math.ceil(lyricLine.lineSpacing * 2) + 6
                visible: view.hasLyrics
                text: player.subtitleText
                wrapMode: Text.Wrap
                maximumLineCount: 2
                color: theme.accent
                font.bold: true
            }
        }
    }
}
