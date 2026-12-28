# OmaPlayer

OmaPlayer is a Linux media player built with C++, Qt Quick and libmpv in a
single binary. It follows Omarchy's theme and language live where available.
Keep it usable across desktops, monitors, GPUs, themes and file types.

## The four rules

Check every feature against these.

1. **Habits carry over.** The default keys, the right-click master menu, the
   docked bar, the Tab info panel, wheel-for-volume, and click-to-pause are
   what Windows media player veterans already expect.
2. **The theme is the skin.** No colour is ever hard-coded in the interface.
   Everything comes from `Theme`, including desktop defaults and the user's
   chosen palette. Corners follow Hyprland's rounding where available.
   No yellow, no brand colours.
3. **Never slower than mpv.** We add a face, not a layer. Anything that costs
   frames is opt-in, and startup is measured (see below).
4. **Video first.** No splash and no nags. Controls step aside in fullscreen.

Two more from the owner: the right-click menu holds **actions** on what's
playing (tracks, aspect, seeks), and Settings holds **configuration**. A
preference never goes in the menu. And no feature is worth its weight if it's
frivolous (margin nudging, skins, 3D): skip it.

## Naming

The word "PotPlayer" appears only in `README.md` and in promotional copy.
Never use it in the app: not in strings, identifiers, settings values,
comments, the `.desktop` file, or the package metadata. The default keymap is
called "omaplayer"; the alternative is "mpv".

## Layout

```text
omaplayer.pro            qmake project (Qt + pkg-config mpv)
bin/build bin/test bin/install
src/main.cpp             app setup; hands C++ objects to QML
src/player.{h,cpp}       the libmpv handle: state as properties, async commands, folder playlist
src/videorenderer.{h,cpp} draws mpv into the window's own framebuffer, under the QML scene
src/actions.{h,cpp}      the action table: every action, both keymaps, menu groups
src/settings.{h,cpp}     preferences: stored, applied to mpv, undoable per session; key bindings
src/textencoding.{h,cpp} subtitle bytes → text: BOM/UTF-8/UTF-16, then every legacy codepage scored
src/subtitles.{h,cpp}    finds subtitle files beside a video, decodes them to UTF-8 in the cache
src/sami.{h,cpp}         SMI files: one SRT per language class (KRCC, ENCC, …)
src/theme.{h,cpp}        Omarchy palette + Hyprland rounding, followed live
src/clipsaver.{h,cpp}    the A-B range as a file, copied by ffmpeg
src/music.{h,cpp}        a song's title, artist, album, and cover, for MusicView
src/thumbnailer.{h,cpp}  the timeline's previews: a second, low-priority mpv on a thread
src/translator.{h,cpp}   Omarchy language, followed live; catalogs in src/i18n/
src/portalfilepicker.*   open dialogs through xdg-desktop-portal
src/mpris.{h,cpp}        MPRIS on the session bus: media keys, playerctl, the Omarchy bar
src/desktop.{h,cpp}      the window on Hyprland: picture in picture, the noidle tag
src/Main.qml             the window: layout, shortcuts, mouse, OSD wording
src/*.qml                one component per file (ControlBar, SeekBar, Osd, IdleScreen,
                         PlaylistPanel, MusicView, PlaybackInfo, MasterMenu, ShortcutSheet, SettingsPage,
                         GoToTime, SceneBrowser, SubtitleSearch, Buffering, RecentFile, Card…)
src/resources.qrc        every QML file, icon, and catalog, compiled in
tests/                   Qt Test suite, offscreen
pkgbuild/                PKGBUILD, .desktop, icon
```

## How the pieces fit

- **Rendering.** Qt Quick is forced onto OpenGL. `VideoRenderer` creates the
  mpv render context on `sceneGraphInitialized` and renders in
  `beforeRenderPassRecording` into whatever framebuffer Qt has bound, so the
  video sits underneath the controls with no intermediate texture copy.
  Files asked for before the context exists wait in `Player` (`setVideoReady`).
- **Placement.** mpv always fills the window. Docked controls and the playlist
  panel move the picture with `video-margin-ratio-*` (see `videoArea.sync()`),
  instead of resizing a video item.
- **Actions.** Add a row to `Actions::specs()` and the feature is in the
  keymaps, the master menu, the shortcut sheet, the idle cheat sheet, and the
  tooltips. `Kind::Mpv` rows are plain mpv commands; their `osd` names what the
  corner message reports once mpv has applied the command.
- **Settings.** Add a `Spec` in `Settings::specs()`, apply it in
  `Settings::apply()` (or read it from QML via `settings.values[key]`), and add
  a row on the matching page in `SettingsPage.qml`.
