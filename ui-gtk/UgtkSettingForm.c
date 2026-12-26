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

#include <string.h>
#include <UgString.h>
#include <UgetProgram.h>
#include <UgetResolver.h>
#include <UgtkSettingForm.h>
#include <UgtkUtil.h>
#include <UgtkCard.h>

#include <glib/gi18n.h>

// websites of programs that are not part of uGet
#define UGTK_RESOLVER_URI    "https://github.com/yt-dlp/yt-dlp#installation"
#define UGTK_ARIA2_WEBSITE   "https://aria2.github.io/"
#ifdef _WIN32
#define UGTK_FFMPEG_URI      "https://github.com/yt-dlp/FFmpeg-Builds#readme"
#define UGTK_YTDLP_COMMAND   "winget install yt-dlp.yt-dlp"
#define UGTK_ARIA2_COMMAND   "winget install aria2.aria2"
#else
#define UGTK_FFMPEG_URI      "https://ffmpeg.org/download.html"
#endif

static GtkWidget*  form_new (void)
{
	return gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
}

// text view for a few lines of text
static GtkWidget*  text_view_new (GtkTextBuffer** buffer, GtkWrapMode wrap_mode)
{
	GtkWidget*  scrolled;
	GtkWidget*  view;

	*buffer = gtk_text_buffer_new (NULL);
	view = gtk_text_view_new_with_buffer (*buffer);
	g_object_unref (*buffer);
	gtk_text_view_set_wrap_mode (GTK_TEXT_VIEW (view), wrap_mode);
	gtk_text_view_set_accepts_tab (GTK_TEXT_VIEW (view), FALSE);

	scrolled = gtk_scrolled_window_new ();
	gtk_widget_set_size_request (scrolled, -1, 90);
	gtk_widget_set_overflow (scrolled, GTK_OVERFLOW_HIDDEN);
	gtk_widget_add_css_class (scrolled, "uget-text");
	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled), view);
	return scrolled;
}

// row that has a title above the widget
static void  add_text_row (GtkListBox* card, const char* title,
                           const char* subtitle, GtkWidget* widget)
{
	GtkWidget*  vbox;
	GtkWidget*  label;

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
	label = gtk_label_new (title);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_box_append (GTK_BOX (vbox), label);
	label = gtk_label_new (subtitle);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_widget_add_css_class (label, "uget-subtitle");
	gtk_box_append (GTK_BOX (vbox), label);
	gtk_widget_set_margin_top (widget, 4);
	gtk_box_append (GTK_BOX (vbox), widget);
	ugtk_card_add_wide (card, vbox);
}

// ----------------------------------------------------------------------------
// UgtkClipboardForm
//
//
void  ugtk_clipboard_form_init (struct UgtkClipboardForm* cbform)
{
	GtkListBox*  card;

	cbform->self = form_new ();
	card = ugtk_card_new (GTK_BOX (cbform->self), _("Clipboard Monitor"), NULL);
	cbform->monitor = ugtk_card_add_switch (card, _("_Watch the clipboard for links"),
			_("Copied links open the download window"));
	cbform->quiet = ugtk_card_add_switch (card, _("_Add links without asking"), NULL);
	cbform->website = ugtk_card_add_switch (card, _("_Include links of video pages"),
			_("Requires yt-dlp"));
	// Nth category
	cbform->nth_spin = ugtk_card_add_spin (card, _("Default category index"),
			_("Adding to Nth category if no matched category."),
			0.0, 1000.0, 1.0, NULL);

	// file type pattern
	card = ugtk_card_new (GTK_BOX (cbform->self), _("File types"), NULL);
	add_text_row (card, _("Monitor clipboard for specified file types:"),
			_("Separate the types with character '|'. You can use regular expressions here."),
			text_view_new (&cbform->buffer, GTK_WRAP_WORD_CHAR));
}

