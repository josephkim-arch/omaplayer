<div align="center">

<img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@main/pkgbuild/omaplayer.svg" width="88" alt="">

# OmaPlayer

**Born on Omarchy. Now for every Linux distro.**

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@v1.5.0/docs/hero-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@v1.5.0/docs/hero-light.svg">
  <img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@v1.5.0/docs/hero-light.svg" width="860" alt="Best player on Windows: PotPlayer. Opinion? Yes. Debatable? No. Best player on Linux: OmaPlayer.">
</picture>

<p>
  <strong>9 Linux environments. Zero failed tests. Zero skipped.</strong><br>
  Omarchy · Arch Linux · CachyOS · Ubuntu · Fedora · Debian · openSUSE<br>
  GNOME · KDE Plasma · Hyprland · Wayland · X11
</p>

<p>
  <strong>Just 965 KiB.</strong> The compressed x86-64 Arch package fits under 1 MiB.<br>
  <a href="#install"><strong>Install OmaPlayer</strong></a> · <a href="#tested-across-linux">How we tested 1.5</a>
</p>

<a href="https://github.com/josephkim-arch/omaplayer/releases/download/v1.5.0/omaplayer-demo.mp4"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@v1.5.0/docs/demo.webp" width="860" alt="OmaPlayer 1.5 in action on Linux"></a>

<a href="https://github.com/josephkim-arch/omaplayer/releases/download/v1.5.0/omaplayer-demo.mp4"><strong>Watch OmaPlayer 1.5 with sound</strong> · 1 min 50 sec · 1080p60</a>

</div>

## Why OmaPlayer

**PotPlayer's shortcuts, Omarchy's looks and mpv under the hood.**

- **Your hands already know it.** PotPlayer's keys, the right-click master menu,
  the docked bar, Tab for info, and the wheel for volume. The Linux classics
  (`Ctrl+,`, `Ctrl+Q`, `F11`) work too, and every key can be rebound.
- **Music looks like music.** A song shows its cover, title, artist, and album,
  with lyrics when there's an `.lrc` file beside it.
- **The PotPlayer toolbox, minus the bloat.** A-B repeat, clips,
  go to time, screenshots, brightness and contrast on the keyboard, audio sync, chapters,
  a second subtitle for learning languages, and one window for every file you
  open. No skins, no ads, no add-on store.
- **Your theme is the skin.** Follow Omarchy's theme live or your desktop's
  light or dark preference. Pick a different theme and font for OmaPlayer
  in Settings. The controls around the picture always stay dark.
- **At home on your desktop.** Media keys, headphone buttons and desktop
  playback controls work out of the box. Press `P` for picture-in-picture.
  On Omarchy it pins to a corner, and `omarchy-update` keeps the player current.
- **mpv speed, no compromise.** Hardware decoding, video drawn straight into the
  window, folder playlists, resume where you left off, and YouTube by URL.
- **Subtitles never come out garbled.** Any encoding, any language. See below.
- **Speaks your language:** English, 한국어, 日本語, 简体中文, 繁體中文.

<p align="center">
  <a href="docs/screenshots/playback.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/playback.webp" width="820" alt="OmaPlayer 1.5 playing DHH on the Lex Fridman Podcast with the Starship theme and docked controls"></a>
</p>

## What's new in 1.5

**Window sizing in 1.5.1.** Press **1**, **2**, **3** or **4** for 50%, 100%,
150% or 200% of the video's native size. At 100%, a 1080p picture gets
1920 × 1080 pixels even on a scaled display, provided it fits. Larger sizes
stop at the edge of the work area. On Hyprland, these keys only resize
floating windows. If the player is tiled, a hint appears at the top left
and the layout stays put. On Omarchy, press **Super+T** to float the
window, then press a size key. **Super+T** tiles it again.

**Settings → Appearance** changes the theme and interface font immediately.
Auto uses Inter, Adwaita Sans or the system sans-serif font, in that order.
Subtitle fonts stay independent. Pick Tokyo Night or Catppuccin Latte on
any desktop, choose an installed Omarchy palette, or put a `colors.toml` in
`~/.config/omaplayer/themes/<name>/`. Choose **Auto** to follow the desktop again.

