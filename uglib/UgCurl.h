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

#ifndef UG_CURL_H
#define UG_CURL_H

#include <curl/curl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Set where libcurl finds CA certificates. It has a usable default except on
// Windows.
#if defined _WIN32 || defined _WIN64
void  ug_curl_set_ca (CURL* curl);
#else
#define ug_curl_set_ca(curl)
#endif

#ifdef __cplusplus
}
#endif

#endif  // UG_CURL_H
