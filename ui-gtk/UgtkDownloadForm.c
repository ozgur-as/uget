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

#include <UgUri.h>
#include <UgString.h>
#include <UgtkDownloadForm.h>
#include <UgetData.h>
#include <UgetResolver.h>
#include <UgtkApp.h>		// UGTK_APP_NAME
#include <UgtkFormatPicker.h>

#include <glib/gi18n.h>

static inline void set_margin_all(GtkWidget* w, int m) {
	gtk_widget_set_margin_start(w, m);
	gtk_widget_set_margin_end(w, m);
	gtk_widget_set_margin_top(w, m);
	gtk_widget_set_margin_bottom(w, m);
}

static void ugtk_download_form_init_page1 (UgtkDownloadForm* dform, UgtkProxyForm* proxy);
static void ugtk_download_form_init_page2 (UgtkDownloadForm* dform);
//	signal handler
static void on_spin_changed (GtkEditable *editable, UgtkDownloadForm* dform);
static void on_entry_changed (GtkEditable *editable, UgtkDownloadForm* dform);
static void on_uri_entry_changed (GtkEditable *editable, UgtkDownloadForm* dform);
static void on_http_entry_changed (GtkEditable *editable, UgtkDownloadForm* dform);
static void on_insecure_toggled (GtkCheckButton* button, UgtkDownloadForm* dform);
static void on_select_folder (GtkEntry* entry, GtkEntryIconPosition icon_pos, GdkEvent* event, UgtkDownloadForm* dform);
static void on_select_cookie (GtkEntry* entry, GtkEntryIconPosition icon_pos, GdkEvent* event, UgtkDownloadForm* dform);
static void on_select_post   (GtkEntry* entry, GtkEntryIconPosition icon_pos, GdkEvent* event, UgtkDownloadForm* dform);
static void on_uri_resolve_pressed (GtkEntry* entry, GtkEntryIconPosition icon_pos, UgtkDownloadForm* dform);

void  ugtk_download_form_init (UgtkDownloadForm* dform, UgtkProxyForm* proxy, GtkWindow* parent, UgtkApp* app)
{
	dform->changed.enable   = TRUE;
	dform->changed.uri      = FALSE;
	dform->changed.file     = FALSE;
	dform->changed.folder   = FALSE;
	dform->changed.user     = FALSE;
	dform->changed.password = FALSE;
	dform->changed.referrer = FALSE;
	dform->changed.cookie   = FALSE;
	dform->changed.post     = FALSE;
	dform->changed.agent    = FALSE;
	dform->changed.retry    = FALSE;
	dform->changed.delay    = FALSE;
	dform->changed.timestamp= FALSE;
	dform->changed.insecure = FALSE;
	dform->parent = parent;
	dform->app = app;
	dform->cancellable = g_cancellable_new ();
	dform->picker = NULL;

	ugtk_download_form_init_page1 (dform, proxy);
	ugtk_download_form_init_page2 (dform);
}

void  ugtk_download_form_final (UgtkDownloadForm* dform)
{
	g_cancellable_cancel (dform->cancellable);
	g_clear_object (&dform->cancellable);
	// this calls on_format_picked() with NULL
	if (dform->picker)
		gtk_window_close (dform->picker);
}

