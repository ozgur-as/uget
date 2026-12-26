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

// External URL resolver: invokes a configurable extractor (default: yt-dlp)
// to convert a page URL into one or more direct download URLs.
//
// The resolver runs the extractor as a subprocess with `-j <url>` and parses
// its JSON output. It is intentionally vendor-neutral — no specific site
// names are referenced anywhere in the source.

#ifndef UGET_RESOLVER_H
#define UGET_RESOLVER_H

#include <stdint.h>
#include <gio/gio.h>
#include <UgList.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct UgetFormat            UgetFormat;
typedef struct UgetResolverResult    UgetResolverResult;

// One downloadable stream / format returned by the extractor.
struct UgetFormat
{
	UG_LINK_MEMBERS (UgetFormat, UgetFormat, self);
//	UgetFormat*  self;
//	UgetFormat*  next;
//	UgetFormat*  prev;

	char*    format_id;     // extractor-specific id
	char*    url;           // direct media URL
	char*    ext;           // container extension ("mp4", "webm", ...)
	char*    vcodec;        // video codec, or NULL/"none" for audio-only
	char*    acodec;        // audio codec, or NULL/"none" for video-only
	int      width;
	int      height;
	int      fps;
	int      tbr;           // total bitrate (kbps), 0 if unknown
	int64_t  filesize;      // bytes, 0 if unknown
	int      channels;      // audio channels, 0 if unknown
	char*    language;      // language of audio or NULL
	char*    note;          // description from the extractor or NULL
	char*    protocol;      // "https", "m3u8_native", ...
	char*    range;         // "SDR", "HDR10", ... or NULL
};

// What the user can select. A video without sound has a matching audio stream.
typedef struct
{
	UgetFormat*  video;     // NULL if it is sound only
	UgetFormat*  audio;     // NULL if the video has sound
	int          quality;   // 1080, 720, ... 0 if unknown
	int64_t      size;      // video + audio in bytes, 0 if unknown
	int          estimated; // size was calculated from bitrate
} UgetFormatChoice;

// Result of a resolution attempt.
struct UgetResolverResult
{
	char*    title;         // page / video title
	char*    extractor;     // generic extractor identifier returned by tool
	char*    domain;        // domain of the page or NULL
	int      duration;      // seconds, 0 if unknown
	UgList   formats;       // list of UgetFormat
	char*    error;         // NULL on success, error message otherwise
};

// Callback signature. The result is owned by the callee — call
// uget_resolver_result_free() when done.
typedef void (*UgetResolverCallback)(UgetResolverResult* result, void* user_data);

// Probe the system for an external resolver. Returns 1 if found, 0 otherwise.
// Caches the result; call uget_resolver_invalidate() to re-probe.
int          uget_resolver_available (void);
void         uget_resolver_invalidate (void);

// Override the resolver executable path (NULL = look up "yt-dlp" in PATH).
// Used by settings.
void         uget_resolver_set_path (const char* path);
const char*  uget_resolver_get_path (void);

// Return absolute path of the extractor or NULL if it was not found.
const char*  uget_resolver_get_program (void);

// The extractor uses ffmpeg to join video and audio. Most sites have separate
// streams if quality is higher than 360p.
// path: NULL = look up in the folder of the extractor and PATH.
void         uget_resolver_set_ffmpeg_path (const char* path);
// Return absolute path of ffmpeg or NULL if it was not found.
const char*  uget_resolver_get_ffmpeg (void);
// format_id: value for option "-f" of the extractor or NULL
int          uget_resolver_format_needs_ffmpeg (const char* format_id);

// Program that must be placed before the extractor in the command line.
// It is NULL if the extractor can be run directly.
const char*  uget_resolver_get_launcher (void);

// Heuristic: returns 1 if the URL looks like something the resolver should
// handle (page URL, no obvious file extension). Returns 0 for direct file
// URLs that should go straight to the HTTP downloader.
int          uget_resolver_should_handle (const char* url);

// Returns 1 if the URL is the page of a video, it can't be downloaded without
// the resolver.
int          uget_resolver_is_video_page (const char* url);

// If it is disabled, pages of videos are downloaded like other files.
void         uget_resolver_set_enabled (int enabled);
int          uget_resolver_get_enabled (void);

// Used if the user did not select a format.
// max_height: 0 = no limit. ext: preferred file type, it can be NULL.
void         uget_resolver_set_preferred (int max_height, const char* ext);

// Value for option "-S" of the extractor. It is NULL if nothing is preferred.
// Free it by g_free().
char*        uget_resolver_get_sort_order (void);

// Spawn the extractor on the given URL and call back with the result.
// The callback always runs on the same GLib main context as the caller.
// Caller retains ownership of `url` (it is copied internally).
// If cancellable is cancelled, the extractor is stopped and the callback is
// not called. cancellable can be NULL.
// insecure: don't verify certificate of the server.
void         uget_resolver_resolve_async (const char* url,
                                          gboolean insecure,
                                          GCancellable* cancellable,
                                          UgetResolverCallback callback,
                                          void* user_data);

// Free a result returned to a callback.
void         uget_resolver_result_free (UgetResolverResult* result);

// Get what can be selected, best first and sound only at the end.
// all: FALSE = one for each quality and one for sound, TRUE = all formats.
// preferred_ext can be NULL.
// Elements are UgetFormatChoice, they are valid until the result is freed.
// Free the array by g_array_unref().
GArray*      uget_resolver_result_get_choices (UgetResolverResult* result,
                                               const char* preferred_ext,
                                               gboolean all);

// Return index of the best choice that is not higher than max_height.
// max_height: 0 = no limit. Return -1 if there is no choice.
int          uget_format_choices_find (GArray* choices, int max_height);

// Value for option "-f" of the extractor. Free it by g_free().
char*        uget_format_choice_get_selector (const UgetFormatChoice* choice);

// Return URL if one HTTP request can get the video with sound, otherwise NULL.
const char*  uget_format_choice_get_url (const UgetFormatChoice* choice);

// Free a single format (used internally; exposed for convenience).
void         uget_format_free (UgetFormat* format);

#ifdef __cplusplus
}
#endif

#endif  // UGET_RESOLVER_H
