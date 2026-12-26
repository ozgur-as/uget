# Building uGet from Source

## Linux

### Dependencies

Supported distributions: Ubuntu 26.04 LTS, Debian 13 and Fedora 45. Other
distributions work if they provide the versions below. Ubuntu 24.04 LTS
(GTK 4.14) is too old.

**Required:**
- A C17-capable compiler (GCC 8+ or Clang 6+)
- GLib >= 2.84.0
- GTK4 >= 4.18.0
- libcurl >= 8.14.0
- gettext
- Meson >= 1.7.0
- Ninja

**Optional:**
- libnotify (desktop notifications)
- GStreamer 1.0 (notification sounds)
- libdbusmenu-glib (system tray icon)
- OpenSSL or libgcrypt (only for the MEGA plugin, which is disabled by default)

**Runtime only (not needed to build):**
- yt-dlp — videos from web pages
- ffmpeg — joins video and sound for yt-dlp
- aria2 — torrents, Metalink and an alternative download backend. uGet starts it when it is needed

#### Debian / Ubuntu

```bash
sudo apt install build-essential pkg-config meson ninja-build gettext \
  libglib2.0-dev libgtk-4-dev libcurl4-openssl-dev libnotify-dev \
  libgstreamer1.0-dev libdbusmenu-glib-dev
```

#### Fedora

```bash
sudo dnf install gcc meson ninja-build gettext-devel glib2-devel gtk4-devel \
  libcurl-devel libnotify-devel gstreamer1-devel \
  libdbusmenu-devel
```

#### Arch Linux

```bash
sudo pacman -S meson ninja gettext glib2 gtk4 curl libnotify \
  gstreamer libdbusmenu-glib
```

### Build

```bash
meson setup build
ninja -C build
```

### Run Tests

```bash
meson test -C build
```

### Install

```bash
ninja -C build install
```

By default this installs to `/usr/local`. To change the prefix:

```bash
meson setup build --prefix=/usr
```

### Build Options

| Option | Type | Default | Description |
|--------|------|---------|-------------|
| `notify` | feature | auto | Desktop notifications |
| `gstreamer` | feature | auto | Notification sounds |
| `appindicator` | feature | auto | System tray icon (Unix only) |
| `pwmd` | feature | disabled | Password manager daemon |
| `mega` | boolean | false | MEGA plugin (does not support current MEGA links) |
| `openssl` | boolean | true | Use OpenSSL for the MEGA plugin |
| `gnutls` | boolean | false | Use libgcrypt for the MEGA plugin instead of OpenSSL |
| `unix_socket` | boolean | false | Unix domain socket for JSON-RPC |
| `update_check` | feature | auto | Check for new versions once a day. `auto` enables it only on Windows. Packages of distributions should not enable it |

Example:

```bash
meson setup build -Dgstreamer=disabled -Dunix_socket=true
```

## Windows

uGet is built with [MSYS2](https://www.msys2.org/) for 64-bit Windows 10 and 11.

### Dependencies

Install MSYS2, open the **UCRT64** shell and update it. If the shell closes
during the update, open it and run the command again:

```bash
pacman -Syu
```

Then install the tools and libraries:

```bash
P=mingw-w64-ucrt-x86_64
pacman -S --needed git $P-gcc $P-meson $P-ninja $P-pkgconf \
  $P-gettext-tools $P-gtk4 $P-curl $P-python $P-nsis
```

NSIS and Python are only needed to create the packages.

### Build

Use the UCRT64 shell for these commands too:

```bash
meson setup build
ninja -C build
meson test -C build
```

The options `notify`, `gstreamer` and `appindicator` are not used on Windows.
Notifications, sounds and the tray icon use the Windows API.

### Packages

```bash
packaging/windows/make-dist.sh --build-dir build --output-dir dist
```

| File in `dist/` | Description |
|-----------------|-------------|
| `uget-<version>-win64-setup.exe` | Installer with Start menu and desktop shortcuts |
| `uget-<version>-win64-portable.zip` | Runs from any folder and keeps its settings in `config/` |

Both contain the libraries, icons, translations, CA certificates and licenses
that uGet needs. MSYS2 is not required to run them.

The installer replaces the previous version and does not accept a folder that
contains other files. The uninstaller removes only the files it installed.

> **Status:** installer, portable zip, downloads, tray icon and notifications
> are tested on Windows 11. Sound and suspend are untested.

## Automatic builds

GitHub Actions builds and tests every push and pull request on Debian 13,
Ubuntu 26.04 (with address and undefined behavior sanitizers), Fedora 45 and
Windows.