void  ugtk_clipboard_form_set (struct UgtkClipboardForm* cbform, UgtkSetting* setting)
{
	if (setting->clipboard.pattern)
		gtk_text_buffer_set_text (cbform->buffer, setting->clipboard.pattern, -1);
	gtk_switch_set_active (cbform->monitor, setting->clipboard.monitor);
	gtk_switch_set_active (cbform->quiet, setting->clipboard.quiet);
	gtk_switch_set_active (cbform->website, setting->clipboard.website);
	gtk_spin_button_set_value (cbform->nth_spin, setting->clipboard.nth_category);
}

void  ugtk_clipboard_form_get (struct UgtkClipboardForm* cbform, UgtkSetting* setting)
{
	GtkTextIter  iter1;
	GtkTextIter  iter2;

	gtk_text_buffer_get_start_iter (cbform->buffer, &iter1);
	gtk_text_buffer_get_end_iter (cbform->buffer, &iter2);

	ug_free (setting->clipboard.pattern);
	setting->clipboard.pattern = gtk_text_buffer_get_text (cbform->buffer, &iter1, &iter2, FALSE);
	setting->clipboard.monitor = gtk_switch_get_active (cbform->monitor);
	setting->clipboard.quiet = gtk_switch_get_active (cbform->quiet);
	setting->clipboard.website = gtk_switch_get_active (cbform->website);
	setting->clipboard.nth_category = gtk_spin_button_get_value_as_int (cbform->nth_spin);
	// remove line break
	ug_str_remove_crlf (setting->clipboard.pattern, setting->clipboard.pattern);
}

// ----------------------------------------------------------------------------
// UgtkUserInterfaceForm
//
void  ugtk_user_interface_form_init (struct UgtkUserInterfaceForm* uiform)
{
	GtkListBox*  card;
	GtkBox*      box;

	uiform->self = form_new ();
	box = GTK_BOX (uiform->self);
	// Confirmation
	card = ugtk_card_new (box, _("Confirmation"), NULL);
	uiform->confirm_exit = ugtk_card_add_switch (card,
			_("Ask before quitting"), NULL);
	uiform->confirm_delete = ugtk_card_add_switch (card,
			_("Ask before deleting files"), NULL);
	// System Tray
	card = ugtk_card_new (box, _("System Tray"), NULL);
	uiform->show_trayicon = ugtk_card_add_switch (card,
			_("Always show tray icon"), NULL);
	uiform->start_in_tray = ugtk_card_add_switch (card,
			_("Start in the tray"), NULL);
	uiform->close_to_tray = ugtk_card_add_switch (card,
			_("Keep running when the window is closed"),
			_("uGet stays in the tray"));
	// Notifications
	card = ugtk_card_new (box, _("Notifications"), NULL);
	uiform->start_notification = ugtk_card_add_switch (card,
			_("Notify when a download starts"), NULL);
	uiform->sound_notification = ugtk_card_add_switch (card,
			_("Play a sound when a download is finished"), NULL);
	// Others
	card = ugtk_card_new (box, _("Downloads"), NULL);
	uiform->start_in_offline_mode = ugtk_card_add_switch (card,
			_("Start in offline mode"), NULL);
	uiform->apply_recent = ugtk_card_add_switch (card,
			_("Apply recent download settings"),
			_("New downloads use the settings of the last one"));
}

void  ugtk_user_interface_form_set (struct UgtkUserInterfaceForm* uiform, UgtkSetting* setting)
{
	gtk_switch_set_active (uiform->close_to_tray,
			setting->ui.close_to_tray);
	gtk_switch_set_active (uiform->confirm_exit,
			setting->ui.exit_confirmation);
	gtk_switch_set_active (uiform->confirm_delete,
			setting->ui.delete_confirmation);
	gtk_switch_set_active (uiform->show_trayicon,
			setting->ui.show_trayicon);
	gtk_switch_set_active (uiform->start_in_tray,
			setting->ui.start_in_tray);
	gtk_switch_set_active (uiform->start_in_offline_mode,
			setting->ui.start_in_offline_mode);
	gtk_switch_set_active (uiform->start_notification,
			setting->ui.start_notification);
	gtk_switch_set_active (uiform->sound_notification,
			setting->ui.sound_notification);
	gtk_switch_set_active (uiform->apply_recent,
			setting->ui.apply_recent);
//	gtk_switch_set_active (uiform->skip_existing,
//			setting->ui.skip_existing);
}

