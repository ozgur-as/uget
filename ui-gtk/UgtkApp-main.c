/*
 *
 *   Copyright (C) 2012-2020 by C.H. Huang
 *   plushuang.tw@gmail.com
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

#define _XOPEN_SOURCE 700
// ----------------------------------------------------------------------------
// Windows

#if defined _WIN32 || defined _WIN64

// This is for ATTACH_PARENT_PROCESS and LCIDToLocaleName()
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00	// Windows 10
#endif

#include <stdio.h>
// winsock2.h must precede windows.h: UgtkApp.h reaches UgSocket.h (and so
// ws2tcpip.h) further down, and windows.h would otherwise pull in winsock v1.
#include <winsock2.h>
#include <windows.h>

static void atexit_callback (void)
{
	fflush (stdout);
	fflush (stderr);
	FreeConsole ();
}

static void win32_console_init (void)
{
	typedef BOOL (CALLBACK* LPFNATTACHCONSOLE) (DWORD);
	LPFNATTACHCONSOLE	AttachConsole;
	HMODULE				hmod;

	// If stdout hasn't been redirected to a file, alloc a console
	//  (_istty() doesn't work for stuff using the GUI subsystem)
	if (_fileno(stdout) == -1 || _fileno(stdout) == -2) {
		AttachConsole = NULL;
#ifdef UNICODE
		if ((hmod = GetModuleHandle(L"kernel32.dll")))
#else
		if ((hmod = GetModuleHandle("kernel32.dll")))
#endif
		{
			AttachConsole = (LPFNATTACHCONSOLE) GetProcAddress(hmod, "AttachConsole");
		}
		if ( (AttachConsole && AttachConsole (ATTACH_PARENT_PROCESS)) || AllocConsole() )
		{
			freopen("CONOUT$", "w", stdout);
			freopen("CONOUT$", "w", stderr);
			atexit (atexit_callback);
		}
	}
}

#if defined _WINDOWS
int WINAPI WinMain (HINSTANCE hThisInstance,
                    HINSTANCE hPrevInstance,
                    LPSTR lpszArgument,
                    int nFunsterStil)
{
	int	main (int argc, char** argv);	// below main()

	return  main (__argc, __argv);
}
#endif // _WINDOWS

#else
#include <unistd.h>    // sync()
#include <glib-unix.h> // g_unix_signal_add()
#endif // _WIN32 || _WIN64

// ----------------------------------------------------------------------------

#include <stdlib.h>    // exit(), EXIT_SUCCESS, EXIT_FAILURE
#include <signal.h>    // signal(), SIGTERM
#include <UgUtil.h>
#include <UgFileUtil.h>
#include <UgtkApp.h>

// OpenSSL
#ifdef USE_OPENSSL
#include <UgThread.h>
#include <openssl/crypto.h>

static UgMutex* lockarray;

static void __attribute__((unused)) lock_callback (int mode, int type, char *file, int line)
{
	(void)file;
	(void)line;

	if (mode & CRYPTO_LOCK) {
		ug_mutex_lock (&(lockarray[type]));
	}
	else {
		ug_mutex_unlock (&(lockarray[type]));
	}
}

static unsigned long __attribute__((unused)) thread_id (void)
{
	unsigned long ret;

	ret = (unsigned long) ug_thread_self();
	return(ret);
}

static void  init_locks (void)
{
	int i;

	lockarray = (UgMutex*) OPENSSL_malloc (CRYPTO_num_locks() *
	                                       sizeof(UgMutex));
	for (i=0; i<CRYPTO_num_locks(); i++) {
		ug_mutex_init (&(lockarray[i]));
	}

	CRYPTO_set_id_callback ((unsigned long (*)())thread_id);
	CRYPTO_set_locking_callback ((void (*)())lock_callback);
}

static void kill_locks(void)
{
	int i;

	CRYPTO_set_locking_callback (NULL);
	for (i = 0; i < CRYPTO_num_locks (); i++)
		ug_mutex_clear (&(lockarray[i]));

	OPENSSL_free(lockarray);
}
#endif // USE_OPENSSL

// GnuTLS
#ifdef USE_GNUTLS
#include <gcrypt.h>
#include <errno.h>

GCRY_THREAD_OPTION_PTHREAD_IMPL;

static void init_locks (void)
{
	gcry_control (GCRYCTL_SET_THREAD_CBS, &gcry_threads_pthread);
}

#define kill_locks()
#endif // USE_GNUTLS

// libnotify
#ifdef HAVE_LIBNOTIFY
#include <libnotify/notify.h>
#endif

// GStreamer
#ifdef HAVE_GSTREAMER
#include <gst/gst.h>
gboolean  gst_inited  = FALSE;
#endif

#include <glib/gi18n.h>

// ----------------------------------------------------------------------------
// SIGTERM
UgtkApp*  ugtk_app;
gboolean  ugtk_quitting = FALSE;

#if !(defined _WIN32 || defined _WIN64)
// called from main loop, it is safe to save data here.
static gboolean  on_unix_signal (gpointer data)
{
	if (ugtk_quitting == FALSE) {
		ugtk_quitting = TRUE;
		ugtk_app_quit (ugtk_app);
		sync ();
	}
	return G_SOURCE_REMOVE;
}
#else
static void sys_signal_handler (int sig)
{
//	void  ug_socket_server_close (UgSocketServer* server);

	switch (sig) {
	case SIGINT:  // Ctrl-C
	case SIGTERM: // termination request
	case SIGABRT: // Abnormal termination (abort)
//	case SIGQUIT:
		// avoid crash when program re-enter signal handler.
		if (ugtk_quitting == FALSE) {
			ugtk_quitting = TRUE;
			// This will quit gtk_main() to main()
			ugtk_app_quit (ugtk_app);
		}
		break;

//	case SIGSEGV:
//		signal (SIGSEGV, NULL);
//		ug_socket_server_close (ugtk_app->rpc->server);
//		break;

	default:
		break;
	}
}
#endif // _WIN32 || _WIN64

/*
static void sys_set_sigaction ()
{
    struct sigaction action, old_action;

    action.sa_handler = sys_signal_handler;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;
    //action.sa_flags |= SA_RESTART;

    sigaction(SIGINT, NULL, &old_action);
    if (old_action.sa_handler != SIG_IGN) {
        sigaction(SIGINT, &action, NULL);
    }
}
*/

