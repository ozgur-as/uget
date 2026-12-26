# <img src="pixmaps/icons/hicolor/scalable/apps/uget-icon.svg" width="36" alt=""> uGet

Download manager for Linux and Windows

[![Build](https://github.com/ozgur-as/uget/actions/workflows/build.yml/badge.svg)](https://github.com/ozgur-as/uget/actions/workflows/build.yml)
[![License](https://img.shields.io/badge/license-LGPL--2.1--or--later-blue.svg)](COPYING)

[Features](#features) · [Install](#install) · [Videos](#videos-from-web-pages) · [Optional programs](#optional-programs) · [Command line](#command-line) · [Changes](CHANGELOG.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="doc/main-dark.png">
  <img src="doc/main-light.png" alt="Main window with a list of downloads">
</picture>

## Features

- Pause and resume downloads, also after a restart
- Several connections for one file
- Queue with categories. Each category has its own folder, limits and defaults
- Speed limits, and a scheduler for every hour of the week
- Batch downloads from the clipboard, a text or HTML file, or a numbered
  sequence of links
- Clipboard monitor that adds the links you copy
- [Videos from web pages](#videos-from-web-pages) with yt-dlp
- Torrents, magnet links and Metalink files with [aria2](#optional-programs)
- HTTP, HTTPS and FTP, with login, proxy and cookies
- Tray icon, notifications and sounds
- Can run a command, suspend or shut down when all downloads are finished
- Light and dark theme
- Translated into 32 languages

On Wayland, applications can only read the clipboard when their window is
active. uGet checks it when you switch to its window.

## Install

Version 2.3.0 is not released yet. Until then uGet has to be built from source.
It needs GTK 4.18 or later: Debian 13, Ubuntu 26.04, Fedora 45 or newer.

```bash
git clone https://github.com/ozgur-as/uget.git
cd uget
meson setup build
ninja -C build
sudo ninja -C build install
```

[BUILDING.md](BUILDING.md) lists the packages for each distribution, the build
options and the steps for Windows 10 and 11.

uGet uses the settings and downloads of version 2.2.3. Unfinished downloads can
be continued.

## Videos from web pages

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="doc/new-dark.png">
  <img src="doc/new-light.png" width="49%" align="top" alt="New download with the link of a video">
</picture>
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="doc/quality-dark.png">
  <img src="doc/quality-light.png" width="42%" align="top" alt="List of video qualities with their sizes">
</picture>

Paste the link of a video in the *New Download* window and click the magnifier
to select the quality, or only the sound. This works with YouTube and
[many other sites](https://github.com/yt-dlp/yt-dlp/blob/master/supportedsites.md).

It needs [yt-dlp and ffmpeg](#optional-programs).

## Optional programs

uGet downloads normal files by itself. For some downloads it uses other free
programs. It asks if one of them is missing and helps to set it up.

| Program | Used for | Windows |
|:--------|:---------|:--------|
| [yt-dlp](https://github.com/yt-dlp/yt-dlp#installation) | Videos from web pages | `winget install yt-dlp.yt-dlp` |
| [ffmpeg](https://ffmpeg.org/download.html) | Joining video and sound. Most sites need it for high quality | Installed with yt-dlp |
| [aria2](https://aria2.github.io/) | Torrents, magnet links and Metalink files | `winget install aria2.aria2` |

On Linux they are in the repositories of most distributions. Sites change often,
so get a newer yt-dlp from its website if a video fails.

The paths can be set in *Settings > Media* and *Settings > Plug-in*.

## Command line

```bash
uget-gtk https://example.com/file.iso                       # open the New Download window
uget-gtk --quiet --folder=/tmp https://example.com/file.iso # add it without a window
uget-gtk --quiet -i links.txt                               # add all links from a file
uget-gtk --help                                             # show all options
```

Other programs can add downloads with [JSON-RPC](doc/JSON-RPC_interface.txt).

## Contributing

Report bugs and ideas in the [issues](https://github.com/ozgur-as/uget/issues).
Please add your operating system and the version of uGet.

Corrections of translations are welcome. The files are in [`po`](po), and many
texts were translated by machine.

## History

C.H. Huang started uGet as [urlget](https://sourceforge.net/projects/urlget/)
and developed it until 2020. This repository continues from version 2.2.3 with
GTK 4 and Meson.

## License

LGPL-2.1-or-later with an exception for OpenSSL, see [COPYING](COPYING).
