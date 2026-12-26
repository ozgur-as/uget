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

#include <UgtkNodeView.h>
#include <UgtkNodeObject.h>
#include <UgetResolver.h>
#include <UgtkNodeDialog.h>
#include <UgtkUtil.h>
#include <UgtkCard.h>

#include <glib/gi18n.h>

// UI
static void ugtk_node_dialog_init_ui (UgtkNodeDialog* ndialog,
                                      gboolean  has_category_form);
static void ugtk_node_dialog_init_list_ui (UgtkNodeDialog* ndialog,
                                           UgetNode* root);
// Callback
static void on_selection_changed (GtkDropDown* menu, GParamSpec* pspec,
                                  UgtkNodeDialog* ndialog);
static void after_uri_entry_changed (GtkEditable *editable,
                                     UgtkNodeDialog* ndialog);
static void on_ok_new_category (GtkWidget* button, UgtkNodeDialog* ndialog);
static void on_ok_new_download (GtkWidget* button, UgtkNodeDialog* ndialog);
static void on_ok_edit_category (GtkWidget* button, UgtkNodeDialog* ndialog);
static void on_ok_edit_download (GtkWidget* button, UgtkNodeDialog* ndialog);
static void on_cancel_node_dialog (GtkWidget* button, UgtkNodeDialog* ndialog);
static gboolean on_close_node_dialog (GtkWindow* window, UgtkNodeDialog* ndialog);

// Callback for Main Window model changes
static void on_category_items_changed (GListModel* model, guint pos,
                                       guint removed, guint added,
                                       UgtkNodeDialog* ndialog);

// ----------------------------------------------------------------------------
// UgtkNodeDialog

void  ugtk_node_dialog_init (UgtkNodeDialog* ndialog,
                             const char*     title,
                             UgtkApp*        app,
                             gboolean        has_category_form)
{
	GtkWindow*  window;
	int         sensitive;

	ndialog->app = app;
	ugtk_node_dialog_init_ui (ndialog, has_category_form);

	window = (GtkWindow*) ndialog->self;
	gtk_window_set_transient_for (window, app->window.self);
	gtk_window_set_destroy_with_parent (window, TRUE);
	if (title)
		gtk_window_set_title (window, title);
	// decide sensitive by plug-in matching order
	switch (app->setting.plugin_order) {
	default:
	case UGTK_PLUGIN_ORDER_ARIA2:
	case UGTK_PLUGIN_ORDER_ARIA2_CURL:
		sensitive = FALSE;
		break;

	case UGTK_PLUGIN_ORDER_CURL:
	case UGTK_PLUGIN_ORDER_CURL_ARIA2:
		sensitive = TRUE;
		break;
	}

	ugtk_card_set_row_sensitive (ndialog->download.cookie_entry, sensitive);
	ugtk_card_set_row_sensitive (ndialog->download.post_entry, sensitive);
	// aria2 has no such option for a single download
	ugtk_card_set_row_sensitive ((GtkWidget*) ndialog->download.insecure,
			app->setting.plugin_order != UGTK_PLUGIN_ORDER_ARIA2);
}

UgtkNodeDialog*  ugtk_node_dialog_new (const char* title,
                                       UgtkApp*    app,
                                       gboolean    has_category_form)
{
	UgtkNodeDialog*  ndialog;

	ndialog = g_malloc0 (sizeof (UgtkNodeDialog));
	ugtk_node_dialog_init (ndialog, title, app, has_category_form);
	// OK & cancel buttons
	ndialog->cancel_button = gtk_button_new_with_mnemonic (_("_Cancel"));
	gtk_box_append (ndialog->button_box, ndialog->cancel_button);
	ndialog->ok_button = gtk_button_new_with_mnemonic (_("_OK"));
	gtk_widget_add_css_class (ndialog->ok_button, "suggested-action");
	gtk_box_append (ndialog->button_box, ndialog->ok_button);
	gtk_window_set_default_widget (ndialog->self, ndialog->ok_button);

	return ndialog;
}

