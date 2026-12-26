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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <UgUtil.h>
#include <UgString.h>
#include <UgetUpdate.h>
#include <UgtkApp.h>
#include <UgtkUtil.h>
#include <UgtkUpdate.h>

#include <glib/gi18n.h>

#ifndef UGTK_UPDATE_URI
#define UGTK_UPDATE_URI     "https://ozgur-as.github.io/uget/version.json"
#endif
#define UGTK_DOWNLOAD_URI   "https://github.com/ozgur-as/uget/releases/latest"

#define SECONDS_PER_DAY     (24 * 60 * 60)
#ifndef UGTK_UPDATE_INTERVAL
#define UGTK_UPDATE_INTERVAL    (60 * 60)
#endif

typedef struct {
	UgtkApp*  app;
	gboolean  manual;     // user is waiting for the result
	char*     version;    // NULL if it failed
	char*     message;
} UpdateCheck;

static gboolean  checking = FALSE;
static gboolean  failed = FALSE;    // don't try again until the next start

static void  update_check_free (UpdateCheck* check)
{
	g_free (check->version);
	g_free (check->message);
	g_free (check);
}

static gint64  get_time (void)
{
	return g_get_real_time () / G_USEC_PER_SEC;
}

static gboolean  is_day_over (gint64 time)
{
	gint64  elapsed = get_time () - time;

	// the clock may have been changed
	return elapsed < 0 || elapsed >= SECONDS_PER_DAY;
}

static void  on_banner_response (UgtkBannerResponse response, gpointer data)
{
	UgtkApp*  app = data;

	if (response == UGTK_BANNER_ACCEPTED)
		ugtk_launch_uri (UGTK_DOWNLOAD_URI);
	if (response == UGTK_BANNER_SKIPPED) {
		ug_free (app->setting.update.skipped);
		app->setting.update.skipped = ug_strdup (app->setting.update.version);
	}
	app->setting.update.closed = get_time ();
}

static void  show_banner (UgtkApp* app)
{
	char*  text;

	text = g_strdup_printf (_("uGet %s is available"), app->setting.update.version);
	ugtk_banner_show (&app->banner, text, app->setting.update.message,
			_("_Download"), _("_Skip This Version"), on_banner_response, app);
	g_free (text);
}

static gboolean  is_newer (UgtkApp* app)
{
	return app->setting.update.version &&
	       uget_update_compare (app->setting.update.version, PACKAGE_VERSION) > 0;
}

// Show it once a day until the user skips the version or installs it.
static void  remind (UgtkApp* app)
{
	if (is_newer (app) && is_day_over (app->setting.update.closed) &&
	    g_strcmp0 (app->setting.update.skipped, app->setting.update.version) != 0)
		show_banner (app);
}

static void  show_result (UgtkApp* app)
{
	GtkAlertDialog*  alert;

	if (failed) {
		alert = gtk_alert_dialog_new ("%s", _("Could not check for updates"));
		gtk_alert_dialog_set_detail (alert, _("Check your internet connection and try again."));
	}
	else {
		alert = gtk_alert_dialog_new ("%s", _("uGet is up to date"));
		gtk_alert_dialog_set_detail (alert, PACKAGE_VERSION);
	}
	gtk_alert_dialog_show (alert, app->window.self);
	g_object_unref (alert);
}

static void  check_thread (GTask* task, gpointer source, gpointer data,
                           GCancellable* cancellable)
{
	UpdateCheck*  check = data;

	check->version = uget_update_fetch (UGTK_UPDATE_URI, &check->message);
	g_task_return_boolean (task, TRUE);
}

static void  on_checked (GObject* source, GAsyncResult* result, gpointer data)
{
	UpdateCheck*  check = g_task_get_task_data (G_TASK (result));
	UgtkApp*      app = check->app;

	checking = FALSE;
	failed = check->version == NULL;
	if (check->version) {
		app->setting.update.time = get_time ();
		ug_free (app->setting.update.version);
		app->setting.update.version = ug_strdup (check->version);
		ug_free (app->setting.update.message);
		app->setting.update.message = check->message ? ug_strdup (check->message) : NULL;
	}

	if (check->manual == FALSE)
		remind (app);
	else if (check->version && is_newer (app))
		show_banner (app);
	else
		show_result (app);
}

static void  start_check (UgtkApp* app, gboolean manual)
{
	UpdateCheck*  check;
	GTask*        task;

	if (checking)
		return;
	checking = TRUE;
	check = g_new0 (UpdateCheck, 1);
	check->app = app;
	check->manual = manual;
	task = g_task_new (NULL, NULL, on_checked, NULL);
	g_task_set_task_data (task, check, (GDestroyNotify) update_check_free);
	g_task_run_in_thread (task, check_thread);
	g_object_unref (task);
}

static gboolean  on_timeout (gpointer data)
{
	UgtkApp*  app = data;

	if (app->setting.update.enable == FALSE)
		return G_SOURCE_CONTINUE;
	if (failed == FALSE && app->setting.offline_mode == FALSE &&
	    is_day_over (app->setting.update.time))
		start_check (app, FALSE);
	else
		remind (app);
	return G_SOURCE_CONTINUE;
}

static gboolean  on_started (gpointer data)
{
	on_timeout (data);
	return G_SOURCE_REMOVE;
}

void  ugtk_update_init (UgtkApp* app)
{
	g_timeout_add_seconds (5, on_started, app);
	g_timeout_add_seconds (UGTK_UPDATE_INTERVAL, on_timeout, app);
}

void  ugtk_update_check (UgtkApp* app)
{
	start_check (app, TRUE);
}