void  ugtk_user_interface_form_get (struct UgtkUserInterfaceForm* uiform, UgtkSetting* setting)
{
	setting->ui.close_to_tray = gtk_switch_get_active (uiform->close_to_tray);
	setting->ui.exit_confirmation = gtk_switch_get_active (uiform->confirm_exit);
	setting->ui.delete_confirmation = gtk_switch_get_active (uiform->confirm_delete);
	setting->ui.show_trayicon = gtk_switch_get_active (uiform->show_trayicon);
	setting->ui.start_in_tray = gtk_switch_get_active (uiform->start_in_tray);
	setting->ui.start_in_offline_mode = gtk_switch_get_active (uiform->start_in_offline_mode);
	setting->ui.start_notification = gtk_switch_get_active (uiform->start_notification);
	setting->ui.sound_notification = gtk_switch_get_active (uiform->sound_notification);
	setting->ui.apply_recent = gtk_switch_get_active (uiform->apply_recent);
//	setting->ui.skip_existing = gtk_switch_get_active (uiform->skip_existing);
}

// ----------------------------------------------------------------------------
// UgtkBandwidthForm
//

void  ugtk_bandwidth_form_init (struct UgtkBandwidthForm* bwform)
{
	GtkListBox*  card;

	bwform->self = form_new ();
	card = ugtk_card_new (GTK_BOX (bwform->self), _("Global speed limit"),
			_("These will affect all plug-ins."));
	bwform->download = ugtk_card_add_spin (card, _("Max download speed"),
			_("0 means no limit"), 0.0, 4000000000.0, 5.0, _("KiB/s"));
	bwform->upload = ugtk_card_add_spin (card, _("Max upload speed"),
			NULL, 0.0, 4000000000.0, 5.0, _("KiB/s"));
}

void  ugtk_bandwidth_form_set (struct UgtkBandwidthForm* bwform, UgtkSetting* setting)
{
	gtk_spin_button_set_value (bwform->upload, setting->bandwidth.normal.upload);
	gtk_spin_button_set_value (bwform->download, setting->bandwidth.normal.download);
}

void  ugtk_bandwidth_form_get (struct UgtkBandwidthForm* bwform, UgtkSetting* setting)
{
	setting->bandwidth.normal.upload   = (guint) gtk_spin_button_get_value (bwform->upload);
	setting->bandwidth.normal.download = (guint) gtk_spin_button_get_value (bwform->download);
}

// ----------------------------------------------------------------------------
// UgtkCompletionForm
//
void  ugtk_completion_form_init (struct UgtkCompletionForm* csform)
{
	GtkListBox*  card;

	csform->self = form_new ();
	card = ugtk_card_new (GTK_BOX (csform->self), _("Completion Auto-Actions"),
			_("Commands for the action \"Custom\" in the Edit menu."));
	csform->command = ugtk_card_add_entry (card, _("Command"));
	csform->on_error = ugtk_card_add_entry (card, _("Command after an error"));
}

void  ugtk_completion_form_set (struct UgtkCompletionForm* csform, UgtkSetting* setting)
{
	if (setting->completion.command)
		gtk_editable_set_text (GTK_EDITABLE (csform->command), setting->completion.command);
	if (setting->completion.on_error)
		gtk_editable_set_text (GTK_EDITABLE (csform->on_error), setting->completion.on_error);
}

void  ugtk_completion_form_get (struct UgtkCompletionForm* csform, UgtkSetting* setting)
{
	const char*  string;

	ug_free (setting->completion.command);
	string = gtk_editable_get_text (GTK_EDITABLE (csform->command));
	setting->completion.command = (string[0]) ? ug_strdup (string) : NULL;

	ug_free (setting->completion.on_error);
	string = gtk_editable_get_text (GTK_EDITABLE (csform->on_error));
	setting->completion.on_error = (string[0]) ? ug_strdup (string) : NULL;
}