static void ugtk_download_form_init_page1 (UgtkDownloadForm* dform, UgtkProxyForm* proxy)
{
	GtkWidget*  widget;
	GtkGrid*    top_grid;
	GtkGrid*    grid;
	GtkWidget*  frame;
	GtkBox*	    top_vbox;
	GtkWidget*  vbox;
	GtkWidget*  hbox;

	dform->page1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	top_vbox = (GtkBox*) dform->page1;
	top_vbox = (GtkBox*) dform->page1;
	g_object_set (top_vbox, "margin-start", 2, "margin-end", 2, "margin-top", 2, "margin-bottom", 2, NULL);

	top_grid = (GtkGrid*) gtk_grid_new ();
	gtk_box_append (top_vbox, (GtkWidget*) top_grid);

	// URL - entry
	widget = gtk_entry_new ();
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	g_object_set (widget, "margin-start", 1, "margin-end", 1, NULL);
	g_object_set (widget, "margin-top", 2, "margin-bottom", 2, NULL);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (top_grid, widget, 1, 0, 2, 1);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_uri_entry_changed), dform);
	// Secondary icon: resolve media stream formats via external extractor
	gtk_entry_set_icon_from_icon_name (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY, "edit-find-symbolic");
	gtk_entry_set_icon_tooltip_text (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY,
			_("Fetch media stream formats from this URL"));
	gtk_entry_set_icon_activatable (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY, TRUE);
	gtk_entry_set_icon_sensitive (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY, FALSE);
	g_signal_connect (widget, "icon-press",
			G_CALLBACK (on_uri_resolve_pressed), dform);
	dform->uri_entry = widget;
	// URL - label
	widget = gtk_label_new_with_mnemonic (_("_URI:"));
	gtk_label_set_mnemonic_widget (GTK_LABEL(widget), dform->uri_entry);
	g_object_set (widget, "margin-start", 3, "margin-end", 3, NULL);
	g_object_set (widget, "margin-top", 2, "margin-bottom", 2, NULL);
	gtk_grid_attach (top_grid, widget, 0, 0, 1, 1);
	dform->uri_label = widget;

	// Mirrors - entry
	widget = gtk_entry_new ();
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	g_object_set (widget, "margin-start", 1, "margin-end", 1, NULL);
	g_object_set (widget, "margin-top", 2, "margin-bottom", 2, NULL);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (top_grid, widget, 1, 1, 2, 1);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_uri_entry_changed), dform);
	dform->mirrors_entry = widget;
	// Mirrors - label
	widget = gtk_label_new_with_mnemonic (_("Mirrors:"));
	gtk_label_set_mnemonic_widget (GTK_LABEL(widget), dform->mirrors_entry);
	g_object_set (widget, "margin-start", 3, "margin-end", 3, NULL);
	g_object_set (widget, "margin-top", 2, "margin-bottom", 2, NULL);
	gtk_grid_attach (top_grid, widget, 0, 1, 1, 1);
	dform->mirrors_label = widget;

	// File - entry
	widget = gtk_entry_new ();
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	gtk_entry_set_placeholder_text (GTK_ENTRY (widget),
			_("Leave blank to use default filename ..."));
	set_margin_all (widget, 1);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (top_grid, widget,  1, 2, 2, 1);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_entry_changed), dform);
	dform->file_entry = widget;
	// File - label
	widget = gtk_label_new_with_mnemonic (_("File:"));
	gtk_label_set_mnemonic_widget (GTK_LABEL (widget), dform->file_entry);
	g_object_set (widget, "margin-start", 3, "margin-end", 3, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (top_grid, widget,  0, 2, 1, 1);
	dform->file_label = widget;

	// Folder - entry + icon
	widget = gtk_entry_new ();
	dform->folder_combo = widget;
	dform->folder_entry = widget;
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	gtk_entry_set_icon_from_icon_name (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY, "folder-symbolic");
	gtk_entry_set_icon_tooltip_text (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY, _("Select Folder"));
	set_margin_all (widget, 1);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (top_grid, widget,  1, 3, 1, 1);
	g_signal_connect (widget, "icon-release",
			G_CALLBACK (on_select_folder), dform);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_entry_changed), dform);
	// Folder - label
	widget = gtk_label_new_with_mnemonic (_("_Folder:"));
	gtk_label_set_mnemonic_widget(GTK_LABEL (widget), dform->folder_combo);
	g_object_set (widget, "margin-start", 3, "margin-end", 3, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (top_grid, widget,  0, 3, 1, 1);

	// Referrer - entry
	widget = gtk_entry_new ();
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	set_margin_all (widget, 1);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (top_grid, widget, 1, 4, 2, 1);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_http_entry_changed), dform);
	dform->referrer_entry = widget;
	// Referrer - label
	widget = gtk_label_new_with_mnemonic (_("Referrer:"));
	gtk_label_set_mnemonic_widget (GTK_LABEL (widget), dform->referrer_entry);
	g_object_set (widget, "margin-start", 3, "margin-end", 3, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (top_grid, widget, 0, 4, 1, 1);
//	dform->referrer_label = widget;

	// ----------------------------------------------------
	// Connections
	// HBox for Connections
	hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_box_append (top_vbox, hbox);
	// connections - spin button
	widget = gtk_spin_button_new_with_range (1.0, 16.0, 1.0);
	gtk_spin_button_set_activates_default (GTK_SPIN_BUTTON (widget), TRUE);
	gtk_box_append (GTK_BOX (hbox), widget);
	dform->spin_connections = widget;
	// "Max Connections:" - title label
	widget = gtk_label_new_with_mnemonic (_("_Max Connections:"));
	gtk_label_set_mnemonic_widget ((GtkLabel*)widget, dform->spin_connections);
	gtk_box_append (GTK_BOX (hbox), widget);
	dform->title_connections = widget;

	// ----------------------------------------------------
	// HBox for "Status" and "Login"
	hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_box_append (top_vbox, hbox);

	// ----------------------------------------------------
	// frame for Status (start mode)
	frame = gtk_frame_new (_("Status"));
	vbox = (GtkWidget*) gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
	g_object_set (vbox, "margin-start", 2, "margin-end", 2, "margin-top", 2, "margin-bottom", 2, NULL);
	gtk_frame_set_child (GTK_FRAME (frame), vbox);
	gtk_box_append (GTK_BOX (hbox), frame);
	dform->radio_runnable = (GtkWidget*) gtk_check_button_new_with_mnemonic (_("_Runnable"));
	dform->radio_pause = (GtkWidget*) gtk_check_button_new_with_mnemonic (_("P_ause"));
	gtk_check_button_set_group (GTK_CHECK_BUTTON (dform->radio_pause), GTK_CHECK_BUTTON (dform->radio_runnable));

	gtk_box_append (GTK_BOX (vbox), dform->radio_runnable);
	gtk_box_append (GTK_BOX (vbox), dform->radio_pause);

	// ----------------------------------------------------
	// frame for login
	frame = gtk_frame_new (_("Login"));
	grid  = (GtkGrid*) gtk_grid_new ();
	g_object_set (grid, "margin-start", 2, "margin-end", 2, "margin-top", 2, "margin-bottom", 2, NULL);
	gtk_frame_set_child (GTK_FRAME (frame), (GtkWidget*) grid);
	gtk_widget_set_hexpand (frame, TRUE);
	gtk_widget_set_vexpand (frame, TRUE);
	gtk_box_append (GTK_BOX (hbox), frame);
	// User - entry
	widget = gtk_entry_new ();
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	set_margin_all (widget, 1);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (grid, widget, 1, 0, 1, 1);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_entry_changed), dform);
	dform->username_entry = widget;
	// User - label
	widget = gtk_label_new (_("User:"));
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 0, 1, 1);
//	dform->username_label = widget;

	// Password - entry
	widget = gtk_entry_new ();
	gtk_entry_set_visibility (GTK_ENTRY (widget), FALSE);
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	set_margin_all (widget, 1);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (grid, widget, 1, 1, 1, 1);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_entry_changed), dform);
	dform->password_entry = widget;
	// Password - label
	widget = gtk_label_new (_("Password:"));
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 1, 1, 1);
//	dform->password_label = widget;

	// ----------------------------------------------------
	// proxy
//	ug_proxy_widget_init (&dform->proxy_dform);
	if (proxy) {
		widget = proxy->self;
		gtk_box_append (top_vbox, widget);
	}
}