Press **B** to bookmark a moment in a local file. Click the diamond above the
timeline to return to it, or press B there to remove it. Bookmarks survive a
restart and stay in your settings, leaving the video untouched.

**Shift+PgUp** and **Shift+PgDn** step through bookmarks and chapters in time
order. The same list is under **Right-click → Seek**. Jumped too far?
**Alt+Left** undoes a seek (`Shift+Backspace` in the mpv layout).

**Alt+E** searches the words in a movie. Type a few words in any order, then
use **↑** or **↓** and **Enter** to jump. **Shift+Enter** loops the line.
It reads the selected text track or a single available track, including
subtitle files beside the video. The search runs locally when opened.

**Shift+Z** shows twelve frames across a local video. Click one or pick it
with the arrow keys and **Enter**. For small adjustments, hold **Shift**
and drag anywhere on the timeline to scrub from the current position.

**Ctrl+Shift+S** saves the last 30 seconds of a local file, or everything
so far near the beginning. It leaves the playhead and A-B loop alone.
Clips copy the original streams on demand. Some formats include a short
lead-in from the preceding keyframe.

Right-click a playlist entry and choose **Play Next**, or find it with
**Ctrl+F** and press **Shift+Enter**. Drop files on the open playlist to
queue them or on the picture to play them now. Subtitle files still attach
to the current video.

## Tested across Linux

We built 1.5.0 against each distro's own Qt and mpv packages on a shared Linux kernel. The **122-test
suite passed in all nine x86-64 environments**.

| Linux | Versions tested |
|---|---|
| Omarchy, Arch Linux, CachyOS | Omarchy 4.6.3 and both rolling releases |
| Ubuntu | 24.04 LTS and 26.04 LTS |
| Debian | 12 and 13 |
| Fedora | 44 |
| openSUSE | Tumbleweed |

We expanded the suite to **127 tests** for the final builds on Omarchy,
Ubuntu 24.04 and Debian 13. **Every test passed. None skipped.**

We also ran GNOME 46 and KDE Plasma 6.3 in isolated sessions, each on
Wayland and X11, and played video on Hyprland with NVIDIA hardware decoding. We checked actual frame
colors, hit the media keys, searched subtitles and took picture-in-picture
from fullscreen back to the original window size.

For **1.5.1**, all **131 tests** passed on Omarchy. We tried all four size
keys in Hyprland's Dwindle layout and verified that the tile stayed put.
With the player floating at 160% display scaling, the 100% preset gave
a 1920 × 1080 video exactly 1920 × 1080 pixels, or 1080 × 1920 after a
quarter turn.

<p align="center">
  <a href="docs/screenshots/gnome.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@v1.5.0/docs/screenshots/gnome.webp" width="49%" alt="OmaPlayer 1.5 playback settings on Ubuntu with GNOME"></a>
  <a href="docs/screenshots/plasma.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@v1.5.0/docs/screenshots/plasma.webp" width="49%" alt="OmaPlayer 1.5 appearance settings on Debian with KDE Plasma"></a>
  <br>Ubuntu on GNOME · Debian on KDE Plasma
</p>

Testing caught a KDE file picker that hid every video and a GNOME session that
could let the screen sleep during playback. We fixed both and ran the checks
again.