// ----------------------------------------------------------------------------
// UgtkAutoSaveForm
//
static void on_auto_save_changed (GObject* object, GParamSpec* pspec, struct UgtkAutoSaveForm* asform)
{
	ugtk_card_set_row_sensitive ((GtkWidget*) asform->interval_spin,
			gtk_switch_get_active (asform->enable));
}

void  ugtk_auto_save_form_init (struct UgtkAutoSaveForm* asform)
{
	GtkListBox*  card;

	asform->self = form_new ();
	card = ugtk_card_new (GTK_BOX (asform->self), _("Autosave"), NULL);
	asform->enable = ugtk_card_add_switch (card,
			_("_Save downloads and settings regularly"), NULL);
	asform->interval_spin = ugtk_card_add_spin (card, _("_Interval:"), NULL,
			1.0, 120.0, 1.0, _("minutes"));
	g_signal_connect (asform->enable, "notify::active",
			G_CALLBACK (on_auto_save_changed), asform);
}

void  ugtk_auto_save_form_set (struct UgtkAutoSaveForm* asform, UgtkSetting* setting)
{
	gtk_switch_set_active (asform->enable, setting->auto_save.enable);
	gtk_spin_button_set_value (asform->interval_spin, (gdouble) setting->auto_save.interval);
	on_auto_save_changed (NULL, NULL, asform);
}

void  ugtk_auto_save_form_get (struct UgtkAutoSaveForm* asform, UgtkSetting* setting)
{
	setting->auto_save.enable = gtk_switch_get_active (asform->enable);
	setting->auto_save.interval = gtk_spin_button_get_value_as_int (asform->interval_spin);
}

// ----------------------------------------------------------------------------
// UgtkUpdateForm
//
void  ugtk_update_form_init (struct UgtkUpdateForm* upform)
{
	GtkListBox*  card;

	upform->self = form_new ();
	card = ugtk_card_new (GTK_BOX (upform->self), _("Updates"), NULL);
	upform->enable = ugtk_card_add_switch (card,
			_("Check for new _versions"),
			_("Once a day. It sends no information about you or your computer"));
}

void  ugtk_update_form_set (struct UgtkUpdateForm* upform, UgtkSetting* setting)
{
	gtk_switch_set_active (upform->enable, setting->update.enable);
}

void  ugtk_update_form_get (struct UgtkUpdateForm* upform, UgtkSetting* setting)
{
	setting->update.enable = gtk_switch_get_active (upform->enable);
}

// ----------------------------------------------------------------------------
// UgtkCommandlineForm
//
void  ugtk_commandline_form_init (struct UgtkCommandlineForm* clform)
{
	GtkListBox*  card;

	clform->self = form_new ();
	card = ugtk_card_new (GTK_BOX (clform->self), _("Command line"), NULL);
	// --quiet
	clform->quiet = ugtk_card_add_switch (card, _("Add downloads without asking"),
			_("Same as '--quiet'"));
	// --category-index
	clform->index_spin = ugtk_card_add_spin (card, _("Default category index"),
			_("Adding to Nth category if no matched category."),
			0.0, 1000.0, 1.0, NULL);
}

void  ugtk_commandline_form_set (struct UgtkCommandlineForm* clform, UgtkSetting* setting)
{
	gtk_switch_set_active (clform->quiet, setting->commandline.quiet);
	gtk_spin_button_set_value (clform->index_spin, setting->commandline.nth_category);
}

void  ugtk_commandline_form_get (struct UgtkCommandlineForm* clform, UgtkSetting* setting)
{
	setting->commandline.quiet = gtk_switch_get_active (clform->quiet);
	setting->commandline.nth_category = gtk_spin_button_get_value_as_int (clform->index_spin);
}

// ----------------------------------------------------------------------------
// UgtkProgramForm
//
#ifdef _WIN32
// It is visible if the program was not found.
static GtkWidget* add_command (GtkListBox* card, const char* title, const char* command)
{
	GtkWidget*  label;

	label = gtk_label_new (command);
	gtk_label_set_selectable (GTK_LABEL (label), TRUE);
	ugtk_card_add (card, title, _("Run this command in a terminal"), label);
	return label;
}
#endif