static void ugtk_download_form_init_page2 (UgtkDownloadForm* dform)
{
	GtkWidget*  widget;
	GtkGrid*    grid;

	dform->page2 = gtk_grid_new ();
	grid = (GtkGrid*) dform->page2;
	g_object_set (grid, "margin-start", 2, "margin-end", 2, "margin-top", 2, "margin-bottom", 2, NULL);

	// label - cookie file
	widget = gtk_label_new (_("Cookie file:"));
	gtk_label_set_xalign ((GtkLabel*)widget, 0.0);
	gtk_label_set_yalign ((GtkLabel*)widget, 0.5);	// left, center
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 0, 1, 1);
	dform->cookie_label = widget;
	// entry - cookie file
	widget = gtk_entry_new ();
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	gtk_entry_set_icon_from_icon_name (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY, "text-x-generic-symbolic");
	gtk_entry_set_icon_tooltip_text (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY, _("Select Cookie File"));
	set_margin_all (widget, 1);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (grid, widget, 1, 0, 3, 1);
	g_signal_connect (widget, "icon-release",
			G_CALLBACK (on_select_cookie), dform);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_http_entry_changed), dform);
	dform->cookie_entry = widget;
	// label - post file
	widget = gtk_label_new (_("Post file:"));
	gtk_label_set_xalign ((GtkLabel*)widget, 0.0);
	gtk_label_set_yalign ((GtkLabel*)widget, 0.5);	// left, center
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 1, 1, 1);
	dform->post_label = widget;
	// entry - post file
	widget = gtk_entry_new ();
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	gtk_entry_set_icon_from_icon_name (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY, "text-x-generic-symbolic");
	gtk_entry_set_icon_tooltip_text (GTK_ENTRY (widget),
			GTK_ENTRY_ICON_SECONDARY, _("Select Post File"));
	set_margin_all (widget, 1);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (grid, widget, 1, 1, 3, 1);
	g_signal_connect (widget, "icon-release",
			G_CALLBACK (on_select_post), dform);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_http_entry_changed), dform);
	dform->post_entry = widget;

	// label - user agent
	widget = gtk_label_new (_("User Agent:"));
	gtk_label_set_xalign ((GtkLabel*)widget, 0.0);
	gtk_label_set_yalign ((GtkLabel*)widget, 0.5);	// left, center
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 2, 1, 1);
	dform->agent_label = widget;
	// entry - user agent
	widget = gtk_entry_new ();
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	set_margin_all (widget, 1);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (grid, widget, 1, 2, 3, 1);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_http_entry_changed), dform);
	dform->agent_entry = widget;

	// Retry limit - label
	widget = gtk_label_new_with_mnemonic (_("Retry _limit:"));
	gtk_label_set_mnemonic_widget (GTK_LABEL (widget), dform->spin_retry);
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 3, 2, 1);
	// Retry limit - spin button
	widget = gtk_spin_button_new_with_range (0.0, 99.0, 1.0);
	gtk_spin_button_set_activates_default (GTK_SPIN_BUTTON (widget), TRUE);
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 2, 3, 1, 1);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_spin_changed), dform);
	dform->spin_retry = widget;
	// counts - label
	widget = gtk_label_new (_("counts"));
	gtk_label_set_xalign ((GtkLabel*)widget, 0.0);
	gtk_label_set_yalign ((GtkLabel*)widget, 0.5);
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 3, 3, 1, 1);

	// Retry delay - label
	widget = gtk_label_new_with_mnemonic (_("Retry _delay:"));
	gtk_label_set_mnemonic_widget (GTK_LABEL (widget), dform->spin_delay);
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 4, 2, 1);
	// Retry delay - spin button
	widget = gtk_spin_button_new_with_range (0.0, 600.0, 1.0);
	gtk_spin_button_set_activates_default (GTK_SPIN_BUTTON (widget), TRUE);
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 2, 4, 1, 1);
	g_signal_connect (GTK_EDITABLE (widget), "changed",
			G_CALLBACK (on_spin_changed), dform);
	dform->spin_delay = widget;
	// seconds - label
	widget = gtk_label_new (_("seconds"));
	gtk_label_set_xalign ((GtkLabel*)widget, 0.0);
	gtk_label_set_yalign ((GtkLabel*)widget, 0.5);
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 3, 4, 1, 1);

	// label - Max upload speed
	widget = gtk_label_new (_("Max upload speed:"));
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 5, 2, 1);
	// spin - Max upload speed
	widget = gtk_spin_button_new_with_range (0, 99999999, 1);
	gtk_spin_button_set_activates_default (GTK_SPIN_BUTTON (widget), TRUE);
	set_margin_all (widget, 1);
	gtk_grid_attach (grid, widget, 2, 5, 1, 1);
	dform->spin_upload_speed = (GtkSpinButton*) widget;
	// label - "KiB/s"
	widget = gtk_label_new (_("KiB/s"));
	gtk_label_set_xalign ((GtkLabel*)widget, 0.0);
	gtk_label_set_yalign ((GtkLabel*)widget, 0.5);	// left, center
	set_margin_all (widget, 2);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (grid, widget, 3, 5, 1, 1);

	// label - Max download speed
	widget = gtk_label_new (_("Max download speed:"));
	g_object_set (widget, "margin-start", 2, "margin-end", 2, NULL);
	g_object_set (widget, "margin-top", 1, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 6, 2, 1);
	// spin - Max download speed
	widget = gtk_spin_button_new_with_range (0, 99999999, 1);
	gtk_spin_button_set_activates_default (GTK_SPIN_BUTTON (widget), TRUE);
	set_margin_all (widget, 1);
	gtk_grid_attach (grid, widget, 2, 6, 1, 1);
	dform->spin_download_speed = (GtkSpinButton*) widget;
	// label - "KiB/s"
	widget = gtk_label_new (_("KiB/s"));
	gtk_label_set_xalign ((GtkLabel*)widget, 0.0);
	gtk_label_set_yalign ((GtkLabel*)widget, 0.5);	// left, center
	set_margin_all (widget, 2);
	g_object_set (widget, "hexpand", TRUE, NULL);
	gtk_grid_attach (grid, widget, 3, 6, 1, 1);

	// Retrieve timestamp
	widget = gtk_check_button_new_with_label (_("Retrieve timestamp"));
	g_object_set (widget, "margin-top", 3, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 7, 3, 1);
	dform->timestamp = (GtkCheckButton*) widget;

	// Skip certificate check
	widget = gtk_check_button_new_with_label (_("Do not check the server certificate"));
	g_object_set (widget, "margin-top", 3, "margin-bottom", 1, NULL);
	gtk_grid_attach (grid, widget, 0, 8, 4, 1);
	g_signal_connect (widget, "toggled",
			G_CALLBACK (on_insecure_toggled), dform);
	dform->insecure = (GtkCheckButton*) widget;
	// warning
	widget = gtk_label_new (_("Warning: other people may be able to read or change "
			"the downloaded file and see your password. "
			"Use this only for servers you trust."));
	gtk_label_set_wrap (GTK_LABEL (widget), TRUE);
	gtk_label_set_max_width_chars (GTK_LABEL (widget), 40);
	gtk_label_set_xalign (GTK_LABEL (widget), 0.0);
	dform->insecure_warning = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_append (GTK_BOX (dform->insecure_warning),
			gtk_image_new_from_icon_name ("dialog-warning-symbolic"));
	gtk_box_append (GTK_BOX (dform->insecure_warning), widget);
	set_margin_all (dform->insecure_warning, 4);
	gtk_widget_set_visible (dform->insecure_warning, FALSE);
	gtk_grid_attach (grid, dform->insecure_warning, 0, 9, 4, 1);
}

