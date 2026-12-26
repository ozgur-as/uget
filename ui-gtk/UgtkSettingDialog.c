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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <UgUtil.h>
#include <UgetResolver.h>
#include <UgtkSettingDialog.h>
#include <UgtkUtil.h>
#include <UgtkCard.h>

#include <glib/gi18n.h>

// Callback
static void on_selection_changed (GtkSingleSelection* sel, GParamSpec* pspec, UgtkSettingDialog* sdialog);
static void on_setting_ok (GtkWidget* button, UgtkSettingDialog* sdialog);
static void on_setting_cancel (GtkWidget* button, UgtkSettingDialog* sdialog);
static gboolean on_setting_close_request (GtkWindow* window, UgtkSettingDialog* sdialog);

static const char* const page_icons[] = {
	"uget-appearance-symbolic",
	"uget-clipboard-symbolic",
	"uget-speed-symbolic",
	"uget-scheduler-symbolic",
	"uget-plugin-symbolic",
	"uget-media-symbolic",
	"uget-other-symbolic",
};

// Factory callbacks for sidebar list
static void sidebar_setup_cb (GtkSignalListItemFactory* factory,
                               GtkListItem* list_item, gpointer user_data)
{
	GtkWidget* hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
	GtkWidget* label = gtk_label_new (NULL);

	gtk_box_append (GTK_BOX (hbox), gtk_image_new ());
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_box_append (GTK_BOX (hbox), label);
	gtk_list_item_set_child (list_item, hbox);
}

static void sidebar_bind_cb (GtkSignalListItemFactory* factory,
                              GtkListItem* list_item, gpointer user_data)
{
	GtkStringObject* obj = gtk_list_item_get_item (list_item);
	GtkWidget* image = gtk_widget_get_first_child (gtk_list_item_get_child (list_item));
	GtkWidget* label = gtk_widget_get_next_sibling (image);
	guint      pos = gtk_list_item_get_position (list_item);

	if (pos < G_N_ELEMENTS (page_icons))
		gtk_image_set_from_icon_name (GTK_IMAGE (image), page_icons[pos]);
	gtk_label_set_text (GTK_LABEL (label), gtk_string_object_get_string (obj));
}

// add form to a new page
static GtkBox*  add_page (UgtkSettingDialog* dialog, const char* title, GtkWidget* form)
{
	GtkWidget*  scrolled;
	GtkBox*     page;

	scrolled = ugtk_card_page_new (&page);
	gtk_box_append (page, form);
	ugtk_setting_dialog_add (dialog, title, scrolled);
	return page;
}

