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

#include <UgtkConfirmDialog.h>
#include <UgtkUtil.h>
#include <UgtkCard.h>

#include <glib/gi18n.h>

static void on_confirm_yes (GtkWidget* button, UgtkConfirmDialog* cdialog);
static void on_confirm_no (GtkWidget* button, UgtkConfirmDialog* cdialog);
static gboolean on_confirm_close_request (GtkWindow* window, UgtkConfirmDialog* cdialog);

UgtkConfirmDialog*  ugtk_confirm_dialog_new (UgtkConfirmDialogMode mode, UgtkApp* app)
{
	UgtkConfirmDialog* cdialog;
	GtkWidget*  label;
	GtkWidget*  button_no;
	GtkWidget*  button_yes;
	GtkBox*     vbox;
	GtkBox*     content;
	GtkBox*     button_box;
	gchar*      temp;
	const char* title;
	const char* question;
	const char* detail;
	const char* action;

	cdialog = g_malloc (sizeof (UgtkConfirmDialog));
	cdialog->app = app;
	cdialog->mode = mode;
	// create confirmation dialog
	switch (mode) {
	default:
	case UGTK_CONFIRM_DIALOG_EXIT:
		title = _("Really Quit?");
		question = _("Are you sure you want to quit?");
		detail = _("Active downloads will stop and continue the next time you start uGet.");
		action = _("_Quit");
		break;

	case UGTK_CONFIRM_DIALOG_DELETE:
		title = _("Really delete files?");
		question = _("Are you sure you want to delete files?");
		detail = _("Selected downloads and their files will be deleted. This cannot be undone.");
		action = _("_Delete");
		break;

	case UGTK_CONFIRM_DIALOG_DELETE_CATEGORY:
		title = _("Really delete category?");
		question = _("Are you sure you want to delete category?");
		detail = _("Downloads in this category will be removed from the list.");
		action = _("_Delete");
		break;
	}

	temp = g_strconcat (UGTK_APP_NAME " - ", title, NULL);
	cdialog->self = (GtkWindow*) gtk_window_new ();
	gtk_window_set_title (cdialog->self, temp);
	gtk_window_set_transient_for (cdialog->self, app->window.self);
	gtk_window_set_destroy_with_parent (cdialog->self, TRUE);
	gtk_window_set_modal (cdialog->self, TRUE);
	gtk_window_set_resizable (cdialog->self, FALSE);
	ugtk_window_close_on_escape (cdialog->self);
	g_free (temp);

	// main layout
	vbox = (GtkBox*) gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child (cdialog->self, (GtkWidget*) vbox);
	content = (GtkBox*) gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
	g_object_set (content, "margin-start", 24, "margin-end", 24,
	              "margin-top", 24, "margin-bottom", 8, NULL);
	gtk_box_append (vbox, (GtkWidget*) content);

	label = gtk_label_new (question);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_max_width_chars (GTK_LABEL (label), 40);
	gtk_widget_add_css_class (label, "uget-question");
	gtk_box_append (content, label);

	label = gtk_label_new (detail);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_width_chars (GTK_LABEL (label), 44);
	gtk_label_set_max_width_chars (GTK_LABEL (label), 44);
	gtk_box_append (content, label);

	// check button
	cdialog->confirmation = (GtkCheckButton*)
			gtk_check_button_new_with_label (_("Don't ask me again"));
	gtk_widget_set_halign ((GtkWidget*) cdialog->confirmation, GTK_ALIGN_START);
	gtk_widget_set_margin_top ((GtkWidget*) cdialog->confirmation, 6);
	gtk_box_append (content, (GtkWidget*) cdialog->confirmation);

	// button box
	button_box = ugtk_dialog_button_box_new ();
	gtk_box_append (vbox, (GtkWidget*) button_box);
	button_no = gtk_button_new_with_mnemonic (_("_Cancel"));
	gtk_box_append (button_box, button_no);
	button_yes = gtk_button_new_with_mnemonic (action);
	gtk_widget_add_css_class (button_yes, (mode == UGTK_CONFIRM_DIALOG_EXIT) ?
			"suggested-action" : "destructive-action");
	gtk_box_append (button_box, button_yes);
	// Enter doesn't delete anything
	gtk_window_set_focus (cdialog->self,
			(mode == UGTK_CONFIRM_DIALOG_EXIT) ? button_yes : button_no);

	switch (mode) {
	case UGTK_CONFIRM_DIALOG_EXIT:
		app->dialogs.exit_confirmation = (GtkWidget*) cdialog->self;
		break;

	case UGTK_CONFIRM_DIALOG_DELETE:
		app->dialogs.delete_confirmation = (GtkWidget*) cdialog->self;
		break;

	case UGTK_CONFIRM_DIALOG_DELETE_CATEGORY:
		app->dialogs.delete_category_confirmation = (GtkWidget*) cdialog->self;
		gtk_widget_set_visible ((GtkWidget*) cdialog->confirmation, FALSE);
		break;

	default:
		break;
	}

	g_signal_connect (button_yes, "clicked",
			G_CALLBACK (on_confirm_yes), cdialog);
	g_signal_connect (button_no, "clicked",
			G_CALLBACK (on_confirm_no), cdialog);
	g_signal_connect (cdialog->self, "close-request",
			G_CALLBACK (on_confirm_close_request), cdialog);

	return cdialog;
}