static void on_program_selected (GObject* source, GAsyncResult* result, gpointer entry)
{
	GFile*  file;
	char*   path;

	file = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source), result, NULL);
	if (file) {
		path = g_file_get_path (file);
		if (path && gtk_widget_get_root (entry))
			gtk_editable_set_text (GTK_EDITABLE (entry), path);
		g_free (path);
		g_object_unref (file);
	}
	g_object_unref (entry);
}

static void on_select_program (GtkEntry* entry, GtkEntryIconPosition icon_pos, gpointer title)
{
	GtkFileDialog*  dialog;

	dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (dialog, title);
	gtk_file_dialog_open (dialog, GTK_WINDOW (gtk_widget_get_root (GTK_WIDGET (entry))),
			NULL, on_program_selected, g_object_ref (entry));
	g_object_unref (dialog);
}

static gboolean on_program_link (GtkLinkButton* button, gpointer data)
{
	return ugtk_launch_uri (gtk_link_button_get_uri (button));
}

static void program_form_init (struct UgtkProgramForm* pform, GtkListBox* card,
                               const char* name, const char* select_title,
                               const char* missing, const char* link_title,
                               const char* uri,
                               GCallback on_path_changed, gpointer data)
{
	GtkWidget*  box;
	GtkWidget*  widget;

	// Path
	pform->path = ugtk_card_add_entry (card, name);
	gtk_entry_set_icon_from_icon_name (pform->path,
			GTK_ENTRY_ICON_SECONDARY, "uget-open-symbolic");
	gtk_entry_set_icon_tooltip_text (pform->path,
			GTK_ENTRY_ICON_SECONDARY, select_title);
	g_signal_connect (pform->path, "icon-press",
			G_CALLBACK (on_select_program), (gpointer) select_title);
	g_signal_connect (pform->path, "changed", on_path_changed, data);

	// visible if the program was not found
	box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
	widget = gtk_label_new (missing);
	gtk_label_set_xalign (GTK_LABEL (widget), 0.0);
	gtk_label_set_wrap (GTK_LABEL (widget), TRUE);
	gtk_widget_set_hexpand (widget, TRUE);
	gtk_widget_add_css_class (widget, "uget-subtitle");
	pform->status = widget;
	gtk_box_append (GTK_BOX (box), widget);
	widget = gtk_link_button_new_with_label (uri, link_title);
	gtk_widget_set_valign (widget, GTK_ALIGN_CENTER);
	g_signal_connect (widget, "activate-link", G_CALLBACK (on_program_link), NULL);
	gtk_box_append (GTK_BOX (box), widget);
	ugtk_card_add_wide (card, box);
}

// program: path of the program or NULL if it was not found
static void program_form_show (struct UgtkProgramForm* pform, const char* program)
{
	// show what is used if the user did not set a path
	gtk_entry_set_placeholder_text (pform->path, program);
	ugtk_card_set_row_visible (pform->status, program == NULL);
}

// ----------------------------------------------------------------------------
// UgtkPluginForm
//
static void on_plugin_launch_changed (GObject* object, GParamSpec* pspec, struct UgtkPluginForm* psform)
{
	gtk_widget_set_visible (psform->local, gtk_switch_get_active (psform->launch));
}

static void on_aria2_path_changed (GtkEditable* editable, struct UgtkPluginForm* psform)
{
	char*  program;

	program = uget_find_program (gtk_editable_get_text (editable), UGTK_ARIA2_PATH);
	program_form_show (&psform->program, program);
#ifdef _WIN32
	ugtk_card_set_row_visible (psform->program.command, program == NULL);
#endif
	g_free (program);
}

