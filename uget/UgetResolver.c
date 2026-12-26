/*
 *
 *   Copyright (C) 2026 by Ozgur As
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2.1 of the License, or (at your option) any later version.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Lesser General Public License for more details.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <string.h>
#include <stdlib.h>

#include <gio/gio.h>
#include <glib.h>

#include <UgString.h>
#include <UgUri.h>
#include <UgJson.h>
#include <UgEntry.h>
#include <UgetResolver.h>

#define DEFAULT_RESOLVER  "yt-dlp"

// ----------------------------------------------------------------------------
// Path probing

static char* resolver_path = NULL;       // user-set override (NULL = auto)
static char* resolver_resolved = NULL;   // cached absolute path or NULL
static char* ffmpeg_path = NULL;         // user-set override (NULL = auto)
static char* ffmpeg_resolved = NULL;     // cached absolute path or NULL

#ifdef _WIN32
#define EXE_SUFFIX   ".exe"
#else
#define EXE_SUFFIX   ""
#endif

// path is set by user, it can be NULL or folder of the program.
// The returned string must be freed by g_free().
static char* find_program (const char* path, const char* name)
{
	char*  file;
	char*  result = NULL;

	if (path == NULL || path[0] == 0)
		path = name;
	if (g_path_is_absolute (path) == FALSE)
		result = g_find_program_in_path (path);
	else if (g_file_test (path, G_FILE_TEST_IS_DIR)) {
		file = g_strconcat (path, G_DIR_SEPARATOR_S, name, EXE_SUFFIX, NULL);
		if (g_file_test (file, G_FILE_TEST_IS_EXECUTABLE))
			return file;
		g_free (file);
	}
	else if (g_file_test (path, G_FILE_TEST_IS_EXECUTABLE))
		result = g_strdup (path);

#ifdef _WIN32
	// PATH is updated after the user logs in again
	if (result == NULL && path == name) {
		file = g_strconcat (g_get_user_data_dir (),
				"\\Microsoft\\WinGet\\Links\\", name, EXE_SUFFIX, NULL);
		if (g_file_test (file, G_FILE_TEST_IS_EXECUTABLE))
			return file;
		g_free (file);
	}
#endif
	return result;
}

const char* uget_resolver_get_program (void)
{
	// user may install it at any time
	if (resolver_resolved == NULL)
		resolver_resolved = find_program (resolver_path, DEFAULT_RESOLVER);
	return resolver_resolved;
}

int  uget_resolver_available (void)
{
	return uget_resolver_get_program () != NULL;
}

const char* uget_resolver_get_ffmpeg (void)
{
	const char*  program;
	char*        folder;

	if (ffmpeg_resolved)
		return ffmpeg_resolved;
	// it may be in the folder of the extractor
	program = uget_resolver_get_program ();
	if (program && (ffmpeg_path == NULL || ffmpeg_path[0] == 0)) {
		folder = g_path_get_dirname (program);
		ffmpeg_resolved = find_program (folder, "ffmpeg");
		g_free (folder);
	}
	if (ffmpeg_resolved == NULL)
		ffmpeg_resolved = find_program (ffmpeg_path, "ffmpeg");
	return ffmpeg_resolved;
}

int  uget_resolver_format_needs_ffmpeg (const char* format_id)
{
	return format_id && strchr (format_id, '+') != NULL;
}

void uget_resolver_invalidate (void)
{
	g_free (resolver_resolved);
	resolver_resolved = NULL;
	g_free (ffmpeg_resolved);
	ffmpeg_resolved = NULL;
}

void uget_resolver_set_ffmpeg_path (const char* path)
{
	g_free (ffmpeg_path);
	ffmpeg_path = (path && path[0]) ? g_strdup (path) : NULL;
	uget_resolver_invalidate ();
}

void uget_resolver_set_path (const char* path)
{
	g_free (resolver_path);
	resolver_path = (path && path[0]) ? g_strdup (path) : NULL;
	uget_resolver_invalidate ();
}

const char* uget_resolver_get_path (void)
{
	return resolver_path;
}

const char* uget_resolver_get_launcher (void)
{
#ifdef _WIN32
	// uget-run.exe hides the console window
	static gsize  initialized = 0;
	static char*  launcher = NULL;
	char*  dir;
	char*  path;

	if (g_once_init_enter (&initialized)) {
		dir = g_win32_get_package_installation_directory_of_module (NULL);
		path = g_build_filename (dir, "bin", "uget-run.exe", NULL);
		if (g_file_test (path, G_FILE_TEST_IS_REGULAR))
			launcher = path;
		else
			g_free (path);
		g_free (dir);
		g_once_init_leave (&initialized, 1);
	}
	return launcher;
#else
	return NULL;
#endif
}

// ----------------------------------------------------------------------------
// URL classification

// Common direct-file extensions: if the URL ends in one of these, the
// resolver should NOT be invoked — it's already a direct download.
static const char* direct_file_extensions[] = {
	"zip", "rar", "7z", "tar", "gz", "bz2", "xz", "tgz", "tbz2",
	"iso", "img", "dmg", "msi", "exe", "deb", "rpm", "pkg", "apk", "appimage",
	"pdf", "epub", "mobi", "azw3",
	"jpg", "jpeg", "png", "gif", "webp", "svg", "ico", "bmp",
	"mp3", "flac", "wav", "ogg", "aac", "m4a", "opus",
	"mp4", "mkv", "webm", "avi", "mov", "wmv", "m4v", "flv", "ts", "m3u8", "mpd",
	"txt", "log", "csv", "json", "xml", "html", "htm",
	"doc", "docx", "xls", "xlsx", "ppt", "pptx", "odt", "ods",
	"torrent", "magnet",
	NULL
};

int  uget_resolver_should_handle (const char* url)
{
	UgUri        uuri;
	const char*  ext;
	int          ext_len;
	int          i;

	if (url == NULL || url[0] == 0)
		return 0;

	// Only HTTP(S) URLs are candidates.
	if (g_ascii_strncasecmp (url, "http://", 7) != 0 &&
	    g_ascii_strncasecmp (url, "https://", 8) != 0)
		return 0;

	ug_uri_init (&uuri, url);
	ext_len = ug_uri_part_file_ext (&uuri, &ext);
	if (ext_len <= 0) {
		// No extension — let the resolver have a look.
		return 1;
	}

	// Compare against the direct-file allowlist (case insensitive).
	for (i = 0; direct_file_extensions[i] != NULL; i++) {
		int len = (int) strlen (direct_file_extensions[i]);
		if (len == ext_len &&
		    g_ascii_strncasecmp (direct_file_extensions[i], ext, ext_len) == 0)
			return 0;
	}

	// Unknown extension — try the resolver.
	return 1;
}

int  uget_resolver_is_video_page (const char* url)
{
	UgUri        uuri;
	const char*  host;
	const char*  path;
	int          length;

	if (uget_resolver_should_handle (url) == 0)
		return FALSE;
	ug_uri_init (&uuri, url);
	length = ug_uri_host (&uuri, &host);
	if (uuri.path < 0)
		return FALSE;
	path = url + uuri.path;
	if (path[0] == '/')
		path++;

	if (length == 8 && g_ascii_strncasecmp (host, "youtu.be", 8) == 0)
		return path[0] != 0;
	if ((length == 11 || (length > 11 && host[length - 12] == '.')) &&
	    g_ascii_strncasecmp (host + length - 11, "youtube.com", 11) == 0)
	{
		return g_str_has_prefix (path, "watch?") ||
		       g_str_has_prefix (path, "shorts/") ||
		       g_str_has_prefix (path, "live/");
	}
	return FALSE;
}

// ----------------------------------------------------------------------------
// Settings

static int    resolver_enabled = TRUE;
static int    preferred_height = 0;
static char*  preferred_ext = NULL;

void  uget_resolver_set_enabled (int enabled)
{
	resolver_enabled = enabled;
}

int  uget_resolver_get_enabled (void)
{
	return resolver_enabled;
}

void  uget_resolver_set_preferred (int max_height, const char* ext)
{
	preferred_height = max_height;
	g_free (preferred_ext);
	preferred_ext = (ext && ext[0]) ? g_strdup (ext) : NULL;
}

char*  uget_resolver_get_sort_order (void)
{
	GString*  order;

	if (preferred_height <= 0 && preferred_ext == NULL)
		return NULL;
	order = g_string_new (NULL);
	if (preferred_height > 0)
		g_string_append_printf (order, "res:%d", preferred_height);
	if (preferred_ext) {
		if (order->len)
			g_string_append_c (order, ',');
		g_string_append_printf (order, "ext:%s", preferred_ext);
	}
	return g_string_free (order, FALSE);
}

// ----------------------------------------------------------------------------
// Format / result lifetime

static UgetFormat* format_new (void)
{
	UgetFormat* f = g_new0 (UgetFormat, 1);
	return f;
}

void uget_format_free (UgetFormat* f)
{
	if (f == NULL)
		return;
	g_free (f->format_id);
	g_free (f->url);
	g_free (f->ext);
	g_free (f->vcodec);
	g_free (f->acodec);
	g_free (f->language);
	g_free (f->note);
	g_free (f->protocol);
	g_free (f->range);
	g_free (f);
}

void uget_resolver_result_free (UgetResolverResult* result)
{
	UgetFormat* f;
	UgetFormat* next;

	if (result == NULL)
		return;

	g_free (result->title);
	g_free (result->extractor);
	g_free (result->domain);
	g_free (result->error);

	for (f = (UgetFormat*) result->formats.head; f; f = next) {
		next = f->next;
		uget_format_free (f);
	}

	g_free (result);
}

// ----------------------------------------------------------------------------
// JSON parsing
//
// Schema (per yt-dlp -j output, simplified):
// {
//   "title":      "...",
//   "extractor":  "...",
//   "url":        "..."        // top-level direct URL (single-stream extractors)
//   "ext":        "...",
//   "formats": [
//     {
//       "format_id": "137",
//       "url":       "https://...",
//       "ext":       "mp4",
//       "vcodec":    "avc1.640028",
//       "acodec":    "none",
//       "width":     1920,
//       "height":    1080,
//       "fps":       30,
//       "tbr":       4500,
//       "filesize":  12345678
//     },
//     ...
//   ]
// }

// Fallback for the approximate size. The extractor reports an exact "filesize"
// only for some streams; progressive/combined streams often carry the size in
// "filesize_approx" instead, with "filesize" null. Write it only when the exact
// size was absent so the picker shows a size for those rows too. Order-safe:
// the guard means an exact "filesize" (which precedes "filesize_approx") wins
// regardless of which key is seen first.
static UgJsonError parse_filesize_approx (UgJson* json,
                                          const char* name, const char* value,
                                          void* dest, void* data)
{
	(void) name;
	(void) data;

	if (json->type == UG_JSON_NUMBER && *(int64_t*) dest == 0)
		*(int64_t*) dest = strtoll (value, NULL, 10);
	return UG_JSON_ERROR_NONE;
}

static const UgEntry  format_entry[] =
{
	{"format_id",       offsetof (UgetFormat, format_id), UG_ENTRY_STRING, NULL, NULL},
	{"url",             offsetof (UgetFormat, url),       UG_ENTRY_STRING, NULL, NULL},
	{"ext",             offsetof (UgetFormat, ext),       UG_ENTRY_STRING, NULL, NULL},
	{"vcodec",          offsetof (UgetFormat, vcodec),    UG_ENTRY_STRING, NULL, NULL},
	{"acodec",          offsetof (UgetFormat, acodec),    UG_ENTRY_STRING, NULL, NULL},
	{"width",           offsetof (UgetFormat, width),     UG_ENTRY_INT,    NULL, NULL},
	{"height",          offsetof (UgetFormat, height),    UG_ENTRY_INT,    NULL, NULL},
	{"fps",             offsetof (UgetFormat, fps),       UG_ENTRY_INT,    NULL, NULL},
	{"tbr",             offsetof (UgetFormat, tbr),       UG_ENTRY_INT,    NULL, NULL},
	{"filesize",        offsetof (UgetFormat, filesize),  UG_ENTRY_INT64,  NULL, NULL},
	{"audio_channels",  offsetof (UgetFormat, channels),  UG_ENTRY_INT,    NULL, NULL},
	{"language",        offsetof (UgetFormat, language),  UG_ENTRY_STRING, NULL, NULL},
	{"format_note",     offsetof (UgetFormat, note),      UG_ENTRY_STRING, NULL, NULL},
	{"protocol",        offsetof (UgetFormat, protocol),  UG_ENTRY_STRING, NULL, NULL},
	{"dynamic_range",   offsetof (UgetFormat, range),     UG_ENTRY_STRING, NULL, NULL},
	{"filesize_approx", offsetof (UgetFormat, filesize),  UG_ENTRY_CUSTOM, (void*) parse_filesize_approx, NULL},
	{NULL}
};

static UgJsonError parse_format_object (UgJson* json,
                                        const char* name, const char* value,
                                        void* result_ptr, void* data)
{
	UgetResolverResult* result = result_ptr;
	UgetFormat* f;

	(void) name;
	(void) value;
	(void) data;

	if (json->type != UG_JSON_OBJECT)
		return UG_JSON_ERROR_TYPE_NOT_MATCH;

	f = format_new ();
	ug_list_append ((UgList*) &result->formats, (UgLink*) f);
	ug_json_push (json, ug_json_parse_entry, f, (void*) format_entry);
	return UG_JSON_ERROR_NONE;
}

static UgJsonError parse_formats_array (UgJson* json,
                                        const char* name, const char* value,
                                        void* result_ptr, void* data)
{
	(void) name;
	(void) value;
	(void) data;

	if (json->type != UG_JSON_ARRAY)
		return UG_JSON_ERROR_TYPE_NOT_MATCH;

	ug_json_push (json, parse_format_object, result_ptr, NULL);
	return UG_JSON_ERROR_NONE;
}

static const UgEntry  toplevel_entry[] =
{
	{"title",       offsetof (UgetResolverResult, title),       UG_ENTRY_STRING, NULL, NULL},
	{"extractor",   offsetof (UgetResolverResult, extractor),   UG_ENTRY_STRING, NULL, NULL},
	{"webpage_url_domain", offsetof (UgetResolverResult, domain), UG_ENTRY_STRING, NULL, NULL},
	{"duration",    offsetof (UgetResolverResult, duration),    UG_ENTRY_INT,    NULL, NULL},
	{"formats",     0, UG_ENTRY_CUSTOM, (void*) parse_formats_array, NULL},
	{NULL}
};

static UgetResolverResult* parse_json (const char* text, size_t len)
{
	UgetResolverResult* result;
	UgJson  json;
	UgJsonError err;

	result = g_new0 (UgetResolverResult, 1);
	ug_list_init ((UgList*) &result->formats);

	ug_json_init (&json);
	ug_json_begin_parse (&json);
	ug_json_push (&json, ug_json_parse_entry, result, (void*) toplevel_entry);
	ug_json_push (&json, ug_json_parse_object, NULL, NULL);
	ug_json_parse (&json, text, (int) len);
	err = ug_json_end_parse (&json);
	ug_json_final (&json);

	if (err < 0) {
		result->error = g_strdup_printf ("Failed to parse extractor output (code %d)", err);
	}
	else if (result->formats.size == 0) {
		// No formats[] array — extractor returned nothing useful.
		result->error = g_strdup ("Extractor did not return any formats");
	}

	return result;
}

// ----------------------------------------------------------------------------
// Choices for the user

static gboolean string_in (const char* string, const char* const* list)
{
	return string && g_strv_contains (list, string);
}

// The extractor writes "none" if there is no stream. NULL means unknown.
static gboolean format_has_video (UgetFormat* f)
{
	static const char* const image[] = {"mhtml", "jpg", "png", "webp", NULL};
	static const char* const audio[] =
			{"m4a", "mp3", "aac", "opus", "ogg", "oga", "flac", "wav", "weba", NULL};

	if (f->vcodec)
		return strcmp (f->vcodec, "none") != 0;
	if (string_in (f->ext, image))
		return FALSE;
	return f->height > 0 || !string_in (f->ext, audio);
}

static gboolean format_has_audio (UgetFormat* f)
{
	static const char* const image[] = {"mhtml", "jpg", "png", "webp", NULL};

	if (f->acodec)
		return strcmp (f->acodec, "none") != 0;
	return !string_in (f->ext, image);
}

// the file can be got by one HTTP request
static gboolean format_is_direct (UgetFormat* f)
{
	return f->protocol == NULL || strcmp (f->protocol, "https") == 0 ||
	       strcmp (f->protocol, "http") == 0;
}

// 1920x800 and 1080x1920 are 1080p
static int  format_get_quality (UgetFormat* f)
{
	static const int  standard[] =
			{144, 240, 360, 480, 720, 1080, 1440, 2160, 4320};
	int  length;
	int  quality;
	guint  i;

	length = MAX (f->width, f->height);
	quality = f->height;
	if (f->width > 0 && f->height > 0)
		quality = MAX (MIN (f->width, f->height), length * 9 / 16);
	for (i = 0; i < G_N_ELEMENTS (standard); i++) {
		if (ABS (quality - standard[i]) * 100 <= standard[i] * 3)
			return standard[i];
	}
	return quality;
}

static int  format_get_codec_rank (UgetFormat* f, int quality)
{
	const char*  codec = f->vcodec ? f->vcodec : "";

	// H.264 can be played by all devices, others are smaller.
	if (g_str_has_prefix (codec, "avc") || g_str_has_prefix (codec, "h264"))
		return quality <= 1080 ? 4 : 1;
	if (g_str_has_prefix (codec, "av01"))
		return 3;
	if (g_str_has_prefix (codec, "vp"))
		return 2;
	return 0;
}

static int  format_get_rank (UgetFormat* f, int quality, const char* preferred_ext)
{
	int  rank;

	rank  = g_strcmp0 (f->ext, preferred_ext) == 0;
	rank  = rank * 2 + format_is_direct (f);
	rank  = rank * 2 + (f->range == NULL || strcmp (f->range, "SDR") == 0);
	rank  = rank * 256 + CLAMP (f->fps, 0, 255);
	rank  = rank * 8 + format_get_codec_rank (f, quality);
	// The direct URL expires, use it if there is nothing else.
	rank  = rank * 2 + !format_has_audio (f);
	// video and audio can't be joined
	if (!format_has_audio (f) && uget_resolver_get_ffmpeg () == NULL)
		rank -= 1 << 24;
	return rank;
}

// ext: file type of the video or preferred type of the audio
static UgetFormat*  find_audio (UgetResolverResult* result, const char* ext)
{
	UgetFormat*  f;
	UgetFormat*  last = NULL;
	UgetFormat*  best = NULL;
	gboolean     webm;
	int          best_rank = -1;
	int          rank;

	// The extractor sorts formats, the last one is the best and it has the
	// original language.
	for (f = (UgetFormat*) result->formats.head; f; f = f->next) {
		if (format_has_audio (f) && !format_has_video (f))
			last = f;
	}

	webm = g_strcmp0 (ext, "webm") == 0;
	for (f = (UgetFormat*) result->formats.head; f; f = f->next) {
		if (!format_has_audio (f) || format_has_video (f))
			continue;
		rank = g_strcmp0 (f->language, last->language) == 0;
		if (webm)
			rank = rank * 2 + (g_strcmp0 (f->ext, "webm") == 0);
		else
			rank = rank * 2 + (g_strcmp0 (f->ext, "m4a") == 0 &&
					f->acodec && g_str_has_prefix (f->acodec, "mp4a"));
		rank = rank * 2 + (f->channels <= 2);
		rank = rank * 2 + (f->acodec != NULL);
		rank = rank * 2 + format_is_direct (f);
		if (rank >= best_rank) {
			best_rank = rank;
			best = f;
		}
	}
	return best;
}

static int64_t  format_get_size (UgetFormat* f, int duration, int* estimated)
{
	if (f->filesize > 0)
		return f->filesize;
	*estimated = TRUE;
	return (int64_t) f->tbr * duration * 1000 / 8;
}

static void  choice_init (UgetFormatChoice* choice, UgetResolverResult* result,
                          UgetFormat* video, UgetFormat* audio)
{
	int64_t  size[2] = {0, 0};

	memset (choice, 0, sizeof (*choice));
	choice->video = video;
	choice->audio = audio;
	if (video) {
		choice->quality = format_get_quality (video);
		size[0] = format_get_size (video, result->duration, &choice->estimated);
	}
	if (audio)
		size[1] = format_get_size (audio, result->duration, &choice->estimated);
	if ((video == NULL || size[0] > 0) && (audio == NULL || size[1] > 0))
		choice->size = size[0] + size[1];
}

static int  compare_quality (const void* a, const void* b)
{
	return ((const UgetFormatChoice*) b)->quality -
	       ((const UgetFormatChoice*) a)->quality;
}

GArray*  uget_resolver_result_get_choices (UgetResolverResult* result,
                                           const char* preferred_ext,
                                           gboolean all)
{
	GArray*           array;
	UgetFormatChoice  choice;
	UgetFormatChoice* other;
	UgetFormat*       f;
	guint             i;

	array = g_array_new (FALSE, FALSE, sizeof (UgetFormatChoice));

	for (f = (UgetFormat*) result->formats.tail; f; f = f->prev) {
		if (!format_has_video (f))
			continue;
		choice_init (&choice, result, f,
				format_has_audio (f) ? NULL : find_audio (result, f->ext));
		for (i = 0; i < array->len && !all; i++) {
			other = &g_array_index (array, UgetFormatChoice, i);
			if (other->quality != choice.quality)
				continue;
			if (format_get_rank (f, choice.quality, preferred_ext) >
			    format_get_rank (other->video, choice.quality, preferred_ext))
				*other = choice;
			break;
		}
		if (all || i == array->len)
			g_array_append_val (array, choice);
	}
	g_array_sort (array, compare_quality);

	if (all) {
		for (f = (UgetFormat*) result->formats.tail; f; f = f->prev) {
			if (format_has_video (f) || !format_has_audio (f))
				continue;
			choice_init (&choice, result, NULL, f);
			g_array_append_val (array, choice);
		}
		return array;
	}

	// low quality is only useful if there is nothing else
	if (array->len && g_array_index (array, UgetFormatChoice, 0).quality >= 360) {
		for (i = array->len; i > 0; i--) {
			other = &g_array_index (array, UgetFormatChoice, i - 1);
			if (other->quality > 0 && other->quality < 360)
				g_array_remove_index (array, i - 1);
		}
	}
	f = find_audio (result, preferred_ext);
	if (f) {
		choice_init (&choice, result, NULL, f);
		g_array_append_val (array, choice);
	}
	return array;
}

int  uget_format_choices_find (GArray* choices, int max_height)
{
	UgetFormatChoice*  choice;
	int    found = -1;
	guint  i;

	for (i = 0; i < choices->len; i++) {
		choice = &g_array_index (choices, UgetFormatChoice, i);
		if (choice->video == NULL)
			break;
		found = (int) i;
		if (max_height <= 0 || choice->quality <= max_height)
			break;
	}
	return (found == -1 && choices->len) ? 0 : found;
}

char*  uget_format_choice_get_selector (const UgetFormatChoice* choice)
{
	const char*  video;
	const char*  audio;
	GString*     selector;

	video = choice->video ? choice->video->format_id : NULL;
	audio = choice->audio ? choice->audio->format_id : NULL;
	if (video == NULL)
		return audio ? g_strdup_printf ("%s/bestaudio", audio) : NULL;

	// Formats can change before the download starts.
	selector = g_string_new (NULL);
	if (audio)
		g_string_append_printf (selector, "%s+%s/%s+bestaudio/", video, audio, video);
	g_string_append_printf (selector, "%s/", video);
	if (choice->video->height > 0) {
		g_string_append_printf (selector,
				audio ? "bestvideo[height<=%d]+bestaudio/" : "best[height<=%d]/",
				choice->video->height);
	}
	g_string_append (selector, "best");
	return g_string_free (selector, FALSE);
}

const char*  uget_format_choice_get_url (const UgetFormatChoice* choice)
{
	UgetFormat*  f = choice->video;

	if (f == NULL || !format_has_audio (f) || !format_is_direct (f))
		return NULL;
	return (f->url && f->url[0]) ? f->url : NULL;
}

// ----------------------------------------------------------------------------
// Async subprocess

typedef struct {
	UgetResolverCallback  callback;
	void*                 user_data;
	char*                 url;       // copy
	GMainContext*         context;   // for callback dispatch
	GCancellable*         cancellable;
} ResolveTask;

static void task_free (ResolveTask* task)
{
	if (task == NULL)
		return;
	g_free (task->url);
	if (task->context)
		g_main_context_unref (task->context);
	if (task->cancellable)
		g_object_unref (task->cancellable);
	g_free (task);
}

static void on_communicate_finished (GObject* source, GAsyncResult* res, gpointer user_data)
{
	ResolveTask* task = user_data;
	GSubprocess* proc = G_SUBPROCESS (source);
	GBytes*      stdout_bytes = NULL;
	GError*      error = NULL;
	UgetResolverResult* result = NULL;
	const char*  data;
	gsize        len;

	g_subprocess_communicate_finish (proc, res, &stdout_bytes, NULL, &error);

	if (g_cancellable_is_cancelled (task->cancellable)) {
		// user_data may be freed
		g_subprocess_force_exit (proc);
		g_clear_error (&error);
		if (stdout_bytes)
			g_bytes_unref (stdout_bytes);
		g_object_unref (proc);
		task_free (task);
		return;
	}

	if (error) {
		result = g_new0 (UgetResolverResult, 1);
		ug_list_init ((UgList*) &result->formats);
		result->error = g_strdup (error->message);
		g_error_free (error);
	}
	else if (!g_subprocess_get_successful (proc)) {
		result = g_new0 (UgetResolverResult, 1);
		ug_list_init ((UgList*) &result->formats);
		result->error = g_strdup_printf (
				"Extractor exited with status %d",
				g_subprocess_get_exit_status (proc));
	}
	else if (stdout_bytes) {
		data = g_bytes_get_data (stdout_bytes, &len);
		result = parse_json (data, len);
	}
	else {
		result = g_new0 (UgetResolverResult, 1);
		ug_list_init ((UgList*) &result->formats);
		result->error = g_strdup ("Extractor returned no output");
	}

	if (stdout_bytes)
		g_bytes_unref (stdout_bytes);
	g_object_unref (proc);

	if (task->callback)
		task->callback (result, task->user_data);
	else
		uget_resolver_result_free (result);

	task_free (task);
}

void uget_resolver_resolve_async (const char* url,
                                  gboolean insecure,
                                  GCancellable* cancellable,
                                  UgetResolverCallback callback,
                                  void* user_data)
{
	ResolveTask*  task;
	GSubprocess*  proc;
	GError*       error = NULL;
	const char*   exe;
	const char*   argv[9];
	int           n_args;

	if (url == NULL || url[0] == 0)
		return;

	if (!uget_resolver_available ()) {
		if (callback) {
			UgetResolverResult* result = g_new0 (UgetResolverResult, 1);
			ug_list_init ((UgList*) &result->formats);
			result->error = g_strdup ("External URL extractor is not installed");
			callback (result, user_data);
		}
		return;
	}

	exe = resolver_resolved;

	n_args = 0;
	if (uget_resolver_get_launcher ())
		argv[n_args++] = uget_resolver_get_launcher ();
	argv[n_args++] = exe;
	argv[n_args++] = "-j";            // dump single JSON line per video
	argv[n_args++] = "--no-warnings";
	argv[n_args++] = "--no-playlist"; // for now, only resolve one item
	if (insecure)
		argv[n_args++] = "--no-check-certificates";
	argv[n_args++] = "--";
	argv[n_args++] = url;
	argv[n_args]   = NULL;
	proc = g_subprocess_newv (argv,
			G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE,
			&error);

	if (proc == NULL) {
		if (callback) {
			UgetResolverResult* result = g_new0 (UgetResolverResult, 1);
			ug_list_init ((UgList*) &result->formats);
			result->error = g_strdup (error ? error->message : "Failed to spawn extractor");
			callback (result, user_data);
		}
		if (error)
			g_error_free (error);
		return;
	}

	task = g_new0 (ResolveTask, 1);
	task->callback = callback;
	task->user_data = user_data;
	task->url = g_strdup (url);
	task->context = g_main_context_ref_thread_default ();
	if (cancellable)
		task->cancellable = g_object_ref (cancellable);

	g_subprocess_communicate_async (proc, NULL, cancellable,
			on_communicate_finished, task);
}
