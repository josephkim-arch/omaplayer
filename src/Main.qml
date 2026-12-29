import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Format.js" as Format

ApplicationWindow {
    id: win

    width: 1280
    height: 784
    minimumWidth: 520
    minimumHeight: 320
    visible: true
    title: player.idle || player.title === "" ? "OmaPlayer" : player.title + " — OmaPlayer"

    // The clear color. mpv draws the picture over it, under everything else.
    color: "black"
    font.family: theme.fontFamily
    font.pixelSize: 13
    // Include the overlay that owns the settings, sheets and menus.
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true

    // Menus and sheets follow the Omarchy theme, light or dark; the bar and
    // the messages over the video use the theme's stage colors.
    Material.theme: theme.dark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    Component.onCompleted: {
        if ("roundedScale" in win.Material)
            win.Material.roundedScale = Qt.binding(() => theme.radius);
    }
    // Qt 6.4 has the outline but no QtQuick.Effects for the soft shadow.
    readonly property Component textShadow: {
        const effect = Qt.createComponent("TextShadow.qml");
        return effect.status === Component.Ready ? effect : null;
    }

    readonly property bool fullscreen: visibility === Window.FullScreen
    readonly property bool canSizeVideo: !fullscreen && !desktop.pictureInPicture && !player.idle
                                         && !music.active && player.videoSize.width > 0 && player.videoSize.height > 0
    // Windowed, the controls dock under the picture; in
    // fullscreen they float over it and step aside while you watch.
    readonly property bool docked: !fullscreen && !desktop.pictureInPicture && settings.values["interface/controls"] !== "floating"
    property bool pointerActive: true
    property bool infoVisible: false
    property bool playlistVisible: false
    readonly property bool controlsShown: docked || pointerActive || player.paused || player.idle
                                          || controlBar.hovered || menuOpen
    // Typing in the playlist's box: plain keys go there, and those that no one
    // types (F6, Ctrl+Q, Alt+Return) still work.
    readonly property bool typing: playlistLoader.item !== null && playlistLoader.item.typing
    // The menu, the sheets, and the panels load the first time they're asked
    // for, so a launch only builds what the first frame shows.
    readonly property bool menuOpen: (menuLoader.item !== null && menuLoader.item.visible)
                                     || (playlistLoader.item !== null && playlistLoader.item.menuOpen)
    readonly property bool sheetOpen: sheetLoader.item !== null && sheetLoader.item.visible
    readonly property bool settingsOpen: settingsLoader.item !== null && settingsLoader.item.visible
    readonly property bool goToOpen: goToLoader.item !== null && goToLoader.item.visible
    readonly property bool sceneOpen: sceneLoader.item !== null && sceneLoader.item.visible
    readonly property bool subtitleSearchOpen: subtitleLoader.item !== null && subtitleLoader.item.visible

    property bool findAfterMenu: false
    onMenuOpenChanged: {
        if (!menuOpen && findAfterMenu) {
            findAfterMenu = false;
            Qt.callLater(findInPlaylist);
        }
    }

    function findInPlaylist() {
        if (playlistLoader.item)
            playlistLoader.item.find();
    }

    function openMenu(source) {
        menuLoader.active = true;
        if (source)
            menuLoader.item.popup(source, 0, -menuLoader.item.implicitHeight);
        else
            menuLoader.item.popup();
    }

    function toggleSheet() {
        sheetLoader.active = true;
        if (sheetLoader.item.visible)
            sheetLoader.item.close();
        else
            sheetLoader.item.open();
    }

    function toggleFullscreen() {
        // Fullscreen from picture in picture goes through the tiled window.
        if (desktop.pictureInPicture)
            desktop.setPictureInPicture(false);
        win.visibility = fullscreen ? Window.Windowed : Window.FullScreen;
    }

    function wake() {
        pointerActive = true;
        idleTimer.restart();
    }

    function runWindowAction(id) {
        if (id.startsWith("window-size-")) {
            if (win.canSizeVideo) {
                var picture = player.videoSize;
                // GPU output can leave rotation to the renderer.
                if (Math.abs(Number(player.get("video-out-params/rotate"))) % 180 === 90)
                    picture = Qt.size(picture.height, picture.width);
                var percent = desktop.resizeVideo(picture, Number(id.split("-").pop()),
                                                  win.docked ? controlBar.height : 0, win.playlistVisible);
                if (percent > 0) {
                    osd.kind = "window-size";
                    osd.show({ label: qsTr("Window Size"), value: percent + "%" });
                }
            }
            return;
        }
        switch (id) {
        case "open-file":
            picker.openMedia();
            break;
        case "quit":
            win.close();
            break;
        case "fullscreen":
            toggleFullscreen();
            break;
        case "menu":
            openMenu();
            break;
        case "picture-in-picture":
            desktop.setPictureInPicture(!desktop.pictureInPicture,
                                        player.videoSize.height > 0 ? player.videoSize.width / player.videoSize.height : 16 / 9);
            break;
        case "exit-fullscreen":
            if (desktop.pictureInPicture)
                desktop.setPictureInPicture(false);
            else if (sheetOpen)
                toggleSheet();
            else if (fullscreen)
                toggleFullscreen();
            break;
        case "info":
            infoVisible = !infoVisible;
            break;
        case "playlist":
            playlistVisible = !playlistVisible;
            break;
        case "find-in-playlist":
            playlistVisible = true;
            // A menu this was chosen from takes the focus back as it closes.
            if (menuOpen)
                findAfterMenu = true;
            else
                findInPlaylist();
            break;
        case "settings":
            settingsLoader.active = true;
            settingsLoader.item.open();
            break;
        case "shortcuts":
            toggleSheet();
            break;
        case "reopen-last":
            var last = settings.lastFile();
            if (last !== "")
                player.openPaths([last]);
            else
                showOsd("reopen-none");
            break;
        case "normalize":
            settings.set("audio/normalize", !settings.values["audio/normalize"]);
            showOsd("normalize");
            break;
        case "go-to-time":
            if (!player.idle && player.seekable) {
                goToLoader.active = true;
                goToLoader.item.open();
            }
            break;
        case "find-subtitle":
            if (!player.idle) {
                subtitleLoader.active = true;
                subtitleLoader.item.open();
            }
            break;
        case "scene-browser":
            if (player.seekable && thumbnailer.available()) {
                sceneLoader.active = true;
                sceneLoader.item.open();
            } else {
                osd.show({ value: qsTr("Open a local video to browse scenes") });
            }
            break;
        }
    }

    function trackName(type) {
        var tracks = player.tracks;
        for (var i = 0; i < tracks.length; ++i) {
            var track = tracks[i];
            if (track.type === type && track.selected)
                return Format.trackLabel(track, qsTr("Track %1").arg(track.id), translator);
        }
        return qsTr("Off");
    }

    // "[2/3] " in a playlist, nothing for a single file.
    function placeInPlaylist() {
        return player.playlistCount > 1 ? "[" + (player.playlistPosition + 1) + "/" + player.playlistCount + "] " : "";
    }

    // The file's name, as on disk; a stream's own title.
    function mediaName() {
        var path = player.path;
        if (path.indexOf("://") >= 0 && !path.startsWith("file://"))
            return player.title || path;
        return Format.fileName(path);
    }

    // What each action reports in the corner, read after mpv has applied it.
    function percent(value) {
        return (value > 0 ? "+" : "") + Math.round(value) + "%";
    }

    function moment(value) {
        if (typeof value !== "number")
            return "…";
        return Format.precise(value).replace(/\.?0+$/, "");
    }

    function showOsd(kind) {
        // "position:seek-forward": what changed, and the action that changed it.
        var source = kind.indexOf(":") > 0 ? kind.split(":")[1] : "";
        kind = kind.split(":")[0];
        osd.kind = kind;
        switch (kind) {
        case "pause":
            osd.show({ icon: player.paused ? "pause" : "play", value: player.paused ? qsTr("Paused") : qsTr("Playing") });
            break;
        case "position":
            osd.show({ label: source !== "" ? actions.text(source) : "",
                       value: Format.time(player.position) + " / " + Format.time(player.duration)
                              + (player.duration > 0 ? " (" + Math.round(100 * player.position / player.duration) + "%)" : "") });
            break;
        case "frame":
            osd.show({ label: qsTr("Frame"), value: Format.precise(player.position) });
            break;
        case "volume":
            osd.show({ label: qsTr("Volume"), value: Math.round(player.volume) + "%" });
            break;
        case "mute":
            osd.show({ icon: player.muted ? "volume-muted" : "volume", label: qsTr("Mute"),
                       value: player.muted ? qsTr("On") : qsTr("Off") });
            break;
        case "speed":
            osd.show({ icon: "playback", label: qsTr("Speed"),
                       value: Number(player.speed).toLocaleString(Qt.locale(), 'f', 2) + "×" });
            break;
        case "sub-delay":
            osd.show({ icon: "subtitles", label: qsTr("Subtitle sync"), value: qsTr("%1 s").arg(Format.signed(player.subDelay, 1)) });
            break;
        case "sub-heard":
        case "sub-seen":
            var heard = kind === "sub-heard", other = actions.shortcut(heard ? "sub-seen" : "sub-heard");
            osd.show({ label: heard ? qsTr("Heard") : qsTr("Seen"), duration: 4000,
                       value: heard ? (other ? qsTr("press %1 when you see the line").arg(other) : qsTr("now mark when you see the line"))
                                    : (other ? qsTr("press %1 when you hear the line").arg(other) : qsTr("now mark when you hear the line")) });
            break;
        case "sub-sync-none":
            osd.show({ label: qsTr("Subtitle sync"), value: qsTr("No subtitles on") });
            break;
        case "audio":
            osd.show({ icon: "volume", label: qsTr("Audio"), value: trackName("audio") });
            break;
        case "subtitle":
            osd.show({ icon: "subtitles", label: qsTr("Subtitles"), value: trackName("sub") });
            break;
        case "sub-visibility":
            osd.show({ icon: "subtitles", label: qsTr("Subtitles"),
                       value: player.get("sub-visibility") ? qsTr("Shown") : qsTr("Hidden") });
            break;
        case "playlist":
            osd.show({ icon: "playlist", label: qsTr("Playlist"),
                       value: qsTr("%1 of %2").arg(player.playlistPosition + 1).arg(player.playlistCount) });
            break;
        case "playlist-edge":
            osd.show({ icon: "playlist", label: qsTr("Playlist"), value: qsTr("No more files") });
            break;
        case "shuffle":
            osd.show({ icon: "shuffle", label: qsTr("Playlist"), value: qsTr("Shuffled") });
            break;
        case "repeat":
            osd.show({ icon: "repeat", label: qsTr("Repeat"),
                       value: player.repeatMode === "file" ? qsTr("This file") : player.repeatMode === "playlist" ? qsTr("Playlist") : qsTr("Off") });
            break;
        case "ab-loop":
            var a = player.get("ab-loop-a"), b = player.get("ab-loop-b");
            osd.show({ icon: "repeat", label: qsTr("A-B repeat"),
                       value: typeof a !== "number" && typeof b !== "number" ? qsTr("Off") : moment(a) + " – " + moment(b) });
            break;
        case "chapter":
            var chapters = player.chapters, at = player.get("chapter");
            var title = at >= 0 && at < chapters.length ? chapters[at].title : "";
            osd.show({ label: qsTr("Chapter"), value: (at + 1) + " / " + chapters.length + (title ? "  ·  " + title : "") });
            break;
        case "bookmark-added":
        case "bookmark-removed":
            osd.show({ label: kind === "bookmark-added" ? qsTr("Bookmark added") : qsTr("Bookmark removed"),
                       value: Format.precise(Number(source)) });
            break;
        case "bookmark":
            osd.show({ label: qsTr("Bookmark %1").arg(source), value: Format.precise(player.position) });
            break;
        case "bookmark-stream":
            osd.show({ label: qsTr("Bookmarks"), value: qsTr("Not for streams") });
            break;
        case "marker-none":
            osd.show({ value: qsTr("No more bookmarks or chapters") });
            break;
        case "subtitle-line":
            var line = player.get("sub-text") || "";
            osd.show({ icon: "subtitles", label: Format.time(player.position), value: line.replace(/\n/g, " ") });
            break;
        case "subtitle-copied":
            osd.show({ label: qsTr("Subtitle"), value: qsTr("Copied") });
            break;
        case "subtitle-copy-none":
            osd.show({ label: qsTr("Subtitle"), value: qsTr("None on screen") });
            break;
        case "subtitle-line-none":
            osd.show({ label: qsTr("Subtitles"), value: qsTr("No more lines") });
            break;
        case "mirror":
            osd.show({ label: qsTr("Mirror"), value: String(player.get("vf") ? JSON.stringify(player.get("vf")) : "").indexOf("hflip") >= 0 ? qsTr("On") : qsTr("Off") });
            break;
        case "hue":
            osd.show({ label: qsTr("Hue"), value: percent(player.get("hue")) });
            break;
        case "normalize":
            osd.show({ label: qsTr("Even out loudness"), value: settings.values["audio/normalize"] ? qsTr("On") : qsTr("Off") });
            break;
        case "reopen-none":
            osd.show({ label: qsTr("Reopen"), value: qsTr("No recent file") });
            break;
        case "chapter-none":
            osd.show({ label: qsTr("Chapter"), value: qsTr("No more chapters") });
            break;
        case "audio-delay":
            osd.show({ icon: "volume", label: qsTr("Audio sync"), value: qsTr("%1 s").arg(Format.signed(player.audioDelay, 2)) });
            break;
        case "second-subtitle":
            var second = player.get("secondary-sid"), name = qsTr("Off");
            player.tracks.forEach(function (track) {
                if (track.type === "sub" && track.id === second)
                    name = Format.trackLabel(track, qsTr("Track %1").arg(track.id), translator);
            });
            osd.show({ icon: "subtitles", label: qsTr("Second subtitle"), value: name });
            break;
        case "sub-pos":
            osd.show({ icon: "subtitles", label: qsTr("Subtitle height"), value: Math.round(100 - player.get("sub-pos")) + "%" });
            break;
        case "sub-scale":
            osd.show({ icon: "subtitles", label: qsTr("Subtitle size"), value: Math.round(player.get("sub-scale") * 100) + "%" });
            break;
        case "screenshot":
            var shot = player.lastScreenshot();
            osd.show({ icon: "video", label: qsTr("Saved"), value: shot.substring(shot.lastIndexOf("/") + 1), duration: 2500 });
            break;
        case "screenshot-copy":
            osd.show({ value: qsTr("Frame copied") });
            break;
        case "screenshot-failed":
            osd.show({ icon: "video", label: qsTr("Screenshot"), value: qsTr("Couldn't save it") });
            break;
        case "sleep-timer":
            osd.show({ label: qsTr("Sleep timer"), duration: 2500,
                       value: player.sleepTimer < 0 ? qsTr("End of this file")
                            : player.sleepTimer > 0 ? qsTr("%1 minutes").arg(player.sleepTimer) : qsTr("Off") });
            break;
        case "sleep-soon":
            osd.show({ label: qsTr("Sleep timer"), value: qsTr("pausing in a minute"), duration: 4000 });
            break;
        case "sleep-done":
            osd.show({ label: qsTr("Sleep timer"), value: qsTr("Paused"), duration: 4000 });
            break;
        case "clip-saving":
            osd.show({ value: qsTr("Saving the clip…"), duration: 60000 });
            break;
        case "clip-saved":
            var clip = player.lastClip();
            osd.show({ label: qsTr("Saved"), value: clip.substring(clip.lastIndexOf("/") + 1), duration: 2500 });
            break;
        case "clip-empty":
            osd.show({ label: qsTr("Clip"), value: qsTr("Nothing to save yet") });
            break;
        case "clip-none":
            var from = actions.shortcut("loop-start"), to = actions.shortcut("loop-end");
            osd.show({ label: qsTr("Clip"), duration: 4000,
                       value: from && to ? qsTr("press %1 to start it, %2 to end it").arg(Format.isolate(from)).arg(Format.isolate(to))
                                         : qsTr("set where A-B repeat starts and ends") });
            break;
        case "clip-stream":
            osd.show({ label: qsTr("Clip"), value: qsTr("Not for streams") });
            break;
        case "clip-failed":
            osd.show({ label: qsTr("Clip"), value: qsTr("Couldn't save it") });
            break;
        case "aspect":
            var aspect = Format.aspect(player.get("video-aspect-override"));
            osd.show({ icon: "video", label: qsTr("Aspect ratio"), value: aspect === "no" ? qsTr("Original") : aspect });
            break;
        case "fill":
            osd.show({ icon: "fullscreen", label: qsTr("Fill the screen"), value: player.get("panscan") > 0 ? qsTr("On") : qsTr("Off") });
            break;
        case "rotate":
            osd.show({ icon: "video", label: qsTr("Rotation"), value: player.get("video-rotate") + "°" });
            break;
        case "brightness":
            osd.show({ icon: "video", label: qsTr("Brightness"), value: percent(player.get("brightness")) });
            break;
        case "contrast":
            osd.show({ icon: "video", label: qsTr("Contrast"), value: percent(player.get("contrast")) });
            break;
        case "saturation":
            osd.show({ icon: "video", label: qsTr("Saturation"), value: percent(player.get("saturation")) });
            break;
        case "picture-reset":
            osd.show({ label: qsTr("Picture adjustments"), value: qsTr("Off") });
            break;
        case "picture-back":
            osd.show({ label: qsTr("Picture adjustments"), value: qsTr("Back") });
            break;
        // A file starting: its place in the playlist and its name, and where
        // it picks up when it resumes.
        case "file":
        case "resume":
            osd.show({ value: placeInPlaylist() + mediaName()
                              + (kind === "resume" ? "  ·  " + qsTr("Resumed %1").arg(Format.time(player.position)) : ""),
                       duration: 3000 });
            break;
        // Moving the mouse over the picture shows what's playing, until the
        // controls step aside.
        case "hover":
            osd.show({ value: placeInPlaylist() + mediaName(), duration: settings.values["interface/hideDelay"] * 1000 });
            break;
        case "opening":
            osd.show({ value: qsTr("Opening…"), duration: 15000 });
            break;
        case "clipboard-empty":
            osd.show({ label: qsTr("Clipboard"), value: qsTr("Nothing to open") });
            break;
        }
    }

    Connections {
        target: actions
        function onWindowAction(id) { win.runWindowAction(id); }
    }

    Connections {
        target: desktop
        function onResizeBlockedByTiling(omarchy) {
            osd.kind = "window-size";
            osd.show({ label: qsTr("Tiled"),
                       value: omarchy ? qsTr("Press Super+T to float") : qsTr("Float the window to resize"),
                       duration: 2600 });
        }
    }

    Connections {
        target: player
        function onOsd(kind) { win.showOsd(kind); }
        function onOpeningChanged() {
            if (player.opening)
                win.showOsd("opening");
            else if (osd.kind === "opening")
                osd.hide();
        }
        // Opening something from the start screen goes fullscreen, if asked.
        function onIdleChanged() {
            if (!player.idle && settings.values["interface/startFullscreen"] && !win.fullscreen)
                win.toggleFullscreen();
        }
        // The last file is over: hold it, show the start screen, or close.
        function onFinished() {
            if (settings.values["playback/atEnd"] === "quit")
                win.close();
        }
    }

    // One Shortcut per action, rebuilt when the keymap changes.
    Instantiator {
        model: actions.list
        delegate: Shortcut {
            required property var modelData
            sequences: win.typing ? modelData.keys.filter(function (key) { return /^(F\d+|Alt\+.+|Ctrl\+(?![ACVXYZ]$)[A-Z])$/.test(key); })
                                  : modelData.keys
            context: Qt.ApplicationShortcut
            autoRepeat: !modelData.id.startsWith("window-size-")
                        && !["bookmark-toggle", "undo-seek", "save-clip", "save-recent", "sub-line-loop"].includes(modelData.id)
            enabled: !win.menuOpen && !win.settingsOpen && !win.goToOpen && !win.pickerOpen
                     && !win.sceneOpen && !win.subtitleSearchOpen
                     && (!win.sheetOpen || modelData.id === "shortcuts" || modelData.id === "quit")
            onActivated: actions.trigger(modelData.id)
        }
    }

    Timer {
        id: idleTimer
        interval: settings.values["interface/hideDelay"] * 1000
        onTriggered: win.pointerActive = false
    }

    Item {
        id: root
        anchors.fill: parent

        // Where the picture goes. mpv fills the whole window, and is told to
        // keep the video inside this rectangle.
        Item {
            id: videoArea
            anchors.left: parent.left
            anchors.right: win.playlistVisible ? playlistLoader.left : parent.right
            anchors.top: parent.top
            anchors.bottom: win.docked ? controlBar.top : parent.bottom

            function sync() {
                if (root.width <= 0 || root.height <= 0)
                    return;
                player.setVideoMargins(x / root.width, y / root.height,
                                       (root.width - x - width) / root.width,
                                       (root.height - y - height) / root.height);
            }

            onXChanged: sync()
            onYChanged: sync()
            onWidthChanged: sync()
            onHeightChanged: sync()
            Component.onCompleted: sync()

            // Under the mouse area, so clicks and the wheel work as on a video.
            Loader {
                anchors.fill: parent
                active: music.active
                sourceComponent: MusicView {}
            }

            Buffering {
                anchors.centerIn: parent
            }
        }

        MouseArea {
            id: pointer

            property point pressPoint
            property bool dragged: false
            property real wheelDelta: 0

            anchors.fill: parent
            hoverEnabled: true
            // A double-click on a recent file opens it with the first press;
            // the second isn't meant for the picture that takes its place.
            acceptedButtons: justPicked.running ? Qt.RightButton | Qt.MiddleButton
                                                : Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
            cursorShape: win.pointerActive || player.idle || player.paused ? Qt.ArrowCursor : Qt.BlankCursor

            onPositionChanged: (mouse) => {
                win.wake();
                if (!player.idle && (!osd.showing || osd.kind === "hover" || osd.kind === "file"))
                    win.showOsd("hover");
                if (!pressed || dragged || win.fullscreen || !(mouse.buttons & Qt.LeftButton))
                    return;
                if (Math.abs(mouse.x - pressPoint.x) + Math.abs(mouse.y - pressPoint.y) > 6) {
                    dragged = true;
                    win.startSystemMove();
                }
            }
            onPressed: (mouse) => {
                root.forceActiveFocus();
                pressPoint = Qt.point(mouse.x, mouse.y);
                dragged = false;
                win.wake();
            }
            onClicked: (mouse) => {
                if (mouse.button === Qt.RightButton) {
                    win.openMenu();
                } else if (mouse.button === Qt.MiddleButton) {
                    actions.trigger("mute");
                } else if (!dragged && !player.idle && settings.values["playback/clickPause"]) {
                    actions.trigger("play-pause");
                }
            }
            // The first click of the pair already paused; take it back.
            onDoubleClicked: (mouse) => {
                if (mouse.button !== Qt.LeftButton)
                    return;
                if (player.idle) {
                    picker.openMedia();
                    return;
                }
                if (settings.values["playback/clickPause"]) {
                    player.command(["cycle", "pause"]);
                    osd.hide();
                }
                win.toggleFullscreen();
            }
            onWheel: (wheel) => {
                win.wake();
                wheelDelta += wheel.angleDelta.y;
                var seeks = settings.values["playback/wheel"] === "seek";
                while (Math.abs(wheelDelta) >= 120) {
                    if (seeks)
                        actions.trigger(wheelDelta > 0 ? "seek-forward" : "seek-back");
                    else
                        actions.trigger(wheelDelta > 0 ? "volume-up" : "volume-down");
                    wheelDelta -= wheelDelta > 0 ? 120 : -120;
                }
            }
        }

        // Over the mouse area, so its recent files can be clicked; everything
        // else on it lets the mouse through.
        Loader {
            anchors.fill: videoArea
            active: player.idle && !player.opening
            sourceComponent: IdleScreen {
                onPicked: (path) => {
                    justPicked.restart();
                    player.openPaths([path]);
                }
            }
        }

        Timer {
            id: justPicked
            interval: Application.styleHints.mouseDoubleClickInterval
        }

        DropArea {
            anchors.fill: parent
            onDropped: (drop) => {
                if (drop.hasUrls) {
                    // Drop onto the queue to add, or onto the picture to play.
                    var queue = playlistLoader.visible && playlistLoader.contains(playlistLoader.mapFromItem(root, drop.x, drop.y));
                    player.open(drop.urls, queue);
                    drop.accept();
                }
            }
        }

        // Fullscreen only: the title on the left and the time of day on the
        // right, over a fade from the stage color.
        Item {
            id: topStrip
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 56
            visible: opacity > 0
            opacity: win.fullscreen && win.controlsShown && !player.idle ? 1 : 0

            Behavior on opacity {
                NumberAnimation { duration: 180 }
            }

            Rectangle {
                id: fade
                readonly property color tint: theme.stage
                anchors.fill: parent
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.rgba(fade.tint.r, fade.tint.g, fade.tint.b, 0.85) }
                    GradientStop { position: 1; color: Qt.rgba(fade.tint.r, fade.tint.g, fade.tint.b, 0) }
                }
            }

            Label {
                anchors.left: parent.left
                anchors.right: clock.left
                anchors.leftMargin: 18
                anchors.rightMargin: 18
                anchors.top: parent.top
                anchors.topMargin: 14
                text: player.title
                horizontalAlignment: Text.AlignLeft
                elide: Text.ElideRight
                color: theme.stageForeground
                font.pixelSize: 13
            }

            Label {
                id: clock
                anchors.right: parent.right
                anchors.rightMargin: 18
                anchors.top: parent.top
                anchors.topMargin: 14
                color: theme.stageMuted
                font.pixelSize: 13

                Timer {
                    interval: 1000
                    running: topStrip.visible
                    repeat: true
                    triggeredOnStart: true
                    onTriggered: clock.text = new Date().toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
                }
            }
        }

        Osd {
            id: osd
            shadow: win.textShadow
            x: videoArea.x + 18
            maxWidth: videoArea.width - 36
            y: win.fullscreen && topStrip.opacity > 0 ? 50 : 18
        }

        Loader {
            active: win.infoVisible && !player.idle
            x: osd.x
            y: osd.y + osd.implicitHeight + Math.round(osd.size * 0.8)
            sourceComponent: PlaybackInfo {
                maxWidth: osd.maxWidth
                layer.effect: win.textShadow
                layer.enabled: win.textShadow !== null
            }
        }

        // Errors stay up until the next file plays or they're clicked away.
        Card {
            id: errorBanner
            visible: player.error !== ""
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: controlBar.top
            anchors.bottomMargin: 18
            width: Math.min(root.width - 48, errorText.implicitWidth + 36)
            height: errorText.implicitHeight + 32
            edge: theme.error

            Label {
                id: errorText
                anchors.centerIn: parent
                width: Math.min(implicitWidth, root.width - 88)
                text: player.error
                color: theme.stageForeground
                wrapMode: Text.WordWrap
                font.pixelSize: 14
                font.bold: true
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: player.clearError()
            }
        }

        Loader {
            id: playlistLoader
            active: win.playlistVisible
            visible: active
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: win.docked ? controlBar.top : parent.bottom
            width: desktop.playlistWidth(root.width)
            sourceComponent: PlaylistPanel {
                onCloseRequested: win.playlistVisible = false
            }
        }

        ControlBar {
            id: controlBar
            anchors.left: parent.left
            anchors.right: parent.right
            y: win.controlsShown ? root.height - height : root.height
            floating: !win.docked
            fullscreen: win.fullscreen
            playlistOpen: win.playlistVisible
            opacity: win.controlsShown ? 1 : 0
            visible: opacity > 0
            onMenuRequested: (source) => win.openMenu(source)

            Behavior on y {
                enabled: !win.docked
                NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
            }
            Behavior on opacity {
                enabled: !win.docked
                NumberAnimation { duration: 180 }
            }
        }
    }

    // Minimal desktops may have no portal. Load Qt's picker only on failure.
    readonly property bool pickerOpen: localPicker.item !== null && localPicker.item.visible
    Loader {
        id: localPicker
        active: false
        source: "qrc:/LocalFilePicker.qml"
    }

    Connections {
        target: picker
        function onFailed(message, append, folder) {
            const first = !localPicker.active;
            localPicker.active = true;
            if (!localPicker.item) {
                player.reportError(message);
                return;
            }
            if (first)
                localPicker.item.currentFolder = folder;
            localPicker.item.append = append;
            localPicker.item.open();
        }
    }

    Loader {
        id: menuLoader
        active: false
        sourceComponent: MasterMenu { canSizeVideo: win.canSizeVideo }
    }

    Loader {
        id: sheetLoader
        active: false
        sourceComponent: ShortcutSheet {}
    }

    Loader {
        id: goToLoader
        active: false
        sourceComponent: GoToTime {}
    }

    Loader {
        id: subtitleLoader
        active: false
        sourceComponent: SubtitleSearch {}
    }

    Loader {
        id: sceneLoader
        active: false
        sourceComponent: SceneBrowser {}
    }

    Loader {
        id: settingsLoader
        active: false
        sourceComponent: SettingsPage {}
    }
}