void  ugtk_node_dialog_free (UgtkNodeDialog* ndialog)
{
	ugtk_node_dialog_set_category (ndialog, NULL);
	ugtk_download_form_final (&ndialog->download);
	ugtk_window_destroy (GTK_WINDOW (ndialog->self));
	g_free (ndialog);
}

void  ugtk_node_dialog_run (UgtkNodeDialog* ndialog,
                            UgtkNodeDialogMode mode,
                            UgetNode*          node)
{
	if (node) {
		ndialog->node = node;
		ndialog->node_info = node->info;
		ug_info_ref(node->info);
	}

	switch (mode) {
	case UGTK_NODE_DIALOG_NEW_DOWNLOAD:
		gtk_button_set_label (GTK_BUTTON (ndialog->ok_button), _("_Download"));
		ugtk_node_dialog_apply_recent (ndialog, ndialog->app);
		g_signal_connect (ndialog->ok_button, "clicked",
				G_CALLBACK (on_ok_new_download), ndialog);
		break;

	case UGTK_NODE_DIALOG_NEW_CATEGORY:
		g_signal_connect (ndialog->ok_button, "clicked",
				G_CALLBACK (on_ok_new_category), ndialog);
		break;

	case UGTK_NODE_DIALOG_EDIT_DOWNLOAD:
		g_signal_connect (ndialog->ok_button, "clicked",
				G_CALLBACK (on_ok_edit_download), ndialog);
		break;

	case UGTK_NODE_DIALOG_EDIT_CATEGORY:
		g_signal_connect (ndialog->ok_button, "clicked",
				G_CALLBACK (on_ok_edit_category), ndialog);
		break;
	}

	g_signal_connect (ndialog->cancel_button, "clicked",
			G_CALLBACK (on_cancel_node_dialog), ndialog);
	g_signal_connect (ndialog->self, "close-request",
			G_CALLBACK (on_close_node_dialog), ndialog);
	ugtk_node_dialog_monitor_uri (ndialog);
	gtk_widget_set_visible((GtkWidget*) ndialog->self, TRUE);
}

void  ugtk_node_dialog_monitor_uri (UgtkNodeDialog* ndialog)
{
	GtkEditable*  editable;

	if (gtk_widget_get_sensitive (ndialog->download.uri_entry)) {
		gtk_widget_set_sensitive (ndialog->ok_button,
				ndialog->download.completed);
		editable = GTK_EDITABLE (ndialog->download.uri_entry);
		g_signal_connect_after (editable, "changed",
				G_CALLBACK (after_uri_entry_changed), ndialog);
	}
}

static void on_confirm_existing_response (GObject* source, GAsyncResult* result, gpointer user_data)
{
	int *choice = (int*) user_data;
	*choice = gtk_alert_dialog_choose_finish (GTK_ALERT_DIALOG (source), result, NULL);
}

gboolean  ugtk_node_dialog_confirm_existing (UgtkNodeDialog* ndialog, const char* uri)
{
	gboolean    existing;

	existing = uget_uri_hash_find (ndialog->app->uri_hash, uri);
	if (existing) {
		GtkAlertDialog* alert;
		int choice = -1;

		alert = gtk_alert_dialog_new ("%s", _("URI had existed"));
		gtk_alert_dialog_set_detail (alert,
				_("This URI had existed, are you sure to continue?"));
		gtk_alert_dialog_set_buttons (alert,
				(const char*[]){ _("_No"), _("_Yes"), NULL });
		gtk_alert_dialog_set_cancel_button (alert, 0);
		gtk_alert_dialog_set_default_button (alert, 1);
		gtk_alert_dialog_choose (alert, (GtkWindow*) ndialog->self, NULL,
				on_confirm_existing_response, &choice);
		// ndialog must not be freed by "close-request" here
		ndialog->asking = TRUE;
		while (choice == -1)
			g_main_context_iteration (NULL, TRUE);
		ndialog->asking = FALSE;
		g_object_unref (alert);
		if (choice != 1)
			return FALSE;
	}
	return TRUE;
}