void  ugtk_download_form_get (UgtkDownloadForm* dform, UgInfo* node_info)
{
	UgUri         uuri;
	const gchar*  text;
	gint          number;
	union {
		UgetRelation* relation;
		UgetCommon*   common;
		UgetHttp*     http;
	} temp;

	// ------------------------------------------
	// UgetCommon
	temp.common = ug_info_realloc(node_info, UgetCommonInfo);
	// folder
	text = gtk_editable_get_text (GTK_EDITABLE (dform->folder_entry));
	ug_free (temp.common->folder);
	temp.common->folder = (*text) ? ug_strdup (text) : NULL;
	ug_str_remove_crlf (temp.common->folder, temp.common->folder);
	// user
	text = gtk_editable_get_text (GTK_EDITABLE (dform->username_entry));
	ug_free (temp.common->user);
	temp.common->user = (*text) ? ug_strdup (text) : NULL;
	ug_str_remove_crlf (temp.common->user, temp.common->user);
	// password
	text = gtk_editable_get_text (GTK_EDITABLE (dform->password_entry));
	ug_free (temp.common->password);
	temp.common->password = (*text) ? ug_strdup (text) : NULL;
	ug_str_remove_crlf (temp.common->password, temp.common->password);
	// retry_limit
	number = gtk_spin_button_get_value_as_int ((GtkSpinButton*) dform->spin_retry);
	temp.common->retry_limit = number;
	// retry_delay
	number = gtk_spin_button_get_value_as_int ((GtkSpinButton*) dform->spin_delay);
	temp.common->retry_delay = number;

	// max_upload_speed
	number = gtk_spin_button_get_value_as_int ((GtkSpinButton*) dform->spin_upload_speed) * 1024;
	temp.common->max_upload_speed = number;
	// max_download_speed
	number = gtk_spin_button_get_value_as_int ((GtkSpinButton*) dform->spin_download_speed) * 1024;
	temp.common->max_download_speed = number;

	// max_connections
	number = gtk_spin_button_get_value_as_int ((GtkSpinButton*) dform->spin_connections);
	temp.common->max_connections = number;
	// timestamp
	temp.common->timestamp = gtk_check_button_get_active (GTK_CHECK_BUTTON (dform->timestamp));
	// certificate
	temp.common->insecure = gtk_check_button_get_active (dform->insecure);

	// format id (stashed by the format picker for split streams)
	{
		const char* fid = g_object_get_data (G_OBJECT (dform->uri_entry),
				"uget-format-id");
		ug_free (temp.common->format_id);
		temp.common->format_id = (fid && fid[0]) ? ug_strdup (fid) : NULL;
	}

	// URI
	if (gtk_widget_is_sensitive (dform->uri_entry) == TRUE) {
		text = gtk_editable_get_text (GTK_EDITABLE (dform->uri_entry));
		ug_free (temp.common->uri);
		temp.common->uri = (*text) ? ug_strdup (text) : NULL;
		ug_str_remove_crlf (temp.common->uri, temp.common->uri);
		if (temp.common->uri) {
			ug_uri_init (&uuri, temp.common->uri);
			// set user
			number = ug_uri_user (&uuri, &text);
			if (number > 0) {
				ug_free (temp.common->user);
				temp.common->user = ug_strndup (text, number);
			}
			// set password
			number = ug_uri_password (&uuri, &text);
			if (number > 0) {
				ug_free (temp.common->password);
				temp.common->password = ug_strndup (text, number);
			}
			// Remove user & password from URL
			if (uuri.authority != uuri.host) {
				memmove ((char*)uuri.uri + uuri.authority, (char*)uuri.uri + uuri.host,
						strlen (uuri.uri + uuri.host) + 1);
			}
		}
	}
	// mirrors
	if (gtk_widget_is_sensitive (dform->mirrors_entry) == TRUE) {
		text = gtk_editable_get_text (GTK_EDITABLE (dform->mirrors_entry));
		ug_free (temp.common->mirrors);
		temp.common->mirrors = (*text) ? ug_strdup (text) : NULL;
		ug_str_remove_crlf (temp.common->mirrors, temp.common->mirrors);
	}
	// file
	if (gtk_widget_is_sensitive (dform->file_entry) == TRUE) {
		text = gtk_editable_get_text (GTK_EDITABLE (dform->file_entry));
		ug_free (temp.common->file);
		temp.common->file = (*text) ? ug_strdup (text) : NULL;
		ug_str_remove_crlf (temp.common->file, temp.common->file);
	}

	// ------------------------------------------
	// UgetHttp
	temp.http = ug_info_realloc(node_info, UgetHttpInfo);
	// referrer
	text = gtk_editable_get_text (GTK_EDITABLE (dform->referrer_entry));
	ug_free (temp.http->referrer);
	temp.http->referrer = (*text) ? ug_strdup (text) : NULL;
	ug_str_remove_crlf (temp.http->referrer, temp.http->referrer);
	// cookie_file
	text = gtk_editable_get_text (GTK_EDITABLE (dform->cookie_entry));
	ug_free (temp.http->cookie_file);
	temp.http->cookie_file = (*text) ? ug_strdup (text) : NULL;
	ug_str_remove_crlf (temp.http->cookie_file, temp.http->cookie_file);
	// post_file
	text = gtk_editable_get_text (GTK_EDITABLE (dform->post_entry));
	ug_free (temp.http->post_file);
	temp.http->post_file = (*text) ? ug_strdup (text) : NULL;
	ug_str_remove_crlf (temp.http->post_file, temp.http->post_file);
	// user_agent
	text = gtk_editable_get_text (GTK_EDITABLE (dform->agent_entry));
	ug_free (temp.http->user_agent);
	temp.http->user_agent = (*text) ? ug_strdup (text) : NULL;
	ug_str_remove_crlf (temp.http->user_agent, temp.http->user_agent);

	// ------------------------------------------
	// UgetRelation
	if (gtk_widget_get_sensitive (dform->radio_pause)) {
		temp.relation = ug_info_realloc(node_info, UgetRelationInfo);
		if (gtk_check_button_get_active (GTK_CHECK_BUTTON (dform->radio_pause)))
			temp.relation->group |= UGET_GROUP_PAUSED;
		else
			temp.relation->group &= ~UGET_GROUP_PAUSED;
	}
}