UgtkSettingDialog*  ugtk_setting_dialog_new (const gchar* title, GtkWindow* parent)
{
	UgtkSettingDialog*  dialog;
	GtkSignalListItemFactory* factory;
	GtkWidget*  widget;
	GtkWidget*  cancel_button;
	GtkWidget*  ok_button;
	GtkBox*     vbox;
	GtkBox*     hbox;
	GtkBox*     page;
	GtkBox*     button_box;

	dialog = g_malloc0 (sizeof (UgtkSettingDialog));
	dialog->self = (GtkWindow*) gtk_window_new ();
	gtk_window_set_title (dialog->self, title);
	gtk_window_set_default_size (dialog->self, 780, 600);
	gtk_window_set_transient_for (dialog->self, parent);
	gtk_window_set_destroy_with_parent (dialog->self, TRUE);
	gtk_window_set_modal (dialog->self, TRUE);
	ugtk_window_close_on_escape (dialog->self);

	// main vertical layout
	vbox = (GtkBox*) gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child (dialog->self, (GtkWidget*) vbox);
	hbox = (GtkBox*) gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_vexpand ((GtkWidget*) hbox, TRUE);
	gtk_box_append (vbox, GTK_WIDGET (hbox));

	// Sidebar ListView
	dialog->string_list = gtk_string_list_new (NULL);
	dialog->selection = gtk_single_selection_new (G_LIST_MODEL (dialog->string_list));
	factory = GTK_SIGNAL_LIST_ITEM_FACTORY (gtk_signal_list_item_factory_new ());
	g_signal_connect (factory, "setup", G_CALLBACK (sidebar_setup_cb), NULL);
	g_signal_connect (factory, "bind", G_CALLBACK (sidebar_bind_cb), NULL);
	dialog->list_view = GTK_LIST_VIEW (gtk_list_view_new (
			GTK_SELECTION_MODEL (dialog->selection),
			GTK_LIST_ITEM_FACTORY (factory)));
	widget = GTK_WIDGET (dialog->list_view);
	gtk_widget_add_css_class (widget, "uget-settings-sidebar");
	gtk_widget_set_size_request (widget, 190, -1);
	gtk_box_append (hbox, widget);
	// pages
	widget = (GtkWidget*) ugtk_card_stack_new ();
	gtk_widget_set_hexpand (widget, TRUE);
	gtk_box_append (hbox, widget);
	dialog->stack = (GtkStack*) widget;
	g_signal_connect (dialog->selection, "notify::selected",
			G_CALLBACK (on_selection_changed), dialog);

	// order of pages: UgtkSettingDialogPage
	ugtk_user_interface_form_init (&dialog->ui);
	add_page (dialog, _("User Interface"), dialog->ui.self);
	ugtk_clipboard_form_init (&dialog->clipboard);
	add_page (dialog, _("Clipboard"), dialog->clipboard.self);
	ugtk_bandwidth_form_init (&dialog->bandwidth);
	add_page (dialog, _("Bandwidth"), dialog->bandwidth.self);
	ugtk_schedule_form_init (&dialog->scheduler);
	add_page (dialog, _("Scheduler"), dialog->scheduler.self);
	ugtk_plugin_form_init (&dialog->plugin);
	add_page (dialog, _("Plug-in"), dialog->plugin.self);
	ugtk_resolver_form_init (&dialog->resolver);
	add_page (dialog, _("Media"), dialog->resolver.self);
	ugtk_auto_save_form_init (&dialog->auto_save);
	page = add_page (dialog, _("Others"), dialog->auto_save.self);
#ifdef HAVE_UPDATE_CHECK
	ugtk_update_form_init (&dialog->update);
	gtk_box_append (page, dialog->update.self);
#endif
	ugtk_commandline_form_init (&dialog->commandline);
	gtk_box_append (page, dialog->commandline.self);
	ugtk_completion_form_init (&dialog->completion);
	gtk_box_append (page, dialog->completion.self);

	// button box at bottom
	button_box = ugtk_dialog_button_box_new ();
	gtk_box_append (vbox, (GtkWidget*) button_box);
	cancel_button = gtk_button_new_with_mnemonic (_("_Cancel"));
	gtk_box_append (button_box, cancel_button);
	ok_button = gtk_button_new_with_mnemonic (_("_OK"));
	gtk_widget_add_css_class (ok_button, "suggested-action");
	gtk_box_append (button_box, ok_button);
	gtk_window_set_default_widget (dialog->self, ok_button);
	g_signal_connect (ok_button, "clicked",
			G_CALLBACK (on_setting_ok), dialog);
	g_signal_connect (cancel_button, "clicked",
			G_CALLBACK (on_setting_cancel), dialog);
	g_signal_connect (dialog->self, "close-request",
			G_CALLBACK (on_setting_close_request), dialog);

	return dialog;
}

void  ugtk_setting_dialog_free (UgtkSettingDialog* dialog)
{
	ugtk_window_destroy (dialog->self);
	g_free (dialog);
}

void  ugtk_setting_dialog_run (UgtkSettingDialog* dialog, UgtkApp* app)
{
	dialog->app = app;
	gtk_widget_set_visible((GtkWidget*) dialog->self, TRUE);
}

