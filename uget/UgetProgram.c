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

#include <glib.h>

#include <UgetProgram.h>

#ifdef _WIN32
#define EXE_SUFFIX   ".exe"
#else
#define EXE_SUFFIX   ""
#endif

char*  uget_find_program (const char* path, const char* name)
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
	if (result == NULL && g_path_is_absolute (path) == FALSE) {
		file = g_strconcat (g_get_user_data_dir (),
				"\\Microsoft\\WinGet\\Links\\", name, EXE_SUFFIX, NULL);
		if (g_file_test (file, G_FILE_TEST_IS_EXECUTABLE))
			return file;
		g_free (file);
	}
#endif
	return result;
}