- **Subtitles.** mpv never looks for or decodes subtitle files (`sub-auto=no`,
  `sub-codepage=utf-8`). On `FILE_LOADED`, `Player::loadSubtitles` finds them
  (`Subtitles::besides`), `Subtitles::prepare` decodes each with
  `TextEncoding::decode` (SMI through `Sami::convert`) into
  `~/.cache/omaplayer/subtitles`, and they're added with `sub-add`, the one in
  the preferred language selected. The detector's tests are the spec: add a
  row to `encodingsAreDetected` for any file that ever decodes wrong.
  `OMAPLAYER_DEBUG_ENCODING=1` prints every candidate's score.
- **Subtitle search.** Only opening the search runs ffmpeg to extract the
  selected local text track. Sidecars use the decoded copy. Timing includes
  the user's subtitle delay once. Looping a line uses the existing A-B loop.
- **Subtitle sync by ear.** `Player::markSubtitle` keeps where a line was heard
  and where it was seen; the second of the two sets `sub-delay` to the gap.
  Marks over 30 s apart, or from another track or file, don't pair.
- **Language.** `Translator` follows Omarchy's language unless Settings ›
  Language overrides it (`interface/language`); subtitle preferences follow
  whichever is in effect. Catalogs: `src/i18n/<code>.json`, keyed by English.
- **Startup.** Menus, sheets, settings, the info panel, the playlist, and
  tooltips load on first use. mpv's built-in Lua scripts are off; the yt-dlp
  hook loads 1.5 s after launch, or at once when a URL is opened.
- **One window.** The first instance listens on a local socket
  (`omaplayer-<uid>`); later launches with files hand them over and exit,
  unless Settings › Playback says to open a new window each time.
- **Recent files.** `Settings` keeps the last ten under `state/recent`, with
  each one's title, position, and duration in `state/recentDetails` (written on
  `Player::fileLeft`), and the start screen lists them. mpv's watch-later files
  do the resuming; these positions are only for show.
- **Playlist.** Rows are rebuilt whenever mpv reports the playlist, so dragging
  one belongs to the panel, not the row, and follows mpv's entry `id`. After a
  drop the rows hold their new places until mpv confirms the move. The box
  above them narrows the rows, each keeping its place in the playlist (`at`);
  dragging is off meanwhile, and `Main.qml` leaves plain keys to the box.
- **Screen awake.** While a video plays, `Desktop::setAwake` tags the window
  `noidle` through hyprctl, which Omarchy's Hyprland rules turn into an idle
  inhibitor. GNOME uses SessionManager directly to pass the app ID. Other
  desktops use the portal. Close the request on pause or quit.
- **Picture in picture.** `Desktop::setPictureInPicture` does what Omarchy's
  own pop-out (Super+O) does to the window (float, size, move, pin, `pop`
  tag), to a corner sized by `Desktop::cornerFor`. Hyprland's Lua dispatchers
  first, the classic ones as a fallback. Never probe a dispatcher without a
  `window =`: it acts on whatever window has focus.
- **MPRIS.** `Mpris` claims `org.mpris.MediaPlayer2.omaplayer` (or an
  `.instance<pid>` name for a second window) and announces property changes
  as Player emits them. Omarchy's media keys and bar go through it. Test it
  with `busctl --user`; playerctl isn't installed on Omarchy.
- **Updates.** `install.sh` drops a hook in
  `~/.config/omarchy/hooks/post-update.d/omaplayer`, which `omarchy-update`
  runs: it installs the latest release when it's newer.
- **Screenshots.** Through libmpv, mpv can't read back a hardware-decoded
  frame, so with hwdec active `Player::screenshot` opens the same moment in a
  short-lived software-only mpv on a thread and takes the picture there.
- **Clips.** `Player::saveClip` hands the A-B range or the last 30 seconds
  to `ClipSaver`, which runs
  ffmpeg with `-c copy` into a hidden file and renames it when it's whole. The
  source's container is kept, or mkv when that fails. A copy starts on a
  keyframe: MP4 and MOV hide the lead-in, others show it. MPEG streams have
  their keyframe looked up with ffprobe first, or the clip opens without video.
- **Sleep timer.** `Player` counts down and pauses; the pause lets the screen go
  off. "End of this file" is mpv's `keep-open=always`, put back only when
  playback goes on (`applyKeepOpen`): taken back at the end, mpv moves to the
  next file at once.
- **Music.** With sound and no video but cover art, `MusicView` covers the
  picture. `Music` takes the cover mpv found: a file beside the song as it is,
  one inside it through ffmpeg. The last song stays up until the next one's
  tracks are known. Lyrics are the subtitle track's text, since mpv's own
  subtitles are underneath. A song doesn't keep the screen awake.
