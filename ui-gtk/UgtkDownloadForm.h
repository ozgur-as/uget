/*
 *
 *   Copyright (C) 2005-2020 by C.H. Huang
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


#ifndef UGTK_DOWNLOAD_FORM_H
#define UGTK_DOWNLOAD_FORM_H

#include <gtk/gtk.h>
#include <UgetNode.h>
#include <UgtkProxyForm.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct UgtkDownloadForm    UgtkDownloadForm;
typedef struct UgtkSetting         UgtkSetting;
typedef struct UgtkApp             UgtkApp;

struct UgtkDownloadForm
{
	GtkWindow*  parent;			// parent window of UgtkDownloadForm.self
	UgtkApp*    app;			// for accessing runtime settings
	gboolean    resolve_auto;	// TRUE if current resolve was auto-triggered
	GCancellable*  cancellable;	// cancelled by ugtk_download_form_final()
	GtkWindow*     picker;		// format picker or NULL

	// ----------------------------------------------------
	// General
	//
	GtkWidget*  page_general;
	GtkListBox* card;			// card for URI, file, folder, and category

	GtkWidget*  uri_entry;
	GtkWidget*  file_entry;
	GtkWidget*  folder_entry;

	GtkSwitch*  start;			// start or pause
	GtkWidget*  spin_connections;		// connections

	// ----------------------------------------------------
	// Login and proxy
	//
	GtkWidget*  page_login;

	GtkWidget*  username_entry;
	GtkWidget*  password_entry;

	// ----------------------------------------------------
	// Advanced
	//
	GtkWidget*  page_advanced;

	GtkSpinButton*  spin_download_speed;
	GtkSpinButton*  spin_upload_speed;
	GtkWidget*  spin_retry;		// counts
	GtkWidget*  spin_delay;		// seconds

	GtkWidget*  mirrors_entry;
	GtkWidget*  referrer_entry;
	GtkWidget*  agent_entry;	// user agent
	GtkWidget*  cookie_entry;
	GtkWidget*  post_entry;

	GtkSwitch*  timestamp;
	GtkSwitch*  insecure;
	GtkWidget*  insecure_warning;

	// ----------------------------------------------------
	// User changed entry
	//
	struct UgtkDownloadFormChanged
	{
		gboolean  enable:1;
		gboolean  uri:1;
		gboolean  mirrors:1;
		gboolean  file:1;
		gboolean  folder:1;
		gboolean  user:1;
		gboolean  password:1;
		gboolean  referrer:1;
		gboolean  cookie:1;
		gboolean  post:1;
		gboolean  agent:1;
		gboolean  retry:1;    // spin_retry
		gboolean  delay:1;    // spin_delay
		gboolean  connections:1;        // spin_connections
		gboolean  max_upload_speed:1;   // spin_upload_speed
		gboolean  max_download_speed:1; // spin_download_speed
		gboolean  timestamp:1;
		gboolean  insecure:1;
	} changed;

	gboolean  completed:1;
};

void  ugtk_download_form_init (UgtkDownloadForm* dform, UgtkProxyForm* proxy, GtkWindow* parent, UgtkApp* app);

// stop pending operations. Call this before destroying the parent window.
void  ugtk_download_form_final (UgtkDownloadForm* dform);

// Kick off the external resolver on the current URI text (same as clicking
// the resolve icon). Safe to call even if the resolver is unavailable or
// the URL is not resolvable — becomes a no-op in those cases.
void  ugtk_download_form_trigger_resolve (UgtkDownloadForm* dform);

void  ugtk_download_form_get (UgtkDownloadForm* dform, UgInfo* info);
void  ugtk_download_form_set (UgtkDownloadForm* dform, UgInfo* info, gboolean keep_changed);

void  ugtk_download_form_set_multiple (UgtkDownloadForm* dform, gboolean multiple_mode);
void  ugtk_download_form_set_folders (UgtkDownloadForm* dform, UgtkSetting* setting);
void  ugtk_download_form_get_folders (UgtkDownloadForm* dform, UgtkSetting* setting);
void  ugtk_download_form_complete_entry (UgtkDownloadForm* dform);


#ifdef __cplusplus
}
#endif

#endif  // End of UGTK_DOWNLOAD_FORM_H