void  ugtk_plugin_form_init (struct UgtkPluginForm* psform)
{
	const char*  orders[] = { "curl", "aria2", "curl + aria2", "aria2 + curl", NULL };
	GtkListBox*  card;
	GtkBox*      box;

	psform->self = form_new ();
	card = ugtk_card_new (GTK_BOX (psform->self), _("Plug-in"), NULL);
	psform->order = GTK_DROP_DOWN (gtk_drop_down_new_from_strings (orders));
	ugtk_card_add (card, _("Plug-in matching order:"),
			_("Torrents and Metalink files always use aria2"),
			(GtkWidget*) psform->order);

	box = GTK_BOX (psform->self);
	card = ugtk_card_new (box, _("Programs"), NULL);
#ifdef _WIN32
	psform->program.command = add_command (card, _("Install aria2"),
			UGTK_ARIA2_COMMAND);
#endif
	program_form_init (&psform->program, card, "aria2", _("Select aria2"),
			_("aria2 was not found. Torrents and Metalink files need it."),
			_("Get aria2"), UGTK_ARIA2_WEBSITE,
			G_CALLBACK (on_aria2_path_changed), psform);

	card = ugtk_card_new (box, _("Aria2 plug-in options"), NULL);
	psform->uri = ugtk_card_add_entry (card, _("URI"));
	psform->token = ugtk_card_add_entry (card, _("Secret token"));

	// Speed Limits
	card = ugtk_card_new (box, _("Global speed limit for aria2 only"), NULL);
	psform->download = ugtk_card_add_spin (card, _("Max download speed"),
			_("0 means no limit"), 0.0, 4000000000.0, 5.0, _("KiB/s"));
	psform->upload = ugtk_card_add_spin (card, _("Max upload speed"),
			NULL, 0.0, 4000000000.0, 5.0, _("KiB/s"));

	// aria2 works on local device
	card = ugtk_card_new (box, _("Launch aria2 on local device"), NULL);
	psform->launch = ugtk_card_add_switch (card, _("_Start aria2 automatically"), NULL);
	psform->shutdown = ugtk_card_add_switch (card, _("_Shutdown aria2 on exit"), NULL);
	card = ugtk_card_new (box, NULL, NULL);
	psform->local = (GtkWidget*) card;
	add_text_row (card, _("Arguments"),
			_("You must restart uGet after modifying it."),
			text_view_new (&psform->args_buffer, GTK_WRAP_WORD_CHAR));

	g_signal_connect (psform->launch, "notify::active",
			G_CALLBACK (on_plugin_launch_changed), psform);
	on_plugin_launch_changed (NULL, NULL, psform);
}

void  ugtk_plugin_form_set (struct UgtkPluginForm* psform, UgtkSetting* setting)
{
	gtk_drop_down_set_selected (psform->order, setting->plugin_order);

	gtk_switch_set_active (psform->launch, setting->aria2.launch);
	gtk_switch_set_active (psform->shutdown, setting->aria2.shutdown);

	if (setting->aria2.uri)
		gtk_editable_set_text (GTK_EDITABLE (psform->uri),  setting->aria2.uri);
	if (setting->aria2.token)
		gtk_editable_set_text (GTK_EDITABLE (psform->token),  setting->aria2.token);
	if (setting->aria2.path && strcmp (setting->aria2.path, UGTK_ARIA2_PATH) != 0)
		gtk_editable_set_text (GTK_EDITABLE (psform->program.path), setting->aria2.path);
	on_aria2_path_changed (GTK_EDITABLE (psform->program.path), psform);
//	if (setting->aria2.args)
//		gtk_entry_set_text (psform->args, setting->aria2.args);
	if (setting->aria2.args)
		gtk_text_buffer_set_text (psform->args_buffer, setting->aria2.args, -1);

	gtk_spin_button_set_value (psform->upload, setting->aria2.limit.upload);
	gtk_spin_button_set_value (psform->download, setting->aria2.limit.download);
}

