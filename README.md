<p align="center">
  <a href="#install"><strong>Install</strong></a> &emsp;
  <a href="https://github.com/josephkim-arch/omaplayer/releases/download/v1.5.0/omaplayer-demo.mp4">Watch demo</a> &emsp;
  <a href="#screenshots">Screenshots</a>
</p>

<h1 align="center">
  <a href="docs/hero.webp">
    <picture>
      <source media="(max-width: 679px), (min-width: 768px) and (max-width: 959px)" srcset="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@1a9c156e69d8c51a225929356e4bb847f5b6d64f/docs/hero-mobile.webp">
      <img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@1a9c156e69d8c51a225929356e4bb847f5b6d64f/docs/hero.webp" width="100%" alt="OmaPlayer. Born on Omarchy. Now for every Linux distro.">
    </picture>
  </a>
</h1>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@1a9c156e69d8c51a225929356e4bb847f5b6d64f/docs/comparison-dark.webp">
    <source media="(prefers-color-scheme: light)" srcset="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@1a9c156e69d8c51a225929356e4bb847f5b6d64f/docs/comparison-light.webp">
    <img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@1a9c156e69d8c51a225929356e4bb847f5b6d64f/docs/comparison-light.webp" width="400" alt="Best player on Windows: PotPlayer. Opinion? Yes. Debatable? No. Best player on Linux: OmaPlayer.">
  </picture>
</p>

## Install

```sh
curl -fsSL https://raw.githubusercontent.com/josephkim-arch/omaplayer/main/install.sh | bash
```