void  ugtk_download_form_set (UgtkDownloadForm* dform, UgInfo* node_info, gboolean keep_changed)
{
	UgetRelation* relation;
	UgetCommon*   common;
	UgetHttp*     http;

	common = ug_info_realloc(node_info, UgetCommonInfo);
	http   = ug_info_get(node_info, UgetHttpInfo);

	// Restore format id stash (so edit dialogs don't lose the yt-dlp routing).
	// Keep the picked format if this only applies settings of category.
	if (keep_changed == FALSE) {
		g_object_set_data_full (G_OBJECT (dform->uri_entry),
				"uget-format-id",
				(common->format_id && common->format_id[0])
					? g_strdup (common->format_id) : NULL,
				g_free);
	}

	// disable changed flags
	dform->changed.enable = FALSE;
	// ------------------------------------------
	// UgetCommon
	// set changed flags
	if (keep_changed == FALSE && common) {
		dform->changed.uri      = common->keeping.uri;
		dform->changed.mirrors  = common->keeping.mirrors;
		dform->changed.file     = common->keeping.file;
		dform->changed.folder   = common->keeping.folder;
		dform->changed.user     = common->keeping.user;
		dform->changed.password = common->keeping.password;
		dform->changed.retry    = common->keeping.retry_limit;
		dform->changed.delay    = common->keeping.retry_delay;
		dform->changed.max_upload_speed   = common->keeping.max_upload_speed;
		dform->changed.max_download_speed = common->keeping.max_download_speed;
		dform->changed.timestamp = common->keeping.timestamp;
		dform->changed.insecure = common->keeping.insecure;
	}
	// set data
	if (keep_changed==FALSE || dform->changed.uri==FALSE) {
		if (gtk_widget_is_sensitive (dform->uri_entry)) {
			gtk_editable_set_text (GTK_EDITABLE (dform->uri_entry),
					(common && common->uri)  ? common->uri : "");
		}
	}
	if (keep_changed==FALSE || dform->changed.mirrors==FALSE) {
		if (gtk_widget_is_sensitive (dform->mirrors_entry)) {
			gtk_editable_set_text (GTK_EDITABLE (dform->mirrors_entry),
					(common && common->mirrors)  ? common->mirrors : "");
		}
	}
	if (keep_changed==FALSE || dform->changed.file==FALSE) {
		if (gtk_widget_is_sensitive (dform->file_entry)) {
			gtk_editable_set_text (GTK_EDITABLE (dform->file_entry),
					(common && common->file) ? common->file : "");
			// set changed flags
			if (common && common->file)
				dform->changed.file = TRUE;
		}
	}
	if (keep_changed==FALSE || dform->changed.folder==FALSE) {
		g_signal_handlers_block_by_func (GTK_EDITABLE (dform->folder_entry),
				on_entry_changed, dform);
		gtk_editable_set_text (GTK_EDITABLE (dform->folder_entry),
				(common && common->folder) ? common->folder : "");
		g_signal_handlers_unblock_by_func (GTK_EDITABLE (dform->folder_entry),
				on_entry_changed, dform);
	}
	if (keep_changed==FALSE || dform->changed.user==FALSE) {
		gtk_editable_set_text (GTK_EDITABLE (dform->username_entry),
				(common && common->user) ? common->user : "");
	}
	if (keep_changed==FALSE || dform->changed.password==FALSE) {
		gtk_editable_set_text (GTK_EDITABLE (dform->password_entry),
				(common && common->password) ? common->password : "");
	}
	if (keep_changed==FALSE || dform->changed.retry==FALSE) {
		gtk_spin_button_set_value ((GtkSpinButton*) dform->spin_retry,
				(common) ? common->retry_limit : 99);
	}
	if (keep_changed==FALSE || dform->changed.delay==FALSE) {
		gtk_spin_button_set_value ((GtkSpinButton*) dform->spin_delay,
				(common) ? common->retry_delay : 6);
	}

	if (keep_changed==FALSE || dform->changed.max_upload_speed==FALSE) {
		gtk_spin_button_set_value ((GtkSpinButton*) dform->spin_upload_speed,
				(gdouble) (common->max_upload_speed / 1024));
	}
	if (keep_changed==FALSE || dform->changed.max_download_speed==FALSE) {
		gtk_spin_button_set_value ((GtkSpinButton*) dform->spin_download_speed,
				(gdouble) (common->max_download_speed / 1024));
	}

	if (keep_changed==FALSE || dform->changed.connections==FALSE) {
		gtk_spin_button_set_value ((GtkSpinButton*) dform->spin_connections,
			common->max_connections);
	}
	if (keep_changed==FALSE || dform->changed.timestamp==FALSE)
		gtk_check_button_set_active (GTK_CHECK_BUTTON (dform->timestamp), common->timestamp);
	if (keep_changed==FALSE || dform->changed.insecure==FALSE)
		gtk_check_button_set_active (dform->insecure, common->insecure);

	// ------------------------------------------
	// UgetHttp
	// set data
	if (keep_changed==FALSE || dform->changed.referrer==FALSE) {
		gtk_editable_set_text (GTK_EDITABLE (dform->referrer_entry),
				(http && http->referrer) ? http->referrer : "");
	}
	if (keep_changed==FALSE || dform->changed.cookie==FALSE) {
		gtk_editable_set_text (GTK_EDITABLE (dform->cookie_entry),
				(http && http->cookie_file) ? http->cookie_file : "");
	}
	if (keep_changed==FALSE || dform->changed.post==FALSE) {
		gtk_editable_set_text (GTK_EDITABLE (dform->post_entry),
				(http && http->post_file) ? http->post_file : "");
	}
	if (keep_changed==FALSE || dform->changed.agent==FALSE) {
		gtk_editable_set_text (GTK_EDITABLE (dform->agent_entry),
				(http && http->user_agent) ? http->user_agent : "");
	}
	// set changed flags
	if (keep_changed==FALSE && http) {
		dform->changed.referrer = http->keeping.referrer;
		dform->changed.cookie   = http->keeping.cookie_file;
		dform->changed.post     = http->keeping.post_file;
		dform->changed.agent    = http->keeping.user_agent;
	}

	// ------------------------------------------
	// UgetRelation
	if (gtk_widget_get_sensitive (dform->radio_pause)) {
		relation = ug_info_realloc(node_info, UgetRelationInfo);
		if (relation->group & UGET_GROUP_PAUSED)
			gtk_check_button_set_active (GTK_CHECK_BUTTON (dform->radio_pause), TRUE);
		else
			gtk_check_button_set_active (GTK_CHECK_BUTTON (dform->radio_runnable), TRUE);
	}

	// enable changed flags
	dform->changed.enable = TRUE;
	// complete entry
	ugtk_download_form_complete_entry (dform);
}

void  ugtk_download_form_set_multiple (UgtkDownloadForm* dform, gboolean multiple_mode)
{
//	dform->multiple = multiple_mode;

	if (multiple_mode) {
		gtk_widget_set_visible(dform->uri_label, FALSE);
		gtk_widget_set_visible(dform->uri_entry, FALSE);
		gtk_widget_set_visible(dform->mirrors_label, FALSE);
		gtk_widget_set_visible(dform->mirrors_entry, FALSE);
		gtk_widget_set_visible(dform->file_label, FALSE);
		gtk_widget_set_visible(dform->file_entry, FALSE);
	}
	else {
		gtk_widget_set_visible(dform->uri_label, TRUE);
		gtk_widget_set_visible(dform->uri_entry, TRUE);
		gtk_widget_set_visible(dform->mirrors_label, TRUE);
		gtk_widget_set_visible(dform->mirrors_entry, TRUE);
		gtk_widget_set_visible(dform->file_label, TRUE);
		gtk_widget_set_visible(dform->file_entry, TRUE);
	}

	multiple_mode = !multiple_mode;
	gtk_widget_set_sensitive (dform->uri_label,  multiple_mode);
	gtk_widget_set_sensitive (dform->uri_entry,  multiple_mode);
	gtk_widget_set_sensitive (dform->mirrors_label, multiple_mode);
	gtk_widget_set_sensitive (dform->mirrors_entry, multiple_mode);
	gtk_widget_set_sensitive (dform->file_label, multiple_mode);
	gtk_widget_set_sensitive (dform->file_entry, multiple_mode);
}

void  ugtk_download_form_set_folders (UgtkDownloadForm* dform, UgtkSetting* setting)
{
	UgLink*  link;

	dform->changed.enable = FALSE;
	g_signal_handlers_block_by_func (GTK_EDITABLE (dform->folder_entry),
			on_entry_changed, dform);
	// set default folder (first entry in history)
	link = setting->folder_history.head;
	if (link)
		gtk_editable_set_text (GTK_EDITABLE (dform->folder_entry), link->data);
	g_signal_handlers_unblock_by_func (GTK_EDITABLE (dform->folder_entry),
			on_entry_changed, dform);
	dform->changed.enable = TRUE;
}

void  ugtk_download_form_get_folders (UgtkDownloadForm* dform, UgtkSetting* setting)
{
	const gchar* current;

	current = gtk_editable_get_text (GTK_EDITABLE (dform->folder_entry));
	ugtk_setting_add_folder (setting, current);
}

void  ugtk_download_form_complete_entry (UgtkDownloadForm* dform)
{
	const gchar*  text;
//	gchar*    temp;
	UgUri     upart;
	gboolean  completed = FALSE;

	// URL
	// URL
	text = gtk_editable_get_text (GTK_EDITABLE (dform->uri_entry));
	ug_uri_init (&upart, text);
	if (upart.host != -1) {
		// disable changed flags
		dform->changed.enable = FALSE;
#if 0
		// complete file entry
		text = gtk_editable_get_text (GTK_EDITABLE (dform->file_entry));
		if (text[0] == 0 || dform->changed.file == FALSE) {
			temp = ug_uri_get_file (&upart);
			gtk_editable_set_text (GTK_EDITABLE (dform->file_entry),
					(temp) ? temp : "index.htm");
			g_free (temp);
		}
		// complete user entry
		text = gtk_entry_get_text ((GtkEntry*) dform->username_entry);
		if (text[0] == 0 || dform->changed.user == FALSE) {
			temp = ug_uri_get_user (&upart);
			gtk_entry_set_text ((GtkEntry*) dform->username_entry,
					(temp) ? temp : "");
			g_free (temp);
		}
		// complete password entry
		text = gtk_entry_get_text ((GtkEntry*) dform->password_entry);
		if (text[0] == 0 || dform->changed.password == FALSE) {
			temp = ug_uri_get_password (&upart);
			gtk_entry_set_text ((GtkEntry*) dform->password_entry,
					(temp) ? temp : "");
			g_free (temp);
		}
#endif
		// enable changed flags
		dform->changed.enable = TRUE;
		// status
		completed = TRUE;
	}
#if 1    // check existing for file name
	else if (ug_uri_part_file (&upart, &text) > 0) {
		completed = TRUE;
	}
#else    // file extension
	else if (ug_uri_part_file_ext (&upart, &text) > 0) {
		// torrent or metalink file path
		if (*text == 'm' || *text == 'M' || *text == 't' || *text == 'T')
			completed = TRUE;
	}
#endif
	else if (upart.path > 0 && upart.uri[upart.path] != 0)
		completed = TRUE;
	else if (gtk_widget_is_sensitive (dform->uri_entry) == FALSE)
		completed = TRUE;

	dform->completed = completed;
}