void  ugtk_node_dialog_store_recent (UgtkNodeDialog* ndialog, UgtkApp* app)
{
	UgetCommon* common;
	guint       nth;

	app->recent.saved = TRUE;
	if (ndialog->category_menu) {
		nth = gtk_drop_down_get_selected (ndialog->category_menu);
		if (nth != GTK_INVALID_LIST_POSITION)
			app->recent.category_index = nth;
	}
	ugtk_download_form_get(&ndialog->download, app->recent.info);
	// don't apply these to next download
	common = ug_info_realloc (app->recent.info, UgetCommonInfo);
	ug_free (common->uri);
	ug_free (common->mirrors);
	ug_free (common->file);
	ug_free (common->format_id);
	common->uri = NULL;
	common->mirrors = NULL;
	common->file = NULL;
	common->format_id = NULL;
	common->insecure = FALSE;
}

void  ugtk_node_dialog_apply_recent (UgtkNodeDialog* ndialog, UgtkApp* app)
{
	gboolean insecure;

	if (app->recent.saved && app->setting.ui.apply_recent) {
		if (ndialog->category_menu) {
			gtk_drop_down_set_selected (ndialog->category_menu,
					app->recent.category_index);
		}
		ndialog->download.changed.uri = TRUE;
		// keep certificate setting of the category
		insecure = ndialog->download.changed.insecure;
		ndialog->download.changed.insecure = TRUE;
		ugtk_download_form_set(&ndialog->download,
		                       app->recent.info, TRUE);
		ndialog->download.changed.insecure = insecure;
	}
}

void  ugtk_node_dialog_set_category (UgtkNodeDialog* ndialog, UgetNode* cnode)
{
	GListModel* model;
	int         nth;

	if (cnode == NULL) {
		if (ndialog->node_tree == NULL)
			return;
		model = G_LIST_MODEL (ndialog->app->traveler.category.model);
		g_signal_handler_disconnect (model, ndialog->handler_id[0]);
		return;
	}

	nth = uget_node_child_position (cnode->parent, cnode);
	if (ndialog->node_tree) {
		// list and signal handlers are ready
		gtk_drop_down_set_selected (ndialog->category_menu, nth);
		return;
	}
	ugtk_node_dialog_init_list_ui (ndialog, cnode->parent);

	gtk_drop_down_set_selected (ndialog->category_menu, nth);
	g_signal_connect (ndialog->category_menu, "notify::selected",
			G_CALLBACK (on_selection_changed), ndialog);
	// The first item is selected by default, so "notify::selected" may
	// not be emitted for it. Apply settings of category here.
	on_selection_changed (ndialog->category_menu, NULL, ndialog);

	// Connect to main window's category model for sync
	model = G_LIST_MODEL (ndialog->app->traveler.category.model);
	ndialog->handler_id[0] = g_signal_connect (model, "items-changed",
			G_CALLBACK (on_category_items_changed), ndialog);
}

int  ugtk_node_dialog_get_category (UgtkNodeDialog* ndialog, UgetNode** cnode)
{
	guint nth;

	if (ndialog->node_tree == NULL) {
		*cnode = NULL;
		return -1;
	}
	nth = gtk_drop_down_get_selected (ndialog->category_menu);

	*cnode = uget_node_nth_child (ndialog->node_tree->root, nth);
	return nth;
}

void  ugtk_node_dialog_set (UgtkNodeDialog* ndialog, UgInfo* node_info)
{
	ugtk_proxy_form_set(&ndialog->proxy, node_info, FALSE);
	ugtk_download_form_set(&ndialog->download, node_info, FALSE);
	if (ndialog->category.self)
		ugtk_category_form_set(&ndialog->category, node_info);
}

