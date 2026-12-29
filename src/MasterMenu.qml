import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import "Format.js" as Format

// The right-click master menu: every action, grouped, with its key.
// Built from the action table, so it never falls behind the keymap. The
// app's own entries (Settings, Keyboard Shortcuts) sit at the top level,
// under a divider, instead of in a submenu.
SubMenu {
    id: master
    required property bool canSizeVideo

    // The actions that start a new run of related ones, set off by a line.
    readonly property var sections: ["playlist", "stop",
                                     "speed-down", "loop-start", "sleep-timer",
                                     "seek-start", "chapter-previous",
                                     "next-subtitle", "sub-line-previous", "sub-earlier", "sub-up",
                                     "screenshot", "aspect", "picture-reset",
                                     "volume-up", "next-audio", "normalize", "window-size-50"]
    function tracks(type) {
        return player.tracks.filter(function (track) { return track.type === type; }).map(function (track) {
            return { id: track.id, label: Format.trackLabel(track, qsTr("Track %1").arg(track.id), translator) };
        });
    }

    function selected(property) {
        player.tracks; // re-read when the tracks change
        var id = player.get(property);
        return id === false || id === undefined ? "no" : id;
    }

    Instantiator {
        model: actions.groups.filter(function (group) { return group.id !== "help"; })
        delegate: SubMenu {
            id: group

            required property var modelData

            title: modelData.text
            // Track lists go first, as in the Windows players; the
            // group's actions follow them.
            readonly property int listsOnTop: modelData.id === "subtitles" ? 2 : modelData.id === "audio" || modelData.id === "video" ? 1 : 0

            Instantiator {
                model: actions.list.filter(function (entry) { return entry.group === group.modelData.id; })
                delegate: MenuEntry {
                    required property var modelData
                    text: modelData.text
                    actionId: modelData.id
                    enabled: !actionId.startsWith("window-size-") || master.canSizeVideo
                    startsSection: master.sections.indexOf(modelData.id) >= 0
                    keyLabel: modelData.keyLabels.length > 0 ? modelData.keyLabels[0] : ""
                }
                onObjectAdded: (index, object) => group.insertItem(group.listsOnTop + index, object)
                onObjectRemoved: (index, object) => group.removeItem(object)
            }

            // Above the group's actions, the lists Windows players keep in
            // their menus: pick a track instead of cycling. The menu acts on
            // what's playing; anything that's a preference lives in Settings.
            Instantiator {
                model: group.modelData.id === "subtitles" ? [{ type: "sub", property: "sid", title: qsTr("Subtitle Track"), off: true },
                                                             { type: "sub", property: "secondary-sid", title: qsTr("Second Subtitle"), off: true }]
                     : group.modelData.id === "audio" ? [{ type: "audio", property: "aid", title: qsTr("Audio Track"), off: false }]
                     : []
                delegate: SubMenu {
                    id: trackMenu
                    required property var modelData
                    title: modelData.title
                    enabled: !player.idle

                    Instantiator {
                        model: (trackMenu.modelData.off ? [{ id: "no", label: qsTr("Off") }] : []).concat(master.tracks(trackMenu.modelData.type))
                        delegate: MenuEntry {
                            required property var modelData
                            tickable: true
                            ticked: String(master.selected(trackMenu.modelData.property)) === String(modelData.id)
                            text: modelData.label
                            onTriggered: player.command(["set", trackMenu.modelData.property, modelData.id],
                                                        trackMenu.modelData.type === "audio" ? "audio"
                                                        : trackMenu.modelData.property === "sid" ? "subtitle" : "second-subtitle")
                        }
                        onObjectAdded: (index, object) => trackMenu.insertItem(index, object)
                        onObjectRemoved: (index, object) => trackMenu.removeItem(object)
                    }
                    MenuEntry {
                        startsSection: true
                        visible: trackMenu.modelData.property === "sid"
                        height: visible ? implicitHeight : 0
                        text: qsTr("Open Subtitle File…")
                        onTriggered: picker.openMedia(false)
                    }
                }
                onObjectAdded: (index, object) => group.insertMenu(index, object)
                onObjectRemoved: (index, object) => group.removeMenu(object)
            }

            // The file's chapters and your bookmarks, in the order you reach them.
            Instantiator {
                model: group.modelData.id === "seek" ? [1] : []
                delegate: SubMenu {
                    id: chapterMenu
                    readonly property var markers: player.markers
                    property int currentMarker: -1
                    title: markers.length === player.chapters.length ? qsTr("Chapters")
                           : player.chapters.length ? qsTr("Chapters and Bookmarks") : qsTr("Bookmarks")
                    enabled: markers.length > 0

                    // A long list opens on the chapter that's playing. From
                    // the keyboard the first row is highlighted by now; that
                    // moves there too.
                    function showCurrent() {
                        currentMarker = -1;
                        for (var i = 0; i < markers.length && markers[i].time <= player.position + 0.05; ++i)
                            currentMarker = i;
                        var at = Math.max(0, currentMarker);
                        if (currentIndex === 0)
                            currentIndex = at;
                        contentItem.positionViewAtIndex(at, ListView.Center);
                    }
                    onAboutToShow: Qt.callLater(showCurrent)

                    Instantiator {
                        model: chapterMenu.markers
                        delegate: MenuEntry {
                            required property var modelData
                            required property int index
                            tickable: true
                            ticked: index === chapterMenu.currentMarker
                            text: modelData.bookmark ? qsTr("Bookmark %1").arg(modelData.bookmark)
                                                     : modelData.title || qsTr("Chapter %1").arg(modelData.chapter + 1)
                            keyLabel: modelData.bookmark ? Format.precise(modelData.time) : Format.time(modelData.time)
                            onTriggered: player.goToMarker(modelData)
                        }
                        onObjectAdded: (index, object) => chapterMenu.insertItem(index, object)
                        onObjectRemoved: (index, object) => chapterMenu.removeItem(object)
                    }
                }
                onObjectAdded: (index, object) => group.insertMenu(group.count, object)
                onObjectRemoved: (index, object) => group.removeMenu(object)
            }

            Instantiator {
                model: group.modelData.id === "playback" ? [1] : []
                delegate: SubMenu {
                    id: sleepMenu
                    title: qsTr("Sleep Timer")

                    Instantiator {
                        model: [0, 15, 30, 45, 60, 90, 120, -1]
                        delegate: MenuEntry {
                            required property int modelData
                            tickable: true
                            ticked: player.sleepTimer === modelData
                            text: modelData < 0 ? qsTr("End of this file") : modelData > 0 ? qsTr("%1 minutes").arg(modelData) : qsTr("Off")
                            onTriggered: player.setSleepTimer(modelData)
                        }
                        onObjectAdded: (index, object) => sleepMenu.insertItem(index, object)
                        onObjectRemoved: (index, object) => sleepMenu.removeItem(object)
                    }
                }
                onObjectAdded: (index, object) => group.insertMenu(group.count, object)
                onObjectRemoved: (index, object) => group.removeMenu(object)
            }

            Instantiator {
                model: group.modelData.id === "video" ? [1] : []
                delegate: SubMenu {
                    id: aspectMenu
                    title: qsTr("Aspect Ratio")
                    enabled: !player.idle
                    property string aspect
                    onAboutToShow: aspect = Format.aspect(player.get("video-aspect-override"))
                    Instantiator {
                        model: [{ value: "no", label: qsTr("Original") }, { value: "16:9", label: "16:9" }, { value: "4:3", label: "4:3" },
                                { value: "16:10", label: "16:10" }, { value: "1.85:1", label: "1.85:1" }, { value: "2.35:1", label: "2.35:1" }]
                        delegate: MenuEntry {
                            required property var modelData
                            tickable: true
                            ticked: aspectMenu.aspect === modelData.value
                            text: modelData.label
                            onTriggered: player.command(["set", "video-aspect-override", modelData.value], "aspect")
                        }
                        onObjectAdded: (index, object) => aspectMenu.insertItem(index, object)
                        onObjectRemoved: (index, object) => aspectMenu.removeItem(object)
                    }
                }
                onObjectAdded: (index, object) => group.insertMenu(index, object)
                onObjectRemoved: (index, object) => group.removeMenu(object)
            }
        }
        onObjectAdded: (index, object) => master.insertMenu(index, object)
        onObjectRemoved: (index, object) => master.removeMenu(object)
    }

    Instantiator {
        model: actions.list.filter(function (entry) { return entry.group === "help" && entry.id !== "menu"; })
        delegate: MenuEntry {
            required property var modelData
            required property int index
            text: modelData.text
            actionId: modelData.id
            startsSection: index === 0
            keyLabel: modelData.keyLabels.length > 0 ? modelData.keyLabels[0] : ""
        }
        onObjectAdded: (index, object) => master.addItem(object)
        onObjectRemoved: (index, object) => master.removeItem(object)
    }
}
