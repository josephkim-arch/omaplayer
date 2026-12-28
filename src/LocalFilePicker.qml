import QtQuick.Dialogs

FileDialog {
    property bool append: false
    parentWindow: win
    title: append ? qsTr("Add to Playlist") : qsTr("Open Media")
    acceptLabel: append ? qsTr("Add") : qsTr("Open")
    fileMode: FileDialog.OpenFiles
    options: FileDialog.DontUseNativeDialog
    onAccepted: player.open(selectedFiles, append)
}