void  ugtk_plugin_form_get (struct UgtkPluginForm* psform, UgtkSetting* setting)
{
	GtkTextIter  iter1;
	GtkTextIter  iter2;
	const char*  token;
	const char*  path;

	setting->plugin_order = gtk_drop_down_get_selected (psform->order);

	setting->aria2.launch = gtk_switch_get_active (psform->launch);
	setting->aria2.shutdown = gtk_switch_get_active (psform->shutdown);

	ug_free (setting->aria2.uri);
	ug_free (setting->aria2.token);
	ug_free (setting->aria2.path);
	ug_free (setting->aria2.args);
	setting->aria2.uri = (gchar*) ug_strdup (gtk_editable_get_text (GTK_EDITABLE (psform->uri)));
	token = gtk_editable_get_text (GTK_EDITABLE (psform->token));
	if (token[0] == 0)
		setting->aria2.token = NULL;
	else
		setting->aria2.token = (gchar*) ug_strdup (token);
	path = gtk_editable_get_text (GTK_EDITABLE (psform->program.path));
	setting->aria2.path = (gchar*) ug_strdup (path[0] ? path : UGTK_ARIA2_PATH);
//	setting->aria2.args = ug_strdup (gtk_entry_get_text (psform->args));
	gtk_text_buffer_get_start_iter (psform->args_buffer, &iter1);
	gtk_text_buffer_get_end_iter (psform->args_buffer, &iter2);
	setting->aria2.args = gtk_text_buffer_get_text (psform->args_buffer, &iter1, &iter2, FALSE);
	ug_str_remove_crlf (setting->aria2.args, setting->aria2.args);

	setting->aria2.limit.upload   = (guint) gtk_spin_button_get_value (psform->upload);
	setting->aria2.limit.download = (guint) gtk_spin_button_get_value (psform->download);
}

// ----------------------------------------------------------------------------
// UgtkResolverForm

static const int resolver_heights[] = { 0, 2160, 1440, 1080, 720, 480, 360, 240 };
static const int n_resolver_heights = sizeof (resolver_heights) / sizeof (int);

static const char* const resolver_exts[] = { "", "mp4", "webm", "mkv", NULL };

static int height_to_index (int height)
{
	int i;
	for (i = 0; i < n_resolver_heights; i++)
		if (resolver_heights[i] == height)
			return i;
	return 0;  // Best
}

static int ext_to_index (const char* ext)
{
	int i;
	if (ext == NULL || ext[0] == 0)
		return 0;
	for (i = 1; resolver_exts[i] != NULL; i++)
		if (strcmp (resolver_exts[i], ext) == 0)
			return i;
	return 0;
}

static void on_resolver_enable_changed (GObject* object, GParamSpec* pspec, struct UgtkResolverForm* rform)
{
	gboolean on = gtk_switch_get_active (rform->enable);

	ugtk_card_set_row_sensitive ((GtkWidget*) rform->max_height, on);
	ugtk_card_set_row_sensitive ((GtkWidget*) rform->preferred_ext, on);
	ugtk_card_set_row_sensitive ((GtkWidget*) rform->auto_pick, on);
	ugtk_card_set_row_sensitive ((GtkWidget*) rform->ytdlp.path, on);
	ugtk_card_set_row_sensitive ((GtkWidget*) rform->ffmpeg.path, on);
}

static void resolver_refresh_status (struct UgtkResolverForm* rform)
{
	uget_resolver_invalidate ();
	program_form_show (&rform->ytdlp, uget_resolver_get_program ());
	program_form_show (&rform->ffmpeg, uget_resolver_get_ffmpeg ());
#ifdef _WIN32
	ugtk_card_set_row_visible (rform->ytdlp.command,
			uget_resolver_get_program () == NULL || uget_resolver_get_ffmpeg () == NULL);
#endif
}

static void on_resolver_path_changed (GtkEditable* editable, struct UgtkResolverForm* rform)
{
	const char*  path = gtk_editable_get_text (editable);

	if ((GtkEntry*) editable == rform->ffmpeg.path)
		uget_resolver_set_ffmpeg_path (path);
	else
		uget_resolver_set_path (path);
	resolver_refresh_status (rform);
}