#if defined _WIN32 || defined _WIN64
// gettext uses the language of the regional format by default,
// use the display language of Windows instead.
static void win32_init_language (void)
{
	WCHAR    wname[LOCALE_NAME_MAX_LENGTH];
	gchar*   name;
	gchar**  part;
	gchar*   region;
	GString* languages;
	guint    n_part;

	if (g_getenv ("LANGUAGE") || g_getenv ("LC_ALL") ||
	    g_getenv ("LC_MESSAGES") || g_getenv ("LANG"))
		return;
	if (LCIDToLocaleName (MAKELCID (GetUserDefaultUILanguage (), SORT_DEFAULT),
	                      wname, LOCALE_NAME_MAX_LENGTH, 0) == 0)
		return;
	name = g_utf16_to_utf8 (wname, -1, NULL, NULL, NULL);
	if (name == NULL)
		return;

	// language[-script][-region], for example "de-DE" and "sr-Latn-RS"
	part = g_strsplit (name, "-", 3);
	n_part = g_strv_length (part);
	languages = g_string_new (NULL);
	if (n_part == 3 && strcmp (part[1], "Latn") == 0)
		g_string_append_printf (languages, "%s@latin:%s@Latn:", part[0], part[0]);
	region = (n_part > 1) ? part[n_part - 1] : NULL;
	if (region && strlen (region) == 2)
		g_string_append_printf (languages, "%s_%s:", part[0], region);
	if (n_part > 0) {
		g_string_append (languages, part[0]);
		g_setenv ("LANGUAGE", languages->str, TRUE);
	}
	g_string_free (languages, TRUE);
	g_strfreev (part);
	g_free (name);
}
#endif // _WIN32 || _WIN64

// ----------------------------------------------------------------------------
// main ()

