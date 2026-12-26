#!/bin/bash
#
# Create the portable zip and the installer for Windows.
#
# Run this in the UCRT64 shell of MSYS2 after building uGet, see BUILDING.md.
#
#   packaging/windows/make-dist.sh --build-dir build --output-dir dist
#
# Files in the output directory:
#   uget-<version>-win64-portable.zip   keeps settings in its own folder
#   uget-<version>-win64-setup.exe      installs to Program Files
#
set -euo pipefail

SOURCE_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR=""
OUTPUT_DIR="$SOURCE_DIR/dist"
SYSROOT="${MINGW_PREFIX:-/ucrt64}"
CA_BUNDLE="$SYSROOT/etc/ssl/certs/ca-bundle.crt"

usage() {
	sed -n '2,12p' "${BASH_SOURCE[0]}" | sed 's/^# \?//'
	exit "${1:-0}"
}

while [ $# -gt 0 ]; do
	case "$1" in
	--build-dir)  BUILD_DIR="$2"; shift 2 ;;
	--output-dir) OUTPUT_DIR="$2"; shift 2 ;;
	-h|--help)    usage 0 ;;
	*) echo "unknown argument: $1" >&2; usage 1 ;;
	esac
done

[ -n "$BUILD_DIR" ] || { echo "error: --build-dir is required" >&2; usage 1; }

EXE="$BUILD_DIR/ui-gtk/uget-gtk.exe"
[ -f "$EXE" ] || { echo "error: $EXE not found, build uGet first" >&2; exit 1; }
[ -f "$CA_BUNDLE" ] || { echo "error: $CA_BUNDLE not found" >&2; exit 1; }
for tool in objdump glib-compile-schemas python makensis pacman; do
	command -v "$tool" >/dev/null || { echo "error: $tool not found" >&2; exit 1; }
done

VERSION="$(sed -n "s/^  version: '\([^']*\)',.*/\1/p" "$SOURCE_DIR/meson.build")"
[ -n "$VERSION" ] || { echo "error: could not read version from meson.build" >&2; exit 1; }

# makensis changes to the directory of the script, use absolute paths.
mkdir -p "$OUTPUT_DIR"
BUILD_DIR="$(cd "$BUILD_DIR" && pwd)"
OUTPUT_DIR="$(cd "$OUTPUT_DIR" && pwd)"

STAGE="$OUTPUT_DIR/stage"
PORTABLE_NAME="uget-$VERSION-win64"
PORTABLE="$OUTPUT_DIR/$PORTABLE_NAME"

echo ":: uGet $VERSION -- assembling Windows distribution"
rm -rf "$STAGE" "$PORTABLE"
mkdir -p "$STAGE/bin"

cp "$EXE" "$STAGE/bin/"
cp "$BUILD_DIR/uget/uget-run.exe" "$STAGE/bin/"

# --- DLL closure ------------------------------------------------------------
# Walk the import table; anything present in the sysroot ships with us, and
# anything absent is a Windows system DLL that must not be redistributed.
resolve_dlls() {
	local file="$1" dep
	for dep in $(objdump -p "$file" 2>/dev/null | awk '/DLL Name:/{print $3}'); do
		if [ -f "$SYSROOT/bin/$dep" ] && [ ! -f "$STAGE/bin/$dep" ]; then
			cp "$SYSROOT/bin/$dep" "$STAGE/bin/"
			resolve_dlls "$SYSROOT/bin/$dep"
		fi
	done
}
resolve_dlls "$STAGE/bin/uget-gtk.exe"

# GLib starts child processes (yt-dlp) through these helpers and looks for
# them next to its DLL.
for helper in gspawn-win64-helper.exe gspawn-win64-helper-console.exe; do
	[ -f "$SYSROOT/bin/$helper" ] || { echo "error: $helper not found in $SYSROOT/bin" >&2; exit 1; }
	cp "$SYSROOT/bin/$helper" "$STAGE/bin/"
	resolve_dlls "$STAGE/bin/$helper"
done

echo ":: bundled $(find "$STAGE/bin" -name '*.dll' | wc -l) DLLs"