void  ugtk_setting_dialog_set (UgtkSettingDialog* dialog, UgtkSetting* setting)
{
	ugtk_schedule_form_set (&dialog->scheduler, setting);
	ugtk_clipboard_form_set (&dialog->clipboard, setting);
	ugtk_bandwidth_form_set (&dialog->bandwidth, setting);
	ugtk_user_interface_form_set (&dialog->ui, setting);
	ugtk_completion_form_set (&dialog->completion, setting);
	ugtk_auto_save_form_set (&dialog->auto_save, setting);
#ifdef HAVE_UPDATE_CHECK
	ugtk_update_form_set (&dialog->update, setting);
#endif
	ugtk_commandline_form_set (&dialog->commandline, setting);
	ugtk_plugin_form_set (&dialog->plugin, setting);
	ugtk_resolver_form_set (&dialog->resolver, setting);
}

void  ugtk_setting_dialog_get (UgtkSettingDialog* dialog, UgtkSetting* setting)
{
	ugtk_schedule_form_get (&dialog->scheduler, setting);
	ugtk_clipboard_form_get (&dialog->clipboard, setting);
	ugtk_bandwidth_form_get (&dialog->bandwidth, setting);
	ugtk_user_interface_form_get (&dialog->ui, setting);
	ugtk_completion_form_get (&dialog->completion, setting);
	ugtk_auto_save_form_get (&dialog->auto_save, setting);
#ifdef HAVE_UPDATE_CHECK
	ugtk_update_form_get (&dialog->update, setting);
#endif
	ugtk_commandline_form_get (&dialog->commandline, setting);
	ugtk_plugin_form_get (&dialog->plugin, setting);
	ugtk_resolver_form_get (&dialog->resolver, setting);
}

void  ugtk_setting_dialog_add (UgtkSettingDialog* sdialog,
                               const gchar* title,
                               GtkWidget*   page)
{
	char  name[16];

	g_snprintf (name, sizeof (name), "%u",
			g_list_model_get_n_items (G_LIST_MODEL (sdialog->string_list)));
	gtk_stack_add_named (sdialog->stack, page, name);
	gtk_string_list_append (sdialog->string_list, title);
}

static void  show_page (UgtkSettingDialog* sdialog, guint nth)
{
	char  name[16];

	g_snprintf (name, sizeof (name), "%u", nth);
	// pages are not ready while the first title is added
	if (gtk_stack_get_child_by_name (sdialog->stack, name))
		gtk_stack_set_visible_child_name (sdialog->stack, name);
}

void  ugtk_setting_dialog_set_page (UgtkSettingDialog* sdialog, int nth)
{
	gtk_single_selection_set_selected (sdialog->selection, nth);
	show_page (sdialog, nth);
}

// ----------------------------------------------------------------------------
// Callback

static void on_selection_changed (GtkSingleSelection* sel, GParamSpec* pspec, UgtkSettingDialog* sdialog)
{
	guint nth = gtk_single_selection_get_selected (sel);
	if (nth != GTK_INVALID_LIST_POSITION)
		show_page (sdialog, nth);
}

static void on_setting_ok (GtkWidget* button, UgtkSettingDialog* sdialog)
{
	UgtkApp*  app;

	app = sdialog->app;
	if (app)
		app->dialogs.setting = NULL;

	ugtk_setting_dialog_get (sdialog, &app->setting);
	ugtk_app_set_ui_setting (app, &app->setting);
	ugtk_app_set_menu_setting (app, &app->setting);
	ugtk_app_set_other_setting (app, &app->setting);
	ugtk_app_set_plugin_setting (app, &app->setting);
	ugtk_setting_dialog_free (sdialog);
}

static void on_setting_cancel (GtkWidget* button, UgtkSettingDialog* sdialog)
{
	if (sdialog->app) {
		sdialog->app->dialogs.setting = NULL;
		// paths are changed while the user edits them
		uget_resolver_set_path (sdialog->app->setting.resolver.path);
		uget_resolver_set_ffmpeg_path (sdialog->app->setting.resolver.ffmpeg_path);
	}
	ugtk_setting_dialog_free (sdialog);
}

static gboolean on_setting_close_request (GtkWindow* window, UgtkSettingDialog* sdialog)
{
	on_setting_cancel (NULL, sdialog);
	return TRUE;
}
