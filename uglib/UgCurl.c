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

#include <UgCurl.h>

#if defined _WIN32 || defined _WIN64
#include <windows.h>
#include <wchar.h>

#define CA_BUNDLE    L"\\share\\ssl\\ca-bundle.crt"

void  ug_curl_set_ca (CURL* curl)
{
	wchar_t  path[MAX_PATH + sizeof (CA_BUNDLE) / sizeof (wchar_t)];
	char     path_utf8[sizeof (path) / sizeof (wchar_t) * 3];
	wchar_t* sep;
	DWORD    len;
	int      count;

	// certificates installed in Windows, in addition to the bundle
	curl_easy_setopt (curl, CURLOPT_SSL_OPTIONS, (long) CURLSSLOPT_NATIVE_CA);

	// the executable is in "bin", get its parent directory
	len = GetModuleFileNameW (NULL, path, MAX_PATH);
	if (len == 0 || len == MAX_PATH)
		return;
	for (count = 0;  count < 2;  count++) {
		sep = wcsrchr (path, L'\\');
		if (sep == NULL)
			return;
		*sep = 0;
	}
	wcscat (path, CA_BUNDLE);
	if (GetFileAttributesW (path) == INVALID_FILE_ATTRIBUTES)
		return;
	if (WideCharToMultiByte (CP_UTF8, 0, path, -1,
	                         path_utf8, sizeof (path_utf8), NULL, NULL))
		curl_easy_setopt (curl, CURLOPT_CAINFO, path_utf8);
}

#endif  // _WIN32 || _WIN64