# --- GTK runtime data -------------------------------------------------------
# GSettings schemas are not optional: GTK aborts at startup without them.
mkdir -p "$STAGE/share/glib-2.0/schemas"
cp -r "$SYSROOT/share/glib-2.0/schemas/." "$STAGE/share/glib-2.0/schemas/"
rm -f "$STAGE/share/glib-2.0/schemas/org.gtk.Demo4.gschema.xml"
glib-compile-schemas "$STAGE/share/glib-2.0/schemas" >/dev/null

mkdir -p "$STAGE/share/icons"
for theme in Adwaita hicolor; do
	[ -d "$SYSROOT/share/icons/$theme" ] && cp -r "$SYSROOT/share/icons/$theme" "$STAGE/share/icons/"
done

# gdk-pixbuf loaders. The SVG loader matters in particular: the Adwaita icon
# theme is SVG, so without it every symbolic icon in the UI fails to load.
if [ -d "$SYSROOT/lib/gdk-pixbuf-2.0" ]; then
	mkdir -p "$STAGE/lib"
	cp -r "$SYSROOT/lib/gdk-pixbuf-2.0" "$STAGE/lib/"
	# Import libraries are build-time only.
	find "$STAGE/lib/gdk-pixbuf-2.0" -name '*.dll.a' -delete

	# Loaders are dlopen()ed at runtime, so they never appear in the
	# executable's import table and resolve_dlls() above did not see them.
	# Their own dependencies (librsvg, libxml2, ...) must be resolved
	# explicitly or Windows reports the loader itself as "module not found".
	while IFS= read -r loader; do
		resolve_dlls "$loader"
	done < <(find "$STAGE/lib/gdk-pixbuf-2.0" -name '*.dll')
	echo ":: DLLs after pixbuf loaders: $(find "$STAGE/bin" -name '*.dll' | wc -l)"
fi

# --- uGet's own data --------------------------------------------------------
# These paths must match the install_data() rules in meson.build exactly: the
# code rebuilds them at runtime from ugtk_get_data_dir(), so staging a file
# anywhere else means it is silently never found.
#
#   share/icons/hicolor/...             application and tray icons
#   share/pixmaps/uget/logo.png         About dialog logo
#   share/sounds/uget/notification.wav  download notification sound
cp -r "$SOURCE_DIR/pixmaps/icons/hicolor" "$STAGE/share/icons/"
# This cache doesn't list icons of uGet.
rm -f "$STAGE/share/icons/hicolor/icon-theme.cache"
mkdir -p "$STAGE/share/pixmaps/uget" "$STAGE/share/sounds/uget"
cp "$SOURCE_DIR/pixmaps/logo.png" "$STAGE/share/pixmaps/uget/"
cp "$SOURCE_DIR/sounds/notification.wav" "$STAGE/share/sounds/uget/"

# CA certificates, see ug_curl_set_ca() in uglib/UgCurl.c.
mkdir -p "$STAGE/share/ssl"
cp "$CA_BUNDLE" "$STAGE/share/ssl/ca-bundle.crt"
chmod 644 "$STAGE/share/ssl/ca-bundle.crt"

# Compiled translations, mirroring the Unix install layout.
if [ -d "$BUILD_DIR/po" ]; then
	while IFS= read -r mo; do
		lang="$(basename "$(dirname "$(dirname "$mo")")")"
		mkdir -p "$STAGE/share/locale/$lang/LC_MESSAGES"
		cp "$mo" "$STAGE/share/locale/$lang/LC_MESSAGES/uget.mo"
	done < <(find "$BUILD_DIR/po" -name '*.mo')
	echo ":: bundled $(find "$STAGE/share/locale" -name '*.mo' | wc -l) translations"
fi

# --- licenses ---------------------------------------------------------------
cp "$SOURCE_DIR/COPYING" "$STAGE/"
LICENSES="$STAGE/share/licenses"
mkdir -p "$LICENSES"
{
	echo "uGet for Windows contains files from these MSYS2 packages."
	echo "Their sources are available from https://packages.msys2.org/"
	echo "share/ssl/ca-bundle.crt is the Mozilla CA list (MPL-2.0)."
	echo
} > "$LICENSES/THIRD-PARTY.txt"
(cd "$STAGE" && find bin lib share/icons/Adwaita ! -type d ! -name '*.cache') | while IFS= read -r staged; do
	if [ -e "$SYSROOT/$staged" ]; then echo "$SYSROOT/$staged"; fi