int  main (int argc, char** argv)
{
	UgetRpc*  rpc;

#if defined _WIN32 || defined _WIN64
	// GLib does not reliably resolve its system data directories relative to
	// the executable on Windows, so a relocatable install (the portable zip,
	// or any non-default install path) would not find the bundled GSettings
	// schemas. Point it at them before anything touches GSettings. Set only
	// when unset, so an explicit override from the environment still wins.
	{
		gchar* schema_dir = g_build_filename (ugtk_get_data_dir (),
		                                      "glib-2.0", "schemas", NULL);
		g_setenv ("GSETTINGS_SCHEMA_DIR", schema_dir, FALSE);
		g_free (schema_dir);
	}
	win32_init_language ();
	// argv can't have characters that are not in the ANSI code page
	argv = g_win32_get_command_line ();
	argc = g_strv_length (argv);
#endif

	// I18N
	bindtextdomain (GETTEXT_PACKAGE, LOCALEDIR);
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
	textdomain (GETTEXT_PACKAGE);

	// Command line
	if (ug_args_find_version (argc-1, argv+1)) {
#if defined _WIN32 || defined _WIN64
		win32_console_init ();
#endif
		g_print ("uGet " PACKAGE_VERSION " for GTK+" "\n");
		return EXIT_SUCCESS;
	}
	if (ug_args_find_help (argc-1, argv+1)) {
#if defined _WIN32 || defined _WIN64
		win32_console_init ();
#endif
		ug_option_entry_print_help (uget_option_entry,
		                            argv[0], "[URL]", NULL);
		return EXIT_SUCCESS;
	}

	// JSON-RPC server
	rpc = uget_rpc_new (NULL);
#ifdef USE_UNIX_DOMAIN_SOCKET
	rpc->backup_dir = ug_build_filename (ugtk_get_config_dir (),
	                                     UGTK_APP_DIR, "RPC-socket", NULL);
	uget_rpc_use_unix_socket (rpc, rpc->backup_dir, -1);
	ug_free (rpc->backup_dir);
#endif
	rpc->backup_dir = g_build_filename (ugtk_get_config_dir (),
	                                    UGTK_APP_DIR, "attachment", NULL);
	ug_create_dir_all (rpc->backup_dir, -1);
	if (uget_rpc_start_server (rpc, TRUE))
		uget_rpc_send_command (rpc, argc-1, argv+1);
	else {
		uget_rpc_send_command (rpc, argc-1, argv+1);
		uget_rpc_free (rpc);
		return EXIT_SUCCESS;
	}

	// GTK+
	// Set prgname so GTK4/Wayland uses "uget-gtk" as the app-id,
	// matching the uget-gtk.desktop file for window icon lookup.
	g_set_prgname ("uget-gtk");
	// Disable CSD to prefer native Windows titlebar
#if defined _WIN32 || defined _WIN64
	g_setenv ("GTK_CSD", "0", TRUE);
#endif
	gtk_init ();
	// SSL
#if defined USE_GNUTLS || defined USE_OPENSSL
	init_locks ();
#endif
	// libnotify
#ifdef HAVE_LIBNOTIFY
	notify_init ("uGet");
#endif
	// GStreamer
#ifdef HAVE_GSTREAMER
	gst_inited = gst_init_check (&argc, &argv, NULL);
#endif

	ugtk_app = g_malloc0 (sizeof (UgtkApp));
	ugtk_app_init (ugtk_app, rpc);

	// signal handler
#if defined _WIN32 || defined _WIN64
	signal (SIGINT,  sys_signal_handler);
	signal (SIGTERM, sys_signal_handler);
	signal (SIGABRT, sys_signal_handler);
#else
	g_unix_signal_add (SIGINT,  on_unix_signal, NULL);
	g_unix_signal_add (SIGTERM, on_unix_signal, NULL);
#endif
//	signal (SIGSEGV, sys_signal_handler);
//	signal (SIGQUIT, sys_signal_handler);

	while (g_list_model_get_n_items (gtk_window_get_toplevels ()) > 0)
		g_main_context_iteration (NULL, TRUE);

	// avoid crash when program re-enter signal handler.
	ugtk_quitting = TRUE;
	// clear/free other resource
	uget_app_clear_attachment ((UgetApp*) ugtk_app);
	ugtk_app_final (ugtk_app);
	g_free (ugtk_app);

	// sleep 2 second to wait thread and shutdown RPC
	g_usleep (1000000);
	uget_rpc_free (rpc);
	g_usleep (1000000);

	// libnotify
#ifdef HAVE_LIBNOTIFY
	if (notify_is_initted ())
		notify_uninit ();
#endif
	// SSL
#if defined USE_GNUTLS || defined USE_OPENSSL
	kill_locks ();
#endif

	return EXIT_SUCCESS;
}

