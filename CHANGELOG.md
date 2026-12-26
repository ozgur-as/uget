# Changelog

## 2.3.0 (WIP)

- Redesigned the main window, dialogs and settings, with new icons
- Updated all translations and rewrote the Turkish one
- Fixed downloads that failed or never ended when they were resumed after
  all data had been saved
- The list of video formats shows each quality once, with its total size
- YouTube links from 2.2.3, the command line and batches are downloaded with
  yt-dlp. uGet helps to set up yt-dlp and ffmpeg if they are missing
- Torrents and magnet links work without changing a setting. uGet starts aria2
  when it is needed and helps to set it up if it is missing
- uGet can tell you about new versions once a day. It is built with
  `-Dupdate_check=enabled` and can be turned off in the settings
- Removed the news feeds of the former website
- Command line: options accept values without `=`, and relative paths work when
  uGet is already running
- Restored the Windows build. It uses MSYS2, see `BUILDING.md`
- Added an installer and a portable zip for Windows, created by
  `packaging/windows/make-dist.sh`
- Translations are now built for Windows as well; the Windows build was
  English-only because the build skipped the message catalogs entirely
- Fixed the Windows build not finding its bundled GSettings schemas, which
  made a relocatable install (portable zip, or any non-default path) fall
  back to defaults
- Windows tray icon reimplemented on `Shell_NotifyIcon`, replacing the
  `GtkStatusIcon` that GTK4 removed: context menu mirroring the Unix tray,
  three icon states embedded as resources, tooltip showing transfer rates,
  and recovery when Explorer restarts
- Windows notifications restored as tray balloons; the previous
  implementation was dead code that searched for a GTK3 window class
- Fixed a crash on Windows startup: uGet requested the GTK3 GSettings schema
  `org.gtk.Settings.FileChooser`, and a missing schema aborts the process.
  Uses the GTK4 id and degrades gracefully when schemas are absent
- Fixed 64-bit JSON serialization on Windows: `%I64d`/`%I64u` are an MSVC-only
  extension that MinGW's ANSI stdio does not understand, so every int64 value
  written to JSON was serialized incorrectly. Now uses `PRId64`/`PRIu64`
- Fixed `UgJsonrpcSocket` storing a `SOCKET` in an `int`, which truncated
  socket handles on 64-bit Windows
- Fixed `CURLOPT_POSTFIELDSIZE` being passed `size_t`/`int` instead of `long`,
  and `ShellExecute` results being truncated to `int` from a 64-bit `HINSTANCE`
- Minimum versions are those of Debian 13: GTK4 4.18, GLib 2.84, libcurl 8.14
  and Meson 1.7
- Migrated entire UI from GTK3 to GTK4
- Migrated build system from Autotools to Meson
- Media: replaced the ~2500-line in-tree URL parser with an external
  extractor integration — async resolution via `UgetResolver`, a
  format picker, and a `UgetPluginYtdlp` downloader for streams needing
  video+audio muxing
- System tray: replaced AppIndicator3 with StatusNotifierItem (GDBus + libdbusmenu-glib)
- MEGA plug-in is no longer built by default: it does not support current
  MEGA links. Enable it with `-Dmega=true`
- Crypto: migrated from deprecated AES_* to EVP_* (modern OpenSSL API)
- Replaced deprecated GLib slice allocator (g_slice_*) with g_malloc/g_free
- Bumped C standard from C11 to C17; adopted designated initializers for
  plugin/data descriptor structs and static_assert guards for binary-format
  type-punning unions
- libcurl: replaced deprecated CURLOPT/CURLINFO with modern variants
- Full Wayland support (proper app-id, icon theme, no X11 forcing)
- GtkTreeView/GtkListStore replaced with GtkColumnView/GListModel
- GtkDialog/GtkMessageDialog replaced with GtkWindow/GtkAlertDialog
- GtkFileChooserDialog replaced with async GtkFileDialog API
- GtkMenu/GtkMenuItem replaced with GtkPopoverMenu/GMenuModel + GActions
- Removed all legacy Autotools files, GTK version conditionals, and dead code
- Added i18n locale compilation (32 languages)
- Added install targets for desktop file, icons, sounds, and translations
- Fixed all compiler warnings
- Fixed all GTK4 runtime warnings

## 2.2.3 (2020-01-01)

- Add parser for YouTube recently changed field

## 2.2.2 (2019-05-20)

- Use quicksort to sort downloads
- Backup torrent and metalink files
- curl plug-in: handle duplicate files with double extensions

## 2.2.1 (2018-03-08)

- Reduce memory usage
- mega plug-in: fix completed size display for files > 2G on 32-bit
- Adjust speed limit independently without enabling global speed limit
- Fix: Can't get 1080p video from YouTube

## 2.2.0 (2018-01-06)

- mega plug-in: create new plug-in for MEGA site
- all plug-in: avoid crash if plug-in failed to start
- Fix: some category/status doesn't refresh its download list

## 2.1.6 (2017-08-24)

- User can use sorting in any category and status
- curl plug-in: can use ftruncate() to create large file
- Fix: uGet doesn't close file descriptor when saving config file
- Fix: category functions can't work correctly

## 2.1.5 (2017-02-18)

- URL Sequence Batch can setup 3 wildcard range
- Avoid configure file corrupted on sudden shutdown
- curl plug-in: crashes when download file > 4GB
- Fix: Segmentation fault after pressing delete key
- Fix: Wayland hidden tray

## 2.1.4 (2016-05-16)

- In speed limit mode, adjust existing task speed when adding new task
- Add new setting "Display large icon"
- Add Unix domain socket option for JSON-RPC
- Use msys2 + mingw to build uGet for Windows

## 2.1.3 (2016-04-10)

- Fix: UI freeze if user activate download in sorted list

## 2.1.2 (2016-04-01)

- Revert URI decoder to 2.0.4

## 2.1.1 (2016-03-20)

- curl plug-in: fix a bug that downloaded file may be incomplete
- curl plug-in: improve downloaded segment handler
- curl plug-in: set min split size to 10 MiB
- media plug-in: report error if YouTube video has been removed

## 2.1.0 (2016-02-20)

- Add new media plug-in to get link from media website
- Portable mode support on Windows
- curl plug-in: avoid showing "99:99:99" in elapsed when starting