done | xargs -d '\n' pacman -Qqo | sort -u > "$OUTPUT_DIR/.packages"
while IFS= read -r pkg; do
	LC_ALL=C pacman -Qi "$pkg" | grep -E '^(Name|Version|URL|Licenses) ' >> "$LICENSES/THIRD-PARTY.txt"
	echo >> "$LICENSES/THIRD-PARTY.txt"
	texts="$(pacman -Qlq "$pkg" | grep -E '/share/licenses/.*[^/]$' || true)"
	for text in $texts; do
		mkdir -p "$LICENSES/$pkg"
		cp -L "$text" "$LICENSES/$pkg/"
	done
	if [ ! -d "$LICENSES/$pkg" ]; then
		# packages without license text, use the same one from others
		case "$(LC_ALL=C pacman -Qi "$pkg" | grep '^Licenses ')" in
		*LGPL-2.1*) texts="$SOURCE_DIR/COPYING" ;;
		*LGPL-3.0*) texts="$SYSROOT/share/licenses/libunistring/*" ;;
		*) echo "error: no license text found for $pkg" >&2; exit 1 ;;
		esac
		mkdir -p "$LICENSES/$pkg"
		cp -L $texts "$LICENSES/$pkg/"
	fi
done < "$OUTPUT_DIR/.packages"
rm -f "$OUTPUT_DIR/.packages"

echo ":: staging tree $(du -sh "$STAGE" | cut -f1)"

# --- portable zip -----------------------------------------------------------
# The marker makes uGet keep its config next to the executable
# (see ugtk_is_portable_mode() in ui-gtk/UgtkConfig.c).
cp -r "$STAGE" "$PORTABLE"
touch "$PORTABLE/bin/uget-portable-mode"
mkdir -p "$PORTABLE/config"

ZIP="$OUTPUT_DIR/$PORTABLE_NAME-portable.zip"
rm -f "$ZIP"
python - "$(cygpath -m "$OUTPUT_DIR")" "$PORTABLE_NAME" "$(cygpath -m "$ZIP")" <<'PY'
import os, sys, zipfile
out_dir, base, zip_path = sys.argv[1], sys.argv[2], sys.argv[3]
root = os.path.join(out_dir, base)
with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for dirpath, _dirnames, filenames in os.walk(root):
        for name in filenames:
            full = os.path.join(dirpath, name)
            zf.write(full, os.path.join(base, os.path.relpath(full, root)))
        if not filenames and not _dirnames:      # keep empty config/
            rel = os.path.relpath(dirpath, root)
            zf.writestr(os.path.join(base, rel) + "/", "")
PY
rm -rf "$PORTABLE"
echo ":: portable zip  $ZIP ($(du -h "$ZIP" | cut -f1))"

# --- installer --------------------------------------------------------------
# List every staged file, so the uninstaller removes nothing else.
UNINSTALL_LIST="$OUTPUT_DIR/.uninstall.nsh"
write_uninstall_list() {
	echo '!macro RemoveFiles'
	(cd "$STAGE" && find . -mindepth 1 ! -type d -printf '%P\n' | sort) | \
		sed 's,/,\\,g; s,.*,\tDelete "$INSTDIR\\&",'
	echo '!macroend'
	echo '!macro RemoveDirs'
	(cd "$STAGE" && find . -mindepth 1 -depth -type d -printf '%P\n') | \
		sed 's,/,\\,g; s,.*,\tRMDir "$INSTDIR\\&",'
	echo '!macroend'
}

SETUP="$OUTPUT_DIR/$PORTABLE_NAME-setup.exe"
rm -f "$SETUP"
write_uninstall_list > "$UNINSTALL_LIST"
makensis -V2 \
	-DVERSION="$VERSION" \
	-DSTAGEDIR="$(cygpath -w "$STAGE")" \
	-DUNINSTALL_LIST="$(cygpath -w "$UNINSTALL_LIST")" \
	-DOUTFILE="$(cygpath -w "$SETUP")" \
	-DLICENSE="$(cygpath -w "$SOURCE_DIR/COPYING")" \
	-DICON="$(cygpath -w "$SOURCE_DIR/packaging/windows/uget-icon.ico")" \
	"$(cygpath -w "$SOURCE_DIR/packaging/windows/uget.nsi")"
rm -f "$UNINSTALL_LIST"
echo ":: installer     $SETUP ($(du -h "$SETUP" | cut -f1))"

echo ":: done"
