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
 *
 *  You should have received a copy of the GNU Lesser General Public
 *  License along with this library; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 *  ---
 *
 *  In addition, as a special exception, the copyright holders give
 *  permission to link the code of portions of this program with the
 *  OpenSSL library under certain conditions as described in each
 *  individual source file, and distribute linked combinations
 *  including the two.
 *  You must obey the GNU Lesser General Public License in all respects
 *  for all of the code used other than OpenSSL.  If you modify
 *  file(s) with this exception, you may extend this exception to your
 *  version of the file(s), but you are not obligated to do so.  If you
 *  do not wish to do so, delete this exception statement from your
 *  version.  If you delete this exception statement from all source
 *  files in the program, then also delete it here.
 *
 */

#include <stdlib.h>
#include <string.h>
#include <glib.h>
#include <curl/curl.h>

#include <UgCurl.h>
#include <UgJson.h>
#include <UgetUpdate.h>

#define MAX_LENGTH            (64 * 1024)
#define MAX_MESSAGE_LENGTH    200    // characters

typedef struct {
	char*  version;
	char*  message;
} UpdateInfo;

static gboolean  is_version (const char* text)
{
	int  length;
	int  index;

	length = strspn (text, "0123456789.");
	if (length == 0 || length > 20 || text[length] != 0)
		return FALSE;
	// digits at both ends and between dots
	for (index = 0;  index < length;  index++) {
		if (text[index] == '.' && (index == 0 || index == length - 1 ||
		    text[index + 1] == '.'))
			return FALSE;
	}
	return TRUE;
}

// Return one line of plain text or NULL.
static char*  copy_message (const char* text)
{
	char*  message;
	char*  cur;

	if (g_utf8_validate (text, -1, NULL) == FALSE)
		return NULL;
	message = g_strdup (text);
	for (cur = message;  cur[0];  cur = g_utf8_next_char (cur)) {
		if (g_unichar_isprint (g_utf8_get_char (cur)) == FALSE)
			memset (cur, ' ', g_utf8_next_char (cur) - cur);
	}
	g_strstrip (message);
	if (g_utf8_strlen (message, -1) > MAX_MESSAGE_LENGTH)
		g_utf8_offset_to_pointer (message, MAX_MESSAGE_LENGTH)[0] = 0;
	if (message[0] == 0) {
		g_free (message);
		return NULL;
	}
	return message;
}

// Other names and types may be used by later versions, ignore them.
static UgJsonError  parse_info (UgJson* json, const char* name, const char* value,
                                void* dest, void* data)
{
	UpdateInfo*  info = dest;

	if (json->type != UG_JSON_STRING)
		return UG_JSON_ERROR_NONE;
	if (strcmp (name, "version") == 0 && is_version (value)) {
		g_free (info->version);
		info->version = g_strdup (value);
	}
	else if (strcmp (name, "message") == 0) {
		g_free (info->message);
		info->message = copy_message (value);
	}
	return UG_JSON_ERROR_NONE;
}

char*  uget_update_parse (const char* text, int length, char** message)
{
	UpdateInfo   info = {NULL, NULL};
	UgJsonError  error;
	UgJson       json;
	int          completed;

	*message = NULL;
	if (length == -1)
		length = strlen (text);

	ug_json_init (&json);
	ug_json_begin_parse (&json);
	ug_json_push (&json, parse_info, &info, NULL);
	ug_json_push (&json, ug_json_parse_object, NULL, NULL);
	error = ug_json_parse (&json, text, length);
	completed = ug_json_is_completed (&json);
	ug_json_end_parse (&json);
	ug_json_final (&json);

	if (error < 0 || completed == FALSE || info.version == NULL) {
		g_free (info.version);
		g_free (info.message);
		return NULL;
	}
	*message = info.message;
	return info.version;
}

int  uget_update_compare (const char* version1, const char* version2)
{
	long   number1, number2;
	char*  end;

	while (version1[0] || version2[0]) {
		number1 = strtol (version1, &end, 10);
		version1 = (end[0] == '.') ? end + 1 : end + strlen (end);
		number2 = strtol (version2, &end, 10);
		version2 = (end[0] == '.') ? end + 1 : end + strlen (end);
		if (number1 != number2)
			return (number1 > number2) ? 1 : -1;
	}
	return 0;
}

static size_t  on_write (char* data, size_t size, size_t count, void* user_data)
{
	GString*  text = user_data;

	size *= count;
	if (text->len + size > MAX_LENGTH)
		return 0;
	g_string_append_len (text, data, size);
	return size;
}

char*  uget_update_fetch (const char* url, char** message)
{
	CURL*     curl;
	CURLcode  code;
	GString*  text;
	long      status = 0;
	char*     version = NULL;

	*message = NULL;
	curl = curl_easy_init ();
	if (curl == NULL)
		return NULL;

	text = g_string_new (NULL);
	ug_curl_set_ca (curl);
	curl_easy_setopt (curl, CURLOPT_URL, url);
	curl_easy_setopt (curl, CURLOPT_USERAGENT, "uGet");
	if (g_str_has_prefix (url, "https:")) {
		curl_easy_setopt (curl, CURLOPT_PROTOCOLS_STR, "https");
		curl_easy_setopt (curl, CURLOPT_REDIR_PROTOCOLS_STR, "https");
	}
	curl_easy_setopt (curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt (curl, CURLOPT_MAXREDIRS, 5L);
	curl_easy_setopt (curl, CURLOPT_TIMEOUT, 20L);
	curl_easy_setopt (curl, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt (curl, CURLOPT_WRITEFUNCTION, on_write);
	curl_easy_setopt (curl, CURLOPT_WRITEDATA, text);
	code = curl_easy_perform (curl);
	curl_easy_getinfo (curl, CURLINFO_RESPONSE_CODE, &status);
	curl_easy_cleanup (curl);

	if (code == CURLE_OK && status == 200)
		version = uget_update_parse (text->str, text->len, message);
	g_string_free (text, TRUE);
	return version;
}