void ugtk_confirm_dialog_free (UgtkConfirmDialog* cdialog)
{
	ugtk_window_destroy (cdialog->self);
	g_free (cdialog);
}

void  ugtk_confirm_dialog_run (UgtkConfirmDialog* cdialog)
{
	UgtkApp* app;

	app = cdialog->app;
	gtk_widget_set_sensitive ((GtkWidget*) app->window.self, FALSE);
	gtk_widget_set_visible ((GtkWidget*) cdialog->self, TRUE);
}

static void on_confirm_yes (GtkWidget* button, UgtkConfirmDialog* cdialog)
{
	UgtkApp*  app;

	app = cdialog->app;
	switch (cdialog->mode) {
	case UGTK_CONFIRM_DIALOG_EXIT:
		app->dialogs.exit_confirmation = NULL;
		if (gtk_check_button_get_active ((GtkCheckButton*) cdialog->confirmation) == FALSE)
			app->setting.ui.exit_confirmation = TRUE;
		else
			app->setting.ui.exit_confirmation = FALSE;
		ugtk_app_quit (app);
		break;

	case UGTK_CONFIRM_DIALOG_DELETE:
		app->dialogs.delete_confirmation = NULL;
		if (gtk_check_button_get_active ((GtkCheckButton*) cdialog->confirmation) == FALSE)
			app->setting.ui.delete_confirmation = TRUE;
		else
			app->setting.ui.delete_confirmation = FALSE;
		ugtk_app_delete_download (app, TRUE);
		break;

	case UGTK_CONFIRM_DIALOG_DELETE_CATEGORY:
		app->dialogs.delete_category_confirmation = NULL;
		ugtk_app_delete_category (app);
		break;

	default:
		break;
	}
	gtk_widget_set_sensitive ((GtkWidget*) app->window.self, TRUE);
	ugtk_confirm_dialog_free (cdialog);
}

static void on_confirm_no (GtkWidget* button, UgtkConfirmDialog* cdialog)
{
	UgtkApp*  app;

	app = cdialog->app;
	switch (cdialog->mode) {
	case UGTK_CONFIRM_DIALOG_EXIT:
		app->dialogs.exit_confirmation = NULL;
		break;
	case UGTK_CONFIRM_DIALOG_DELETE:
		app->dialogs.delete_confirmation = NULL;
		break;
	case UGTK_CONFIRM_DIALOG_DELETE_CATEGORY:
		app->dialogs.delete_category_confirmation = NULL;
		break;
	default:
		break;
	}
	gtk_widget_set_sensitive ((GtkWidget*) app->window.self, TRUE);
	ugtk_confirm_dialog_free (cdialog);
}

static gboolean on_confirm_close_request (GtkWindow* window, UgtkConfirmDialog* cdialog)
{
	on_confirm_no (NULL, cdialog);
	return TRUE;
}