void  ugtk_node_dialog_get (UgtkNodeDialog* ndialog, UgInfo* node_info)
{
	ugtk_proxy_form_get(&ndialog->proxy, node_info);
	ugtk_download_form_get(&ndialog->download, node_info);
	if (ndialog->category.self)
		ugtk_category_form_get(&ndialog->category, node_info);
}

// ----------------------------------------------------------------------------
// UI
static void ugtk_node_dialog_init_ui (UgtkNodeDialog* ndialog,
                                      gboolean  has_category_form)
{
	GtkStack*     stack;
	GtkWidget*    widget;
	GtkBox*       vbox;

	ndialog->self = (GtkWindow*) gtk_window_new ();
	gtk_window_set_default_size (ndialog->self, 560, 540);
	ugtk_window_close_on_escape (ndialog->self);

	// main vertical layout
	vbox = (GtkBox*) gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child (ndialog->self, (GtkWidget*) vbox);

	// content area
	widget = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_vexpand (widget, TRUE);
	gtk_box_append (vbox, widget);
	ndialog->content = (GtkBox*) widget;

	// pages and buttons to switch them
	ndialog->pages = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append (ndialog->content, ndialog->pages);
	stack = ugtk_card_stack_new ();
	widget = gtk_stack_switcher_new ();
	gtk_stack_switcher_set_stack (GTK_STACK_SWITCHER (widget), stack);
	gtk_widget_set_halign (widget, GTK_ALIGN_CENTER);
	gtk_widget_add_css_class (widget, "uget-tabs");
	gtk_box_append (GTK_BOX (ndialog->pages), widget);
	gtk_box_append (GTK_BOX (ndialog->pages), (GtkWidget*) stack);

	// button box at bottom
	ndialog->button_box = ugtk_dialog_button_box_new ();
	gtk_box_append (vbox, (GtkWidget*) ndialog->button_box);

	ugtk_proxy_form_init (&ndialog->proxy);
	ugtk_download_form_init (&ndialog->download,
			&ndialog->proxy, (GtkWindow*) ndialog->self, ndialog->app);

	if (has_category_form) {
		// UGTK_NODE_DIALOG_CATEGORY
		ugtk_category_form_init (&ndialog->category);
		gtk_stack_add_titled (stack, ndialog->category.self,
				"category", _("Category"));
	}
	gtk_stack_add_titled (stack, ndialog->download.page_general,
			"general", (has_category_form) ? _("New downloads") : _("General"));
	gtk_stack_add_titled (stack, ndialog->download.page_login,
			"login", _("Login and proxy"));
	gtk_stack_add_titled (stack, ndialog->download.page_advanced,
			"advanced", _("Advanced"));

	// set focus widget
	if (has_category_form == FALSE)
		gtk_window_set_focus (ndialog->self, ndialog->download.uri_entry);
	else {
		// hide field URI, mirrors, and rename
		ugtk_download_form_set_multiple (&ndialog->download, TRUE);
		gtk_window_set_focus (ndialog->self, ndialog->category.name_entry);
	}
}

static void category_menu_setup (GtkSignalListItemFactory* factory,
                                 GtkListItem* item, gpointer data)
{
	GtkWidget*  label;

	label = gtk_label_new (NULL);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
	gtk_label_set_max_width_chars (GTK_LABEL (label), 30);
	gtk_list_item_set_child (item, label);
}

static void category_menu_bind (GtkSignalListItemFactory* factory,
                                GtkListItem* item, gpointer data)
{
	UgtkNodeObject*  obj;
	UgetCommon*      common = NULL;

	obj = gtk_list_item_get_item (item);
	if (obj && obj->node)
		common = ug_info_get (obj->node->info, UgetCommonInfo);
	gtk_label_set_text (GTK_LABEL (gtk_list_item_get_child (item)),
			(common && common->name) ? common->name : _("unnamed"));
}