// ----------------------------------------------------------------------------
// signal handler
static void on_spin_changed (GtkEditable* editable, UgtkDownloadForm* dform)
{
	if (dform->changed.enable) {
		if (editable == GTK_EDITABLE (dform->spin_retry))
			dform->changed.retry = TRUE;
		else if (editable == GTK_EDITABLE (dform->spin_delay))
			dform->changed.delay = TRUE;
	}
}

static void on_entry_changed (GtkEditable* editable, UgtkDownloadForm* dform)
{
	if (dform->changed.enable) {
		if (editable == GTK_EDITABLE (dform->file_entry))
			dform->changed.file = TRUE;
		else if (editable == GTK_EDITABLE (dform->folder_entry))
			dform->changed.folder = TRUE;
		else if (editable == GTK_EDITABLE (dform->username_entry))
			dform->changed.user = TRUE;
		else if (editable == GTK_EDITABLE (dform->password_entry))
			dform->changed.password = TRUE;
	}
}

static void on_uri_entry_changed (GtkEditable* editable, UgtkDownloadForm* dform)
{
	if (dform->changed.enable) {
		dform->changed.uri = TRUE;
		ugtk_download_form_complete_entry (dform);
	}

	// Enable the resolve icon iff the URL looks like something the
	// external extractor can handle. Only the URI entry has the icon.
	if (editable == GTK_EDITABLE (dform->uri_entry) &&
	    uget_resolver_available () &&
	    (dform->app == NULL || dform->app->setting.resolver.enable))
	{
		const char* text = gtk_editable_get_text (editable);
		gboolean    resolvable = uget_resolver_should_handle (text);
		gtk_entry_set_icon_sensitive (GTK_ENTRY (dform->uri_entry),
				GTK_ENTRY_ICON_SECONDARY, resolvable);
	}
}

// ----------------------------------------------------------------------------
// External URL resolver integration
//
// When the user clicks the "find" icon inside the URI entry, we run the
// configured extractor (yt-dlp by default) on the URL, then either auto-pick
// the best matching format (if the user has auto-pick enabled) or present
// the returned formats in the picker dialog. The picked format URL
// replaces the URI entry contents.

static void dform_restore_resolve_icon (UgtkDownloadForm* dform)
{
	const char*  fid;
	const char*  icon;
	const char*  tip;

	gtk_entry_set_icon_sensitive (GTK_ENTRY (dform->uri_entry),
			GTK_ENTRY_ICON_SECONDARY, TRUE);

	// Show a different icon when a non-combined format has been stashed
	// so the user can see that auto-pick applied a format selector.
	fid = g_object_get_data (G_OBJECT (dform->uri_entry), "uget-format-id");
	if (fid && fid[0]) {
		icon = "object-select-symbolic";
		tip  = _("Media format selected. Click to choose a different one.");
	}
	else {
		icon = "edit-find-symbolic";
		tip  = _("Fetch media stream formats from this URL");
	}
	gtk_entry_set_icon_from_icon_name (GTK_ENTRY (dform->uri_entry),
			GTK_ENTRY_ICON_SECONDARY, icon);
	gtk_entry_set_icon_tooltip_text (GTK_ENTRY (dform->uri_entry),
			GTK_ENTRY_ICON_SECONDARY, tip);
}

// Sanitize a string for use as a filename: replace path separators and
// other characters that commonly cause trouble with underscores.
static char* sanitize_title (const char* title)
{
	char* out;
	char* p;
	if (title == NULL)
		return NULL;
	out = g_strdup (title);
	for (p = out; *p; p++) {
		if (*p == '/' || *p == '\\' || *p == ':' || *p == '*' ||
		    *p == '?' || *p == '"' || *p == '<' || *p == '>' || *p == '|')
			*p = '_';
	}
	return out;
}

// Apply a picked format to the download form.
//
// For combined streams (has both video and audio) we replace the URL entry
// with the direct media URL — the HTTP downloader will grab it in one
// request, which gives us progress and multi-connection support.
//
// For split streams (video-only, audio-only, or any stream that would
// require muxing) we keep the original page URL and stash the format id
// on the dform for later use; the task layer will route this download to
// the external-resolver plugin which does the multi-stream download + mux.
//
// `title` is the resolver result's page title, used to seed the filename
// so the download list shows something meaningful before yt-dlp finishes.
static void dform_apply_format (UgtkDownloadForm* dform,
                                UgetFormat* picked, const char* title)
{
	gboolean combined;

	if (picked == NULL)
		return;

	combined =
		(picked->vcodec && strcmp (picked->vcodec, "none") != 0) &&
		(picked->acodec && strcmp (picked->acodec, "none") != 0);

	// Seed the filename from the title (if any) + expected extension.
	// The plugin will replace this with the real filename once yt-dlp
	// has finished writing the file.
	if (title && title[0]) {
		char* safe = sanitize_title (title);
		char* name;
		if (picked->ext && picked->ext[0])
			name = g_strdup_printf ("%s.%s", safe,
					combined ? picked->ext : "mp4");
		else
			name = g_strdup (safe);
		g_free (safe);

		dform->changed.enable = FALSE;
		gtk_editable_set_text (GTK_EDITABLE (dform->file_entry), name);
		dform->changed.enable = TRUE;
		dform->changed.file = TRUE;
		g_free (name);
	}

	if (combined && picked->url && picked->url[0]) {
		// Combined stream → direct URL + curl plugin handles it.
		dform->changed.enable = FALSE;
		gtk_editable_set_text (GTK_EDITABLE (dform->uri_entry), picked->url);
		dform->changed.enable = TRUE;
		dform->changed.uri = TRUE;
		ugtk_download_form_complete_entry (dform);
		// Clear any stale format id from a previous resolve.
		g_object_set_data_full (G_OBJECT (dform->uri_entry),
				"uget-format-id", NULL, NULL);
	}
	else if (picked->format_id && picked->format_id[0]) {
		// Split stream → keep page URL, stash format selector on the entry.
		// For video-only picks we ask the extractor to also fetch the best
		// audio track and mux it. For audio-only picks we just take the
		// audio as-is.
		gboolean has_v = (picked->vcodec && strcmp (picked->vcodec, "none") != 0);
		gboolean has_a = (picked->acodec && strcmp (picked->acodec, "none") != 0);
		const char* pref_ext = NULL;
		if (dform->app)
			pref_ext = dform->app->setting.resolver.preferred_ext;
		// No explicit container preference ("Best") → honor the container of
		// the stream the user actually picked. Otherwise a video-only mp4 pick
		// gets muxed with the best (often opus/webm) audio and yt-dlp falls
		// back to mkv — surprising the user who picked an mp4 row.
		if ((pref_ext == NULL || pref_ext[0] == 0) &&
		    picked->ext && picked->ext[0])
			pref_ext = picked->ext;
		char* selector;
		if (has_v && !has_a) {
			// Video + best audio. When the user has a preferred container,
			// constrain the audio track to a codec that can be muxed into
			// that container without falling back to mkv:
			//   mp4  → m4a audio (avc1+mp4a → clean mp4)
			//   webm → webm audio (vp9+opus → clean webm)
			//   mkv  → no constraint (mkv holds anything)
			// We use a cascade so yt-dlp falls back gracefully if the
			// preferred audio codec isn't available.
			const char* audio_ext = NULL;
			if (pref_ext && pref_ext[0]) {
				if (strcmp (pref_ext, "mp4") == 0)
					audio_ext = "m4a";
				else if (strcmp (pref_ext, "webm") == 0)
					audio_ext = "webm";
				// mkv / anything else: leave audio_ext NULL (no constraint)
			}
			if (audio_ext) {
				selector = g_strdup_printf (
						"%s+bestaudio[ext=%s]/%s+bestaudio/best[ext=%s]/best",
						picked->format_id, audio_ext,
						picked->format_id, pref_ext);
			}
			else {
				selector = g_strdup_printf ("%s+bestaudio/best", picked->format_id);
			}
		}
		else if (!has_v && has_a)
			selector = g_strdup (picked->format_id);
		else
			selector = g_strdup (picked->format_id);
		g_object_set_data_full (G_OBJECT (dform->uri_entry),
				"uget-format-id", selector, g_free);
		dform->changed.uri = TRUE;
		ugtk_download_form_complete_entry (dform);
	}
}

