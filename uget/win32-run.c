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
// uget-run.exe: run a command-line program without a console window.
//
//   uget-run.exe PROGRAM [ARGUMENT]...
//
// GSubprocess can't pass CREATE_NO_WINDOW, so Windows opens a console window
// for programs started by uGet. The program and its child processes are
// terminated together with this one.

#define UNICODE
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <io.h>
#include <windows.h>

// skip the first argument, path of a program has no escaped quotes.
static WCHAR* skip_program (WCHAR* cur)
{
	int  quoted = 0;

	for (;  *cur;  cur++) {
		if (*cur == L'"')
			quoted = !quoted;
		else if (quoted == 0 && (*cur == L' ' || *cur == L'\t'))
			break;
	}
	while (*cur == L' ' || *cur == L'\t')
		cur++;
	return cur;
}

// The C runtime knows handles that were passed by _wspawnv().
static HANDLE get_std_handle (int fd)
{
	SECURITY_ATTRIBUTES  attr = {sizeof (attr), NULL, TRUE};
	HANDLE  handle;

	handle = (HANDLE) _get_osfhandle (fd);
	if (handle == INVALID_HANDLE_VALUE || handle == (HANDLE)(intptr_t) -2 ||
	    SetHandleInformation (handle, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) == 0)
	{
		handle = CreateFileW (L"NUL", GENERIC_READ | GENERIC_WRITE,
		                      FILE_SHARE_READ | FILE_SHARE_WRITE, &attr,
		                      OPEN_EXISTING, 0, NULL);
	}
	return handle;
}

int WINAPI WinMain (HINSTANCE instance, HINSTANCE prev, LPSTR args, int show)
{
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION  limit = {0};
	PROCESS_INFORMATION  info;
	STARTUPINFOW  startup = {0};
	HANDLE  job;
	DWORD   status = 127;

	(void) instance;
	(void) prev;
	(void) args;
	(void) show;

	startup.cb = sizeof (startup);
	startup.dwFlags = STARTF_USESTDHANDLES;
	startup.hStdInput  = get_std_handle (0);
	startup.hStdOutput = get_std_handle (1);
	startup.hStdError  = get_std_handle (2);

	if (CreateProcessW (NULL, skip_program (GetCommandLineW ()), NULL, NULL,
	                    TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, NULL,
	                    &startup, &info) == 0)
		return status;

	job = CreateJobObjectW (NULL, NULL);
	if (job) {
		limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		SetInformationJobObject (job, JobObjectExtendedLimitInformation,
		                         &limit, sizeof (limit));
		AssignProcessToJobObject (job, info.hProcess);
	}
	ResumeThread (info.hThread);

	WaitForSingleObject (info.hProcess, INFINITE);
	GetExitCodeProcess (info.hProcess, &status);
	return status;
}