static void ugtk_node_dialog_init_list_ui (UgtkNodeDialog* ndialog,
                                           UgetNode* root)
{
	GtkListItemFactory*  factory;
	GtkWidget*   widget;

	ndialog->node_tree = ugtk_node_tree_new (root, FALSE);
	widget = gtk_drop_down_new (G_LIST_MODEL (ndialog->node_tree), NULL);
	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup", G_CALLBACK (category_menu_setup), NULL);
	g_signal_connect (factory, "bind", G_CALLBACK (category_menu_bind), NULL);
	gtk_drop_down_set_factory (GTK_DROP_DOWN (widget), factory);
	g_object_unref (factory);
	ndialog->category_menu = GTK_DROP_DOWN (widget);

	if (ndialog->category_card)
		ugtk_card_add (ndialog->category_card, _("Category"), NULL, widget);
	else
		ugtk_card_add (ndialog->download.card, _("Category"), NULL, widget);
}

// ----------------------------------------------------------------------------
// Callback

static void on_selection_changed (GtkDropDown* menu, GParamSpec* pspec,
                                  UgtkNodeDialog* ndialog)
{
	UgtkNodeObject* obj;
	UgetNode*       node;
	guint           pos;

	pos = gtk_drop_down_get_selected (menu);
	if (pos == GTK_INVALID_LIST_POSITION)
		return;
	obj = g_list_model_get_item (G_LIST_MODEL (ndialog->node_tree), pos);
	if (obj == NULL)
		return;
	node = obj->node;
	g_object_unref (obj);
	ugtk_proxy_form_set(&ndialog->proxy, node->info, TRUE);
	ugtk_download_form_set(&ndialog->download, node->info, TRUE);
}

static void after_uri_entry_changed (GtkEditable *editable,
                                     UgtkNodeDialog* ndialog)
{
	gtk_widget_set_sensitive (ndialog->ok_button,
			ndialog->download.completed);
}

static void on_ok_new_category (GtkWidget* button, UgtkNodeDialog* ndialog)
{
	UgetNode* cnode;

	cnode = uget_node_new (NULL);
	ugtk_node_dialog_get(ndialog, cnode->info);
	uget_app_add_category ((UgetApp*) ndialog->app, cnode, TRUE);
	ugtk_app_decide_category_sensitive (ndialog->app);
	ugtk_download_form_get_folders (&ndialog->download,
	                                &ndialog->app->setting);
	if (ndialog->node_info)
		ug_info_unref(ndialog->node_info);
	ugtk_node_dialog_free (ndialog);
}

static void on_need_ffmpeg_response (gboolean download_anyway, gpointer data)
{
	UgtkNodeDialog*  ndialog = data;

	ndialog->asking = FALSE;
	if (download_anyway) {
		// the best format that has video and sound
		g_object_set_data_full (G_OBJECT (ndialog->download.uri_entry),
				"uget-format-id", g_strdup ("best"), g_free);
		ndialog->low_quality = TRUE;
		on_ok_new_download (NULL, ndialog);
	}
}

// Return TRUE if it can't be downloaded without other programs.
static gboolean need_program (UgtkNodeDialog* ndialog)
{
	const char* uri;
	const char* format_id;
	gboolean    is_page;

	uri = gtk_editable_get_text ((GtkEditable*) ndialog->download.uri_entry);
	format_id = g_object_get_data (G_OBJECT (ndialog->download.uri_entry),
			"uget-format-id");
	if (uget_app_is_torrent_uri (uri))
		return ugtk_app_need_aria2 (ndialog->app, (GtkWindow*) ndialog->self);
	is_page = ndialog->app->setting.resolver.enable &&
	          uget_resolver_is_video_page (uri);
	if (is_page && ugtk_app_need_resolver (ndialog->app, (GtkWindow*) ndialog->self))
		return TRUE;
	if (ndialog->low_quality)
		return FALSE;
	if (uget_resolver_format_needs_ffmpeg (format_id) || (is_page && format_id == NULL)) {
		ndialog->asking = ugtk_app_need_ffmpeg (ndialog->app,
				(GtkWindow*) ndialog->self, on_need_ffmpeg_response, ndialog);
		return ndialog->asking;
	}
	return FALSE;
}