// Pick the best format matching user preferences. The picker understands
// three kinds:
//   - combined: has both video and audio (single direct URL → curl plugin)
//   - video-only: has only video (needs muxing → resolver plugin)
//   - audio-only: has only audio (needs muxing → resolver plugin)
//
// We prefer the highest-quality video format (combined or video-only) that
// satisfies the user's height cap. If it is video-only, the resolver plugin
// will also fetch a matching audio track and mux.
//
// If no video stream is available, fall back to the best audio-only.
// Returns NULL if nothing usable exists.
static UgetFormat* pick_best_combined (UgetResolverResult* result,
                                       int max_height,
                                       const char* preferred_ext)
{
	UgetFormat* best_video = NULL;        // best matching video stream
	UgetFormat* fallback_video = NULL;    // any video under cap
	UgetFormat* any_video = NULL;         // ignores cap entirely
	UgetFormat* best_audio = NULL;        // best audio-only
	UgetFormat* f;

	for (f = (UgetFormat*) result->formats.head; f; f = f->next) {
		gboolean has_v = (f->vcodec && strcmp (f->vcodec, "none") != 0);
		gboolean has_a = (f->acodec && strcmp (f->acodec, "none") != 0);

		if (has_v) {
			if (any_video == NULL || f->height > any_video->height)
				any_video = f;

			if (max_height > 0 && f->height > max_height)
				continue;

			if (fallback_video == NULL || f->height > fallback_video->height)
				fallback_video = f;

			// Match preferred container.
			if (preferred_ext && preferred_ext[0] && f->ext &&
			    strcmp (f->ext, preferred_ext) != 0)
				continue;

			if (best_video == NULL || f->height > best_video->height)
				best_video = f;
		}
		else if (has_a) {
			if (best_audio == NULL || f->tbr > best_audio->tbr)
				best_audio = f;
		}
	}

	if (best_video) return best_video;
	if (fallback_video) return fallback_video;
	if (any_video) return any_video;
	return best_audio;
}

static void on_format_picked (UgetFormat* picked, void* user_data)
{
	UgtkDownloadForm* dform = user_data;
	UgetResolverResult* result;

	dform->picker = NULL;
	result = g_object_get_data (G_OBJECT (dform->uri_entry), "uget-resolver-result");

	dform_apply_format (dform, picked, result ? result->title : NULL);

	g_object_set_data (G_OBJECT (dform->uri_entry), "uget-resolver-result", NULL);
	uget_resolver_result_free (result);
	dform_restore_resolve_icon (dform);
}

static void on_resolve_finished (UgetResolverResult* result, void* user_data)
{
	UgtkDownloadForm* dform = user_data;
	GtkWindow*        parent;
	UgtkSetting*      setting = NULL;
	gboolean          auto_pick_allowed;

	parent = dform->parent;
	if (dform->app)
		setting = &dform->app->setting;

	if (result->error) {
		GtkAlertDialog* alert = gtk_alert_dialog_new ("%s",
				_("Could not fetch media formats"));
		gtk_alert_dialog_set_detail (alert, result->error);
		gtk_alert_dialog_show (alert, parent);
		g_object_unref (alert);

		uget_resolver_result_free (result);
		dform_restore_resolve_icon (dform);
		return;
	}

	// Auto-pick only runs on automatic invocations (clipboard / argv),
	// not when the user manually clicked the resolve icon. A manual click
	// always shows the picker so the user can override.
	auto_pick_allowed = (setting && setting->resolver.auto_pick)
			&& dform->resolve_auto;

	if (auto_pick_allowed) {
		UgetFormat* picked = pick_best_combined (result,
				setting->resolver.max_height,
				setting->resolver.preferred_ext);
		if (picked) {
			dform_apply_format (dform, picked, result->title);
			uget_resolver_result_free (result);
			dform_restore_resolve_icon (dform);
			return;
		}
		// Fall through to picker if auto-pick found nothing suitable.
	}

	// Stash result on the entry so the picker callback can free it.
	g_object_set_data (G_OBJECT (dform->uri_entry), "uget-resolver-result", result);
	dform->picker = ugtk_format_picker_show (parent, result, on_format_picked, dform);
}

// Internal: actually kicks off the resolver. auto_mode is TRUE when called
// from the automatic path (clipboard / argv), FALSE when the user manually
// pressed the resolve icon. Auto-pick logic only runs when auto_mode is TRUE.
static void dform_kick_resolver (UgtkDownloadForm* dform, gboolean auto_mode)
{
	const char*  url;

	if (dform == NULL || dform->uri_entry == NULL)
		return;
	if (!uget_resolver_available ())
		return;
	if (dform->app && dform->app->setting.resolver.enable == FALSE)
		return;

	url = gtk_editable_get_text (GTK_EDITABLE (dform->uri_entry));
	if (url == NULL || url[0] == 0)
		return;
	if (!uget_resolver_should_handle (url))
		return;

	dform->resolve_auto = auto_mode;

	// Clear any previous format stash — new resolution, fresh slate.
	g_object_set_data_full (G_OBJECT (dform->uri_entry),
			"uget-format-id", NULL, NULL);

	// Visual feedback: disable icon and swap to a "busy" indicator.
	gtk_entry_set_icon_sensitive (GTK_ENTRY (dform->uri_entry),
			GTK_ENTRY_ICON_SECONDARY, FALSE);
	gtk_entry_set_icon_from_icon_name (GTK_ENTRY (dform->uri_entry),
			GTK_ENTRY_ICON_SECONDARY, "content-loading-symbolic");

	uget_resolver_resolve_async (url,
			gtk_check_button_get_active (dform->insecure),
			dform->cancellable, on_resolve_finished, dform);
}