**1.24 MiB** Arch package (x86-64) · **148 tests passed** on Omarchy · [Tests across Linux](#tested-across-linux)

- On **Omarchy, Arch and CachyOS**, the installer downloads a [pacman package](https://github.com/josephkim-arch/omaplayer/releases/latest) for x86-64 or ARM64.
- On **Ubuntu, Debian, Fedora and openSUSE**, it builds OmaPlayer with your system’s Qt and mpv.

<details>
<summary>Mirror, updates and uninstall</summary>

If GitHub returns `503`, try the mirror.

```sh
curl -fsSL https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@main/install.sh | bash
```

- **Update** with `omarchy update` on Omarchy. Elsewhere, rerun the installer.
- **Remove the Arch package** with `sudo pacman -R omaplayer`.
- **Remove a per-user install** by deleting `~/.local/bin/omaplayer`, `applications/omaplayer.desktop` and `icons/hicolor/scalable/apps/omaplayer.svg`. The last two are under `$XDG_DATA_HOME` (usually `~/.local/share`).

</details>

<p align="center">
  <a href="https://github.com/josephkim-arch/omaplayer/releases/download/v1.5.0/omaplayer-demo.mp4"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@v1.5.0/docs/demo.webp" width="860" alt="OmaPlayer demo"></a>
  <br>
  <a href="https://github.com/josephkim-arch/omaplayer/releases/download/v1.5.0/omaplayer-demo.mp4"><strong>Watch with sound</strong> · 1 min 50 sec · 1080p60</a>
</p>

## Playback

OmaPlayer pairs **PotPlayer’s shortcuts** with **mpv’s playback engine**.
Click to pause, double-click for fullscreen, scroll for volume and right-click for tracks and controls.

- **Video** resumes where you left off. Press `P` for picture in picture.
- **Subtitles** load automatically, even in older encodings. Files such as `Movie.ar.srt` and `Movie.pt-BR.sdh.srt` follow your language preferences. Search dialogue with `Alt+E` or show two languages at once.
- **Music** shows album art and synced lyrics from a matching `.lrc` file.
- **Settings → Appearance** lets you follow your desktop theme or pick a theme and font.
- **Settings → Language** follows your desktop or lets you choose from 46 options. The interface switches immediately, including right-to-left layouts.

<p align="center">
  <a href="docs/screenshots/playback.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/playback.webp" width="100%" alt="OmaPlayer playing DHH on the Lex Fridman Podcast with docked controls"></a>
</p>

<details>
<summary>Keyboard shortcuts</summary>

| Key | Action |
| --- | --- |
| `Space` · `Enter` | Play or pause · Toggle fullscreen |
| `←` `→` · `↑` `↓` | Seek 5 seconds · Adjust volume |
| `1` `2` `3` `4` | Resize to 50%, 100%, 150% or 200% |
| `G` · `Alt+←` | Go to a time · Undo a seek |
| `B` · `Shift+Z` | Toggle a bookmark · Browse scenes |
| `[` `]` · `Ctrl+S` | Set loop points · Save the loop as a clip |
| `Ctrl+Shift+S` · `K` | Save the last 30 seconds · Take a screenshot |
| `Tab` · `F6` | Playback info · Playlist |
| `F5` · `?` | Settings · All shortcuts |

On Hyprland, resize shortcuts work in floating windows. Press `Super+T` to float a tile on Omarchy.
Rebind keys or switch to the mpv layout in **Settings → Keyboard**.

</details>

## Screenshots

<p align="center">
  <a href="docs/screenshots/shot-subtitles.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/shot-subtitles.webp" width="49%" alt="Subtitle settings with two tracks"></a>
  <a href="docs/screenshots/shot-info.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/shot-info.webp" width="49%" alt="Playback info with hardware decoding and frame rate"></a>
  <br>
  <a href="docs/screenshots/shot-keyboard.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/shot-keyboard.webp" width="49%" alt="Keyboard layouts and editable shortcuts"></a>
  <a href="docs/screenshots/shot-language.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@2e52afc3095571ce346c7daf38cd52685ab125e9/docs/screenshots/shot-language.webp" width="49%" alt="Interface language settings"></a>
</p>

## Tested across Linux

<p align="center">
  <img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@1a9c156e69d8c51a225929356e4bb847f5b6d64f/docs/distros.webp" width="540" alt="Omarchy, Arch Linux, CachyOS, Ubuntu, Fedora, Debian and openSUSE">
</p>

**All 148 tests passed on Omarchy** for 1.6.1. We also checked subtitle playback and search in all 46 language options.

For 1.5.0, **122 tests passed in each of nine x86-64 environments**, using each distro's Qt and mpv packages on a shared kernel.

Omarchy 4.6.3 · Arch Linux · CachyOS · Ubuntu 24.04 and 26.04 · Debian 12 and 13 · Fedora 44 · openSUSE Tumbleweed

We tested GNOME and KDE Plasma on Wayland and X11, plus NVIDIA hardware decoding on Hyprland.

<p align="center">
  <a href="docs/screenshots/gnome.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@v1.5.0/docs/screenshots/gnome.webp" width="49%" alt="Playback settings on Ubuntu with GNOME"></a>
  <a href="docs/screenshots/plasma.webp"><img src="https://cdn.jsdelivr.net/gh/josephkim-arch/omaplayer@v1.5.0/docs/screenshots/plasma.webp" width="49%" alt="Appearance settings on Debian with KDE Plasma"></a>
  <br>Ubuntu on GNOME · Debian on KDE Plasma
</p>

## Build

```sh
bin/install-deps
bin/build
bin/test
bin/install
```

Run `build/omaplayer` to try it without installing. Use `bin/install --user` for a per-user install on any distro.

<details>
<summary>Dependencies and build options</summary>

- C++17, make, pkg-config, Qt 6.4+ (qmake6, Quick, SVG, D-Bus), OpenGL, libmpv (mpv 0.35+), FFmpeg and xdg-utils.
- Use Qt Wayland for Wayland sessions and `yt-dlp` for streaming.
- If you see boxes in place of letters, install the Noto fonts for your script. On Arch, use `noto-fonts` and, for Chinese, Japanese and Korean, `noto-fonts-cjk`.
- Set `JOBS=4` to limit parallel builds. Run `bin/test-video` for a video rendering check.
- Append `-s -- --git` to the install command for `main`, or `-s -- --build` to compile the release on Arch.

</details>

## Credits

- [@somnten](https://github.com/somnten) contributed timeline previews, playlist tools, subtitle sync, clip saving, music view and more.
- Footage from [DHH on the Lex Fridman Podcast, episode 501](https://www.youtube.com/watch?v=NYFGCESmikA).
- Artwork from [Omarchy](https://omarchy.org/), [CachyOS](https://cachyos.org/) and [Devicon](https://devicon.dev/).

[GPL-3.0](LICENSE) · [Third-party notices](NOTICE)