static void on_ok_new_download (GtkWidget* button, UgtkNodeDialog* ndialog)
{
	UgetNode*   cnode;
	UgetNode*   dnode;
	const char* uri;

	if (need_program (ndialog))
		return;
	ugtk_node_dialog_store_recent (ndialog, ndialog->app);
	dnode = uget_node_new (NULL);
	ugtk_node_dialog_get(ndialog, dnode->info);
	ugtk_node_dialog_get_category (ndialog, &cnode);
	uri = gtk_editable_get_text ((GtkEditable*) ndialog->download.uri_entry);
	if (ugtk_node_dialog_confirm_existing (ndialog, uri)) {
		uget_app_add_download ((UgetApp*) ndialog->app, dnode, cnode, FALSE);
		ugtk_download_form_get_folders (&ndialog->download,
		                                &ndialog->app->setting);
	}
	if (ndialog->node_info)
		ug_info_unref(ndialog->node_info);
	ugtk_node_dialog_free (ndialog);
}

static void on_ok_edit_category (GtkWidget* button, UgtkNodeDialog* ndialog)
{
	UgtkApp* app;

	if (ndialog->node_info) {
		app = ndialog->app;
		ugtk_node_dialog_get(ndialog, ndialog->node_info);
		// if ndialog->node_info->ref_count == 1, ndialog->node is freed by App
		if (ndialog->node_info->ref_count > 1)
			uget_node_updated (ndialog->node);
		ug_info_unref(ndialog->node_info);
		ugtk_download_form_get_folders (&ndialog->download,
		                                &app->setting);
	}
	ugtk_node_dialog_free (ndialog);
}

static void on_ok_edit_download (GtkWidget* button, UgtkNodeDialog* ndialog)
{
	UgtkApp*    app;

	if (ndialog->node_info) {
		app = ndialog->app;
		uget_uri_hash_remove_download(app->uri_hash, ndialog->node_info);
		ugtk_node_dialog_get(ndialog, ndialog->node_info);
		uget_uri_hash_add_download(app->uri_hash, ndialog->node_info);
		// if ndialog->node_info->ref_count == 1, ndialog->node is freed by App
		if (ndialog->node_info->ref_count > 1) {
			uget_app_reset_download_name((UgetApp*) app, ndialog->node);
			uget_node_updated (ndialog->node);
			ugtk_traveler_refresh (&app->traveler);
		}
		ug_info_unref(ndialog->node_info);
		ugtk_download_form_get_folders (&ndialog->download,
		                                &app->setting);
	}
	ugtk_node_dialog_free (ndialog);
}

static void on_cancel_node_dialog (GtkWidget* button, UgtkNodeDialog* ndialog)
{
	if (ndialog->node_info)
		ug_info_unref(ndialog->node_info);
	ugtk_node_dialog_free (ndialog);
}

static gboolean on_close_node_dialog (GtkWindow* window, UgtkNodeDialog* ndialog)
{
	if (ndialog->asking)
		return TRUE;
	if (ndialog->node_info)
		ug_info_unref(ndialog->node_info);
	ugtk_node_dialog_free (ndialog);
	return TRUE;
}

// ----------------------------------------------------------------------------
// Callback for Main Window operate

static void on_category_items_changed (GListModel* model, guint pos,
                                       guint removed, guint added,
                                       UgtkNodeDialog* ndialog)
{
	// When the main window's category model changes, refresh our dialog's model
	ugtk_node_tree_refresh (ndialog->node_tree);
}