void ugtk_download_form_trigger_resolve (UgtkDownloadForm* dform)
{
	dform_kick_resolver (dform, TRUE);
}

static void on_uri_resolve_pressed (GtkEntry* entry, GtkEntryIconPosition icon_pos, UgtkDownloadForm* dform)
{
	if (icon_pos != GTK_ENTRY_ICON_SECONDARY)
		return;
	dform_kick_resolver (dform, FALSE);
}

static void on_insecure_toggled (GtkCheckButton* button, UgtkDownloadForm* dform)
{
	gtk_widget_set_visible (dform->insecure_warning,
			gtk_check_button_get_active (button));
	if (dform->changed.enable)
		dform->changed.insecure = TRUE;
}

static void on_http_entry_changed (GtkEditable* editable, UgtkDownloadForm* dform)
{
	if (dform->changed.enable) {
		if (editable == GTK_EDITABLE (dform->referrer_entry))
			dform->changed.referrer = TRUE;
		else if (editable == GTK_EDITABLE (dform->cookie_entry))
			dform->changed.cookie = TRUE;
		else if (editable == GTK_EDITABLE (dform->post_entry))
			dform->changed.post = TRUE;
		else if (editable == GTK_EDITABLE (dform->agent_entry))
			dform->changed.agent = TRUE;
	}
}

// dform is freed if the file dialog was cancelled by ugtk_download_form_final()
static gboolean file_dialog_is_cancelled (GError* error)
{
	return g_error_matches (error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_CANCELLED) ||
	       g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED);
}

static void on_select_folder_done (GObject* source, GAsyncResult* result, gpointer user_data)
{
	UgtkDownloadForm* dform = (UgtkDownloadForm*) user_data;
	GError* error = NULL;
	GFile* gfile = gtk_file_dialog_select_folder_finish (GTK_FILE_DIALOG (source), result, &error);
	gboolean cancelled = file_dialog_is_cancelled (error);

	g_clear_error (&error);
	if (cancelled)
		return;

	if (gfile) {
		gchar* path = g_file_get_path (gfile);
		gtk_editable_set_text (GTK_EDITABLE (dform->folder_entry), path);
		g_free (path);
		g_object_unref (gfile);
	}
	if (dform->parent)
		gtk_widget_set_sensitive ((GtkWidget*) dform->parent, TRUE);
}

static void on_select_folder (GtkEntry* entry, GtkEntryIconPosition icon_pos, GdkEvent* event, UgtkDownloadForm* dform)
{
	GtkFileDialog*  dialog;
	const gchar*    path;
	gchar*          title;

	if (dform->parent)
		gtk_widget_set_sensitive ((GtkWidget*) dform->parent, FALSE);

	title = g_strconcat (UGTK_APP_NAME " - ", _("Select Folder"), NULL);
	dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (dialog, title);
	g_free (title);

	path = gtk_editable_get_text (GTK_EDITABLE (dform->folder_entry));
	if (path && *path) {
		GFile *gfile = g_file_new_for_path (path);
		gtk_file_dialog_set_initial_folder (dialog, gfile);
		g_object_unref (gfile);
	}

	gtk_file_dialog_select_folder (dialog, dform->parent, dform->cancellable,
			on_select_folder_done, dform);
	g_object_unref (dialog);
}

static void on_select_cookie_done (GObject* source, GAsyncResult* result, gpointer user_data)
{
	UgtkDownloadForm* dform = (UgtkDownloadForm*) user_data;
	GError* error = NULL;
	GFile* gfile = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source), result, &error);
	gboolean cancelled = file_dialog_is_cancelled (error);

	g_clear_error (&error);
	if (cancelled)
		return;

	if (gfile) {
		gchar* path = g_file_get_path (gfile);
		gtk_editable_set_text (GTK_EDITABLE (dform->cookie_entry), path);
		g_free (path);
		g_object_unref (gfile);
	}
	if (dform->parent)
		gtk_widget_set_sensitive ((GtkWidget*) dform->parent, TRUE);
}

static void on_select_cookie (GtkEntry* entry, GtkEntryIconPosition icon_pos, GdkEvent* event, UgtkDownloadForm* dform)
{
	GtkFileDialog*  dialog;
	const gchar*    path;
	gchar*          title;

	if (dform->parent)
		gtk_widget_set_sensitive ((GtkWidget*) dform->parent, FALSE);

	title = g_strconcat (UGTK_APP_NAME " - ", _("Select Cookie File"), NULL);
	dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (dialog, title);
	g_free (title);

	path = gtk_editable_get_text (GTK_EDITABLE (dform->cookie_entry));
	if (path && *path) {
		GFile *gfile = g_file_new_for_path (path);
		gtk_file_dialog_set_initial_file (dialog, gfile);
		g_object_unref (gfile);
	}

	gtk_file_dialog_open (dialog, dform->parent, dform->cancellable,
			on_select_cookie_done, dform);
	g_object_unref (dialog);
}

static void on_select_post_done (GObject* source, GAsyncResult* result, gpointer user_data)
{
	UgtkDownloadForm* dform = (UgtkDownloadForm*) user_data;
	GError* error = NULL;
	GFile* gfile = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source), result, &error);
	gboolean cancelled = file_dialog_is_cancelled (error);

	g_clear_error (&error);
	if (cancelled)
		return;

	if (gfile) {
		gchar* path = g_file_get_path (gfile);
		gtk_editable_set_text (GTK_EDITABLE (dform->post_entry), path);
		g_free (path);
		g_object_unref (gfile);
	}
	if (dform->parent)
		gtk_widget_set_sensitive ((GtkWidget*) dform->parent, TRUE);
}

static void on_select_post (GtkEntry* entry, GtkEntryIconPosition icon_pos, GdkEvent* event, UgtkDownloadForm* dform)
{
	GtkFileDialog*  dialog;
	const gchar*    path;
	gchar*          title;

	if (dform->parent)
		gtk_widget_set_sensitive ((GtkWidget*) dform->parent, FALSE);

	title = g_strconcat (UGTK_APP_NAME " - ", _("Select Post File"), NULL);
	dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (dialog, title);
	g_free (title);

	path = gtk_editable_get_text (GTK_EDITABLE (dform->post_entry));
	if (path && *path) {
		GFile *gfile = g_file_new_for_path (path);
		gtk_file_dialog_set_initial_file (dialog, gfile);
		g_object_unref (gfile);
	}

	gtk_file_dialog_open (dialog, dform->parent, dform->cancellable,
			on_select_post_done, dform);
	g_object_unref (dialog);
}

