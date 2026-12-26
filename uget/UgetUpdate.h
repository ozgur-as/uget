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

#ifndef UGET_UPDATE_H
#define UGET_UPDATE_H

#ifdef __cplusplus
extern "C" {
#endif

// text is JSON. Message for the user is optional and other names are ignored.
// {"version": "2.3.1", "message": "text"}
// Return version number or NULL if text is not valid. length can be -1.
// message is set to one line of plain text or NULL. Free both by g_free().
char*  uget_update_parse (const char* text, int length, char** message);

// Return < 0, 0 or > 0 like strcmp().  2.10 is newer than 2.9
int    uget_update_compare (const char* version1, const char* version2);

// Download a small JSON file that has the version number of the last release.
// The request has no information about the user or the system.
// It blocks up to 20 seconds, call it in a thread. Return NULL if it failed.
char*  uget_update_fetch (const char* url, char** message);

#ifdef __cplusplus
}
#endif

#endif  // UGET_UPDATE_H