void  ugtk_resolver_form_init (struct UgtkResolverForm* rform)
{
	const char*  heights[] = { _("Best"), "2160p", "1440p", "1080p", "720p",
			"480p", "360p", "240p", NULL };
	const char*  exts[] = { _("Best"), "mp4", "webm", "mkv", NULL };
	GtkListBox*  card;
	GtkBox*      box;

	rform->self = form_new ();
	box = GTK_BOX (rform->self);

	card = ugtk_card_new (box, _("Media"), NULL);
	rform->enable = ugtk_card_add_switch (card,
			_("_Find videos in web pages"),
			_("The magnifier in the link field of a new download lists the available formats"));
	g_signal_connect (rform->enable, "notify::active",
			G_CALLBACK (on_resolver_enable_changed), rform);

	card = ugtk_card_new (box, _("Format"), NULL);
	rform->auto_pick = ugtk_card_add_switch (card,
			_("_Choose the best format automatically"),
			_("Applies to pasted links"));
	rform->max_height = GTK_DROP_DOWN (gtk_drop_down_new_from_strings (heights));
	ugtk_card_add (card, _("Max resolution:"), NULL, (GtkWidget*) rform->max_height);
	rform->preferred_ext = GTK_DROP_DOWN (gtk_drop_down_new_from_strings (exts));
	ugtk_card_add (card, _("Preferred container:"), NULL, (GtkWidget*) rform->preferred_ext);

	// Programs
	card = ugtk_card_new (box, _("Programs"), NULL);
#ifdef _WIN32
	rform->ytdlp.command = add_command (card, _("Install both programs"),
			UGTK_YTDLP_COMMAND);
#endif
	program_form_init (&rform->ytdlp, card, "yt-dlp", _("Select yt-dlp"),
			_("yt-dlp was not found. Install it or set its path above."),
			_("Get yt-dlp"), UGTK_RESOLVER_URI,
			G_CALLBACK (on_resolver_path_changed), rform);
	program_form_init (&rform->ffmpeg, card, "ffmpeg", _("Select ffmpeg"),
			_("ffmpeg was not found. Videos in high quality need it."),
			_("Get ffmpeg"), UGTK_FFMPEG_URI,
			G_CALLBACK (on_resolver_path_changed), rform);
}

void  ugtk_resolver_form_set (struct UgtkResolverForm* rform, UgtkSetting* setting)
{
	gtk_switch_set_active (rform->enable, setting->resolver.enable);
	gtk_drop_down_set_selected (rform->max_height,
			height_to_index (setting->resolver.max_height));
	gtk_drop_down_set_selected (rform->preferred_ext,
			ext_to_index (setting->resolver.preferred_ext));
	gtk_switch_set_active (rform->auto_pick, setting->resolver.auto_pick);
	gtk_editable_set_text (GTK_EDITABLE (rform->ytdlp.path),
			setting->resolver.path ? setting->resolver.path : "");
	gtk_editable_set_text (GTK_EDITABLE (rform->ffmpeg.path),
			setting->resolver.ffmpeg_path ? setting->resolver.ffmpeg_path : "");

	// Propagate enable state to option widgets
	on_resolver_enable_changed (NULL, NULL, rform);
	resolver_refresh_status (rform);
}

void  ugtk_resolver_form_get (struct UgtkResolverForm* rform, UgtkSetting* setting)
{
	int idx;
	const char* text;

	setting->resolver.enable = gtk_switch_get_active (rform->enable);

	idx = (int) gtk_drop_down_get_selected (rform->max_height);
	if (idx < 0 || idx >= n_resolver_heights)
		idx = 0;
	setting->resolver.max_height = resolver_heights[idx];

	idx = (int) gtk_drop_down_get_selected (rform->preferred_ext);
	ug_free (setting->resolver.preferred_ext);
	if (idx > 0 && resolver_exts[idx])
		setting->resolver.preferred_ext = ug_strdup (resolver_exts[idx]);
	else
		setting->resolver.preferred_ext = NULL;

	setting->resolver.auto_pick = gtk_switch_get_active (rform->auto_pick);

	text = gtk_editable_get_text (GTK_EDITABLE (rform->ytdlp.path));
	ug_free (setting->resolver.path);
	setting->resolver.path = (text && text[0]) ? ug_strdup (text) : NULL;

	text = gtk_editable_get_text (GTK_EDITABLE (rform->ffmpeg.path));
	ug_free (setting->resolver.ffmpeg_path);
	setting->resolver.ffmpeg_path = (text && text[0]) ? ug_strdup (text) : NULL;

	uget_resolver_set_path (setting->resolver.path);
	uget_resolver_set_ffmpeg_path (setting->resolver.ffmpeg_path);
}