- **Timeline previews.** `Thumbnailer` starts a second mpv the first time the
  pointer is on the timeline: software decoding, keyframes only, shrunk in the
  filter chain, on niced threads so playback comes first. Only the newest
  moment is asked for, pictures are cached by timeline slot, and the mpv goes
  20 s after the last request. Scene browsing uses the same worker for exact
  samples one at a time. Local files only.
  mpv's screenshot conversion cuts HDR off at 100 nits, so for PQ and HLG files
  (known from the first picture) the filter chain tone maps the shrunk picture
  itself; if that fails, the file's pictures stay plain.
- **Corner messages.** `Player::osd(kind)` names what changed; `Main.qml`'s
  `showOsd` words it. Every kind reads mpv's value at that moment with
  `player.get()`, so the message always matches what happened.

## Design language

- The interface uses Inter, Adwaita Sans or the system sans-serif by default on
  every desktop. Settings › Appearance overrides the interface font and theme
  for this player only. Subtitle fonts are independent.
- Stage colours (`theme.stage*`) for anything on or beside the picture: the bar,
  OSD, info panel, playlist, and idle screen. They're always the palette's darkest
  surface, even in light themes. Menus, sheets, and settings follow the theme
  as it is.
- Corner messages are one bold line, "Label: value", in the accent, outlined
  in the stage colour, top left, sized from the window height. Seeks name
  the action ("Forward 5 Seconds: …"). They aren't customizable, on purpose.
- The Tab info panel is bold labels with each value in a palette colour
  (`theme.green`, `blue`, `cyan`, `magenta`, `orange`; never yellow).
- Boxes (menus, tooltips, dialogs, the shortcut sheet, the error banner) are
  `Card`s, drawn like Omarchy's own popups: a 2px accent border, a near-solid
  surface, Hyprland's rounding, bold text, no small caps.
- The right-click menu's boxes are all `SubMenu`s and its rows `MenuEntry`s.
  The highlight is a plain fill whose corners run parallel to the border's;
  a row whose submenu is in use fades, so only one row reads as current.
  `MasterMenu.sections` names the actions that get a dividing line above.
- A narrow bar drops things in `ControlBar.stepAside`'s order; anything new on
  the bar gets a place in it. Play, the clock, fullscreen, and the menu stay.
- The timeline marks A-B repeat with brackets, like the keys that set it, and
  shows read-ahead only for streams.
- Settings follows Omarchy Control with a search header, change count and Undo
  all, a grouped sidebar, framed cards on `theme.surface`, and a keycap footer.
  Search moves to the sidebar in narrow windows.
- Accent sparingly: progress, the playing row, toggles that are on, selection.

## Loop

1. `bin/build`, then `build/omaplayer FILE`.
2. `bin/test` after any backend change. Tests use `Player::Output::None`
   (decode without a window) and generate clips with ffmpeg.
3. Look at it. The offscreen platform has no OpenGL, so offscreen screenshots
   go through a harness that uses `Player::Output::None` and grabs the window
   (no picture, everything else real). Real video needs a real screen.
4. Startup timing: `QT_LOGGING_RULES="omaplayer.timing.info=true" build/omaplayer FILE`
   prints `main`, `qml loaded`, `render context`, `file loaded`, and `first frame` timestamps.
   mpv's own log: `OMAPLAYER_MPV_LOG=v`. Extra mpv options: `OMAPLAYER_MPV_OPTIONS="a=b;c=d"`.
   A real frame, video included, without a screen capture tool:
   `OMAPLAYER_GRAB=shot.png:3000 build/omaplayer FILE` saves the window after 3 s and quits.
   `OMAPLAYER_DO=info,screenshot:2000` runs actions after 2 s, as if their keys were pressed;
   `menu@6000,next-subtitle@9000` times each one.
   `XDG_CONFIG_HOME=/tmp/x` gives a run its own settings, and
   `OMAPLAYER_THEME=/tmp/t` its own theme (with `/tmp/t/theme` linked to a
   theme in `/usr/share/omarchy/themes`). Qt sends warnings to
   the journal unless `QT_FORCE_STDERR_LOGGING=1`.
5. `bin/install` builds and installs the package so it's in the launcher.

## OpenGL trap met here

Qt leaves its own GL state behind between frames (blending above all). mpv
assumes defaults, so `VideoRenderer::render()` resets blend, depth, stencil,
scissor, cull, and the colour mask before every `mpv_render_context_render`.
Without it the picture is black while playing and off-colour when paused,
while mpv's background still draws, which makes it look like a sizing bug.

## Qt Quick traps met here

- A `TextInput`'s `implicitHeight` is read-only; wrap it in an Item.
- JS objects in a Repeater model lose identity; compare rows by `key`.
- `Qt.color()` doesn't exist; take `r/g/b` from a typed `color` property.
- `theme.*` are strings; use a `color` property before reading `hslLightness`.
- An `id` shadows a function of the same name in that file (`clock`).
- mpv reads options back as nodes: `"no"` comes back as `false` (or `-2` for
  `video-aspect-override`), so compare loosely.