**How does the Arch download fit under 1 MiB?** OmaPlayer shares the Qt,
mpv and FFmpeg libraries on your system. The package size excludes those
dependencies. On other distros you can [build from source](#build).

## Install

Copy and paste this into a terminal:

```sh
curl -fsSL https://raw.githubusercontent.com/josephkim-arch/omaplayer/main/install.sh | bash
```

If GitHub's raw CDN returns an error (e.g. `503`), use the jsDelivr mirror:

```sh
curl -fsSL https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@main/install.sh | bash
```

**Omarchy, Arch and CachyOS** get the prebuilt pacman package from the
[latest release](https://github.com/josephkim-arch/omaplayer/releases/latest)
for x86_64 or aarch64. On Omarchy, `omarchy-update` keeps it current.
Use `sudo pacman -R omaplayer` to remove it.

**Ubuntu, Debian, Fedora and openSUSE** use their own packages for Qt and mpv.
The installer asks to install dependencies, compiles the release, and adds
`~/.local/bin/omaplayer` and a launcher for your user. Run it again to update.
To uninstall, remove that binary and two files from `$XDG_DATA_HOME`
(normally `~/.local/share`). The files are `applications/omaplayer.desktop`
and `icons/hicolor/scalable/apps/omaplayer.svg`. Settings and bookmarks are kept.

Add `-s -- --git` after `bash` for the latest from `main`, or `-s -- --build`
to compile the release on Arch.

**Other Linux distributions** can use the same installer after installing
the dependencies below. Codec support follows the system's mpv and FFmpeg.
On openSUSE, H.264 playback may require the real OpenH264 library from the
distribution's OpenH264 repository. OmaPlayer asks GNOME, Omarchy or the
desktop portal to keep the display awake during video playback.
Wayland compositors decide window placement and whether
picture-in-picture can stay on top.

## Smart subtitles

Most subtitle files were saved on Windows in an old codepage, and players that
guess the encoding get them wrong. OmaPlayer reads each file and picks the
encoding whose text reads like real language: Korean, Japanese, Chinese,
Cyrillic, Greek, Hebrew, Arabic, Turkish, European, and more. It's tested on
70+ real lines down to a single word, with no hint.

- **Where PotPlayer slips.** On an English Windows, PotPlayer shows a Korean
  SMI saved in CP949 as gibberish, because it trusts the system codepage.
  OmaPlayer reads the text itself, whatever the system language.
- **SMI files get every language.** Korean and English classes become separate
  tracks instead of one jumbled track.
- **Stream captions in your language**, the site's own translations included.
- **Drop a subtitle on the window** to add it.

한글 자막 지원됩니다 · 日本語字幕に対応 · 支持简体中文字幕 · 支援繁體中文字幕

<p align="center">
  <a href="docs/screenshots/shot-subtitles.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/shot-subtitles.webp" width="820" alt="OmaPlayer 1.5 subtitle settings for language, a second track, encoding and text style"></a>
</p>
<p align="center">
  <a href="docs/screenshots/shot-info.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/shot-info.webp" width="820" alt="OmaPlayer 1.5 playback info showing hardware decoding, frame rate and audio details over the interview"></a>
</p>
<p align="center">
  <a href="docs/screenshots/shot-keyboard.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/shot-keyboard.webp" width="820" alt="OmaPlayer 1.5 keyboard settings with the OmaPlayer and mpv layouts and editable shortcuts"></a>
</p>
<p align="center">
  <a href="docs/screenshots/shot-language.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/shot-language.webp" width="820" alt="OmaPlayer 1.5 language settings with the system language selected"></a>
</p>

## Keys

<details>
<summary>The default layout (an mpv layout is one click away in Settings)</summary>

| | |
|---|---|
| `Space` | Play / pause |
| `←` `→` · `Ctrl+←` `Ctrl+→` · `Shift+←` `Shift+→` | Seek 5 s · 30 s · 1 min (adjustable) |
| `Backspace` · `Ctrl+Backspace` · `Shift+Backspace` | To the start · middle · 30 s before the end |
| `G` / `Ctrl+G` | Go to a time |
| `Shift+Z` · `Shift+drag` on timeline | Browse scenes · fine scrub from the playhead |
| `Alt+←` | Undo seek |
| `B` · `Shift+PgUp` `Shift+PgDn` | Toggle bookmark · previous / next bookmark or chapter |
| `[` `]` · `\` | A-B repeat: start, end · off |
| `Ctrl+T` | Sleep timer: 15 to 90 minutes, or the end of the file |
| `Ctrl+S` | Save the A-B range as a clip in your Videos folder, without re-encoding |
| `Ctrl+Shift+S` | Save the last 30 seconds |
| `PgUp` `PgDn` · `Ctrl+PgUp` `Ctrl+PgDn` | Previous / next file · chapter |
| `D` `F` · `X` `C` `Z` | Frame back / forward · slower / faster / normal speed |
| `↑` `↓` · `M` · `A` | Volume · mute · next audio track |
| `<` `>` · `Shift+N` | Audio sync · even out loudness |
| `L` · `Alt+H` | Next subtitle · show or hide |
| `Alt+E` · `Enter` / `Shift+Enter` | Find in subtitles · jump to / loop the result |
| `Insert` · `\` | Loop the current subtitle line · stop looping |
| `Home` `End` · `Ctrl+Home` | Previous / next subtitle line · replay this one |
| `,` `.` · `/` | Subtitles earlier / later · reset sync |
| `H` · `S` | Sync by ear: press one when you hear a line, the other when you see it |
| `Alt+↑` `Alt+↓` · `Alt+PgUp` `Alt+PgDn` | Subtitles up / down · bigger / smaller |
| `W` `E` · `R` `T` · `Y` `U` · `I` `O` · `Q` | Brightness · contrast · saturation · hue · all off / back |
| `Ctrl+Enter` · `Ctrl+F6` · `Ctrl+Z` | Fill the screen · next aspect ratio · mirror |
| `Ctrl+E` / `K` · `Ctrl+C` | Save a screenshot · copy the frame |
| `Enter` / `Alt+Enter` / `F11` · `Esc` | Fullscreen · leave it |
| `1` · `2` · `3` · `4` | Windowed video at 50% · 100% · 150% · 200% |
| `Tab` · `P` | Playback info · picture in picture |
| `F6` / `Ctrl+L` · `Ctrl+F` | Playlist · find in it |
| `Shift+Enter` in playlist search | Play the selected entry next |
| `F5` / `Ctrl+,` | Settings |
| `Ctrl+O` · `Ctrl+V` · `Ctrl+Y` | Open a file · open from the clipboard · reopen the last file |
| `F4` · `Ctrl+Q` | Close the file · quit |
| `?` | Every shortcut |

Mouse: click to pause, double-click for fullscreen, wheel for volume,
right-click for the menu (pick a subtitle or audio track, a chapter, an aspect ratio,
and every action above), click the clock to show time remaining, and drag a file in the
playlist to reorder it.

</details>

## Build

Requires a C++17 compiler, make, pkg-config, Qt 6.4+ with qmake6, Qt Quick
(Controls, Dialogs, Layouts and Shapes), SVG, D-Bus, OpenGL, libmpv development
files (mpv 0.35+), FFmpeg and xdg-utils. Install the Qt Wayland plugin for
Wayland. Stream URLs also need yt-dlp.

```sh
bin/install-deps   # packages on Arch, Debian, Ubuntu, Fedora and openSUSE
bin/build          # build/omaplayer
bin/test           # Qt tests, including playback and MPRIS with a session bus
bin/test-video     # optional real-frame check with Xvfb, xauth, dbus-run-session and Mesa
bin/install        # pacman on Arch, per-user elsewhere
bin/install --user # per-user on any distro
```

Set `JOBS=4` to limit the number of parallel compiler jobs.
For Korean, Japanese and Chinese text, install a font covering those scripts,
such as Noto Sans CJK, if your desktop doesn't already have one.

C++ and Qt Quick around libmpv. See [`AGENTS.md`](AGENTS.md) for how it fits together.

## Credits

- **[@somnten](https://github.com/somnten)** — timeline previews (with HDR tone mapping), recent files, playlist drag-to-reorder and search, chapter list, subtitle sync by ear, A-B clip saving, sleep timer, music view, and UI polish.

- The demo and screenshots feature [DHH on the Lex Fridman Podcast, episode 501](https://www.youtube.com/watch?v=NYFGCESmikA).
- Linux artwork in the demo comes from [Omarchy](https://omarchy.org/), [CachyOS](https://cachyos.org/) and [Devicon](https://devicon.dev/).

## License

GPL-3.0. Parts adapted from Omacut and Monologue are MIT. See [`NOTICE`](NOTICE).
