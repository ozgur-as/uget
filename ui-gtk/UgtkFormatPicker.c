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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n.h>

#include <UgString.h>
#include <UgtkFormatPicker.h>
#include <UgtkUtil.h>
#include <UgtkCard.h>

// It is selected if the user did not set a limit, higher quality is very large.
#define DEFAULT_MAX_HEIGHT    1080

typedef struct {
	GtkWidget*  page;
	GArray*     choices;       // UgetFormatChoice
	GPtrArray*  buttons;       // GtkCheckButton for each choice
	int         selected;      // index of choices or -1
} FormatPage;

typedef struct {
	GtkWindow*                self;
	GtkStack*                 stack;
	GtkWidget*                toggle;
	FormatPage                simple;
	FormatPage                all;
	UgetResolverResult*       result;
	int                       max_height;
	UgtkFormatPickerCallback  callback;
	void*                     user_data;
} FormatPicker;

// ----------------------------------------------------------------------------
// Format presentation helpers

static const char*  get_codec_name (const char* codec)
{
	static const struct {
		const char*  prefix;
		const char*  name;
	} names[] = {
		{"avc", "H.264"}, {"h264", "H.264"}, {"hev", "H.265"}, {"hvc", "H.265"},
		{"h265", "H.265"}, {"av01", "AV1"}, {"vp09", "VP9"}, {"vp9", "VP9"},
		{"vp8", "VP8"}, {"mp4a", "AAC"}, {"aac", "AAC"}, {"opus", "Opus"},
		{"mp3", "MP3"}, {"vorbis", "Vorbis"}, {"flac", "FLAC"},
		{"ac-3", "AC-3"}, {"ec-3", "E-AC-3"},
	};
	guint  i;

	for (i = 0; codec && i < G_N_ELEMENTS (names); i++) {
		if (g_str_has_prefix (codec, names[i].prefix))
			return names[i].name;
	}
	return NULL;
}

static const char*  get_quality_name (int quality)
{
	switch (quality) {
	case 4320:  return "8K";
	case 2160:  return "4K";
	case 1080:  return "Full HD";
	case 720:   return "HD";
	default:    return NULL;
	}
}

static void  append_text (GString* string, const char* text)
{
	if (text == NULL || text[0] == 0)
		return;
	if (string->len)
		g_string_append (string, " · ");
	g_string_append (string, text);
}

static void  append_fps (GString* string, UgetFormat* video)
{
	char*  text;

	if (video->fps <= 30)
		return;
	text = g_strdup_printf ("%d fps", video->fps);
	append_text (string, text);
	g_free (text);
}

// The returned string must be freed by g_free().
static char*  get_title (const UgetFormatChoice* choice)
{
	UgetFormat*  format;

	if (choice->video && choice->quality > 0)
		return g_strdup_printf ("%dp", choice->quality);
	format = choice->video ? choice->video : choice->audio;
	return g_ascii_strup (format->ext ? format->ext : "?", -1);
}

// The returned string must be freed by g_free().
static char*  get_description (const UgetFormatChoice* choice, gboolean detail)
{
	GString*     string;
	UgetFormat*  format;
	char*        text;

	string = g_string_new (NULL);
	if (!detail) {
		if (choice->video) {
			append_text (string, get_quality_name (choice->quality));
			append_fps (string, choice->video);
		}
		else
			append_text (string, _("Best quality"));
		return g_string_free (string, FALSE);
	}

	format = choice->video ? choice->video : choice->audio;
	if (choice->video) {
		append_fps (string, format);
		if (format->ext && choice->quality > 0) {
			text = g_ascii_strup (format->ext, -1);
			append_text (string, text);
			g_free (text);
		}
		append_text (string, get_codec_name (format->vcodec));
		if (format->range && strcmp (format->range, "SDR") != 0)
			append_text (string, format->range);
	}
	else {
		append_text (string, get_codec_name (format->acodec));
		if (format->tbr > 0) {
			text = g_strdup_printf ("%d kbps", format->tbr);
			append_text (string, text);
			g_free (text);
		}
		if (format->channels == 6)
			append_text (string, "5.1");
		append_text (string, format->language);
		if (format->note && strstr (format->note, "DRC"))
			append_text (string, "DRC");
	}
	if (format->protocol && g_str_has_prefix (format->protocol, "m3u8"))
		append_text (string, "HLS");
	return g_string_free (string, FALSE);
}

// The returned string must be freed by g_free().
static char*  get_size (const UgetFormatChoice* choice)
{
	const char*  prefix = choice->estimated ? "≈ " : "";
	double       mib = choice->size / (1024.0 * 1024.0);

	if (choice->size <= 0)
		return g_strdup ("");
	if (mib >= 1024.0)
		return g_strdup_printf ("%s%.2f GiB", prefix, mib / 1024.0);
	return g_strdup_printf ("%s%.*f MiB", prefix, mib < 10.0 ? 1 : 0, mib);
}

// The returned string must be freed by g_free().
static char*  get_source (UgetResolverResult* result)
{
	GString*  string;
	char*     text;
	int       seconds = result->duration;

	string = g_string_new (NULL);
	if (seconds >= 3600) {
		text = g_strdup_printf ("%d:%02d:%02d", seconds / 3600,
				seconds / 60 % 60, seconds % 60);
	}
	else
		text = g_strdup_printf ("%d:%02d", seconds / 60, seconds % 60);
	if (seconds > 0)
		append_text (string, text);
	g_free (text);
	append_text (string, result->domain);
	return g_string_free (string, FALSE);
}

// ----------------------------------------------------------------------------
// Picker lifecycle

static FormatPage*  get_visible_page (FormatPicker* picker)
{
	if (picker->all.page &&
	    gtk_stack_get_visible_child (picker->stack) == picker->all.page)
		return &picker->all;
	return &picker->simple;
}

static void picker_finish (FormatPicker* picker, gboolean accepted)
{
	const UgetFormatChoice* choice = NULL;
	FormatPage*  page;

	page = get_visible_page (picker);
	if (accepted && page->selected >= 0)
		choice = &g_array_index (page->choices, UgetFormatChoice, page->selected);

	gtk_window_destroy (picker->self);
	if (picker->callback)
		picker->callback (choice, picker->user_data);

	g_array_unref (picker->simple.choices);
	g_array_unref (picker->all.choices);
	g_ptr_array_unref (picker->simple.buttons);
	g_ptr_array_unref (picker->all.buttons);
	g_free (picker);
}

static void on_ok_clicked (GtkButton* button, FormatPicker* picker)
{
	picker_finish (picker, TRUE);
}

static void on_cancel_clicked (GtkButton* button, FormatPicker* picker)
{
	picker_finish (picker, FALSE);
}

static gboolean on_close_request (GtkWindow* window, FormatPicker* picker)
{
	picker_finish (picker, FALSE);
	return TRUE;
}

// Enter accepts, GtkCheckButton uses it like the space key. GtkListBox uses
// the arrow keys for its rows, move to the other button here.
static gboolean on_key_pressed (GtkEventControllerKey* controller, guint keyval,
                                guint keycode, GdkModifierType state,
                                FormatPicker* picker)
{
	FormatPage*  page;
	GtkWidget*   button;
	int          index;

	if (!GTK_IS_CHECK_BUTTON (gtk_window_get_focus (picker->self)))
		return FALSE;

	page = get_visible_page (picker);
	index = page->selected;
	switch (keyval) {
	case GDK_KEY_Return:
	case GDK_KEY_KP_Enter:
		picker_finish (picker, TRUE);
		return TRUE;

	case GDK_KEY_Up:
	case GDK_KEY_KP_Up:
		index--;
		break;

	case GDK_KEY_Down:
	case GDK_KEY_KP_Down:
		index++;
		break;

	default:
		return FALSE;
	}

	if (index >= 0 && index < (int) page->buttons->len) {
		button = g_ptr_array_index (page->buttons, index);
		gtk_check_button_set_active (GTK_CHECK_BUTTON (button), TRUE);
		gtk_widget_grab_focus (button);
	}
	return TRUE;
}

static void on_toggled (GtkCheckButton* button, FormatPage* page)
{
	if (gtk_check_button_get_active (button)) {
		page->selected = GPOINTER_TO_INT (
				g_object_get_data (G_OBJECT (button), "uget-index"));
	}
}

// ----------------------------------------------------------------------------
// Pages

static GtkWidget*  add_label (GtkWidget* box, const char* text, const char* css)
{
	GtkWidget*  label;

	label = gtk_label_new (text);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_widget_set_valign (label, GTK_ALIGN_CENTER);
	if (css)
		gtk_widget_add_css_class (label, css);
	gtk_box_append (GTK_BOX (box), label);
	return label;
}

static GtkWidget*  add_choice (GtkListBox* card, const UgetFormatChoice* choice,
                               gboolean detail, gboolean recommended)
{
	GtkWidget*  box;
	GtkWidget*  check;
	GtkWidget*  label;
	GtkWidget*  row;
	char*       title;
	char*       description;
	char*       size;
	char*       text;

	title = get_title (choice);
	description = get_description (choice, detail);
	size = get_size (choice);

	box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
	check = gtk_check_button_new ();
	gtk_widget_set_valign (check, GTK_ALIGN_CENTER);
	text = g_strdup_printf ("%s %s %s", title, description, size);
	gtk_accessible_update_property (GTK_ACCESSIBLE (check),
			GTK_ACCESSIBLE_PROPERTY_LABEL, text, -1);
	g_free (text);
	gtk_box_append (GTK_BOX (box), check);

	label = add_label (box, title, NULL);
	gtk_label_set_width_chars (GTK_LABEL (label), 6);
	label = add_label (box, description, "uget-subtitle");
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
	if (recommended)
		add_label (box, _("Recommended"), "uget-tag");
	label = add_label (box, size, "uget-value");
	gtk_widget_add_css_class (label, "uget-number");
	gtk_widget_set_hexpand (label, TRUE);
	gtk_label_set_xalign (GTK_LABEL (label), 1.0);
	g_free (title);
	g_free (description);
	g_free (size);

	row = ugtk_card_add_wide (card, box);
	gtk_list_box_row_set_activatable (GTK_LIST_BOX_ROW (row), TRUE);
	g_object_set_data (G_OBJECT (row), "uget-widget", check);
	return check;
}

static void  add_page (FormatPicker* picker, FormatPage* page)
{
	UgetFormatChoice*  choice;
	GtkBox*      box;
	GtkListBox*  video = NULL;
	GtkListBox*  audio = NULL;
	GtkWidget*   check;
	gboolean     detail = page == &picker->all;
	gboolean     recommended;
	guint        i;

	page->page = ugtk_card_page_new (&box);
	for (i = 0; i < page->choices->len; i++) {
		choice = &g_array_index (page->choices, UgetFormatChoice, i);
		if (choice->video && video == NULL)
			video = ugtk_card_new (box, _("Video"), NULL);
		if (choice->video == NULL && audio == NULL)
			audio = ugtk_card_new (box, _("Sound only"), NULL);
		recommended = !detail && choice->video && (int) i == page->selected &&
				page->choices->len > 1;
		check = add_choice (choice->video ? video : audio, choice, detail,
				recommended);
		g_object_set_data (G_OBJECT (check), "uget-index", GINT_TO_POINTER (i));
		if (i > 0) {
			gtk_check_button_set_group (GTK_CHECK_BUTTON (check),
					g_ptr_array_index (page->buttons, 0));
		}
		g_ptr_array_add (page->buttons, check);
		if ((int) i == page->selected)
			gtk_check_button_set_active (GTK_CHECK_BUTTON (check), TRUE);
		g_signal_connect (check, "toggled", G_CALLBACK (on_toggled), page);
	}
	gtk_stack_add_child (picker->stack, page->page);
}

// The page has no size in the first frame and can't scroll to the button.
static gboolean on_tick (GtkWidget* check, GdkFrameClock* clock, gpointer data)
{
	if (gtk_widget_get_height (check) == 0)
		return G_SOURCE_CONTINUE;
	gtk_widget_grab_focus (check);
	return G_SOURCE_REMOVE;
}

static void  show_page (FormatPicker* picker, FormatPage* page)
{
	GtkWidget*  check;

	gtk_stack_set_visible_child (picker->stack, page->page);
	gtk_button_set_label (GTK_BUTTON (picker->toggle),
			page == &picker->all ? _("Fewer formats") : _("All formats"));
	if (page->selected >= 0) {
		check = g_ptr_array_index (page->buttons, page->selected);
		gtk_widget_add_tick_callback (check, on_tick, NULL, NULL);
	}
}

static void on_toggle_clicked (GtkButton* button, FormatPicker* picker)
{
	UgetFormatChoice*  current;
	UgetFormatChoice*  choice;
	guint  i;

	if (get_visible_page (picker) == &picker->all) {
		show_page (picker, &picker->simple);
		return;
	}

	if (picker->all.page == NULL) {
		// select the same format
		current = &g_array_index (picker->simple.choices, UgetFormatChoice,
				picker->simple.selected);
		for (i = 0; i < picker->all.choices->len; i++) {
			choice = &g_array_index (picker->all.choices, UgetFormatChoice, i);
			if (choice->video == current->video &&
			    (choice->video || choice->audio == current->audio))
				picker->all.selected = (int) i;
		}
		add_page (picker, &picker->all);
		gtk_scrolled_window_set_min_content_height (
				GTK_SCROLLED_WINDOW (picker->all.page), 300);
	}
	show_page (picker, &picker->all);
}

// ----------------------------------------------------------------------------
// Public entry point

GtkWindow* ugtk_format_picker_show (GtkWindow*               parent,
                                    UgetResolverResult*      result,
                                    int                      max_height,
                                    const char*              preferred_ext,
                                    UgtkFormatPickerCallback callback,
                                    void*                    user_data)
{
	FormatPicker*        picker;
	GtkEventController*  controller;
	GtkWidget*  outer;
	GtkWidget*  vbox;
	GtkWidget*  label;
	GtkWidget*  button_box;
	GtkWidget*  button;
	char*       source;

	picker = g_new0 (FormatPicker, 1);
	picker->result = result;
	picker->callback = callback;
	picker->user_data = user_data;
	picker->simple.choices = uget_resolver_result_get_choices (result,
			preferred_ext, FALSE);
	picker->simple.selected = uget_format_choices_find (picker->simple.choices,
			max_height > 0 ? max_height : DEFAULT_MAX_HEIGHT);
	picker->all.choices = uget_resolver_result_get_choices (result,
			preferred_ext, TRUE);
	picker->all.selected = -1;
	picker->simple.buttons = g_ptr_array_new ();
	picker->all.buttons = g_ptr_array_new ();

	// Window
	picker->self = GTK_WINDOW (gtk_window_new ());
	gtk_window_set_title (picker->self, _("Select quality"));
	gtk_window_set_default_size (picker->self, 480, -1);
	gtk_window_set_modal (picker->self, TRUE);
	ugtk_window_close_on_escape (picker->self);
	if (parent)
		gtk_window_set_transient_for (picker->self, parent);
	g_signal_connect (picker->self, "close-request",
			G_CALLBACK (on_close_request), picker);
	controller = gtk_event_controller_key_new ();
	gtk_event_controller_set_propagation_phase (controller, GTK_PHASE_CAPTURE);
	g_signal_connect (controller, "key-pressed",
			G_CALLBACK (on_key_pressed), picker);
	gtk_widget_add_controller (GTK_WIDGET (picker->self), controller);

	outer = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child (picker->self, outer);

	// Title of the video
	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_add_css_class (vbox, "uget-picker-title");
	gtk_box_append (GTK_BOX (outer), vbox);
	if (result->title) {
		label = add_label (vbox, result->title, "uget-video-title");
		gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
		gtk_widget_set_tooltip_text (label, result->title);
	}
	source = get_source (result);
	if (source[0])
		add_label (vbox, source, "uget-subtitle");
	g_free (source);

	picker->stack = ugtk_card_stack_new ();
	gtk_stack_set_vhomogeneous (picker->stack, FALSE);
	gtk_box_append (GTK_BOX (outer), GTK_WIDGET (picker->stack));

	// Button row
	button_box = (GtkWidget*) ugtk_dialog_button_box_new ();
	gtk_widget_set_halign (button_box, GTK_ALIGN_FILL);
	gtk_box_append (GTK_BOX (outer), button_box);

	picker->toggle = gtk_button_new_with_label ("");
	gtk_button_set_has_frame (GTK_BUTTON (picker->toggle), FALSE);
	gtk_widget_set_halign (picker->toggle, GTK_ALIGN_START);
	gtk_widget_set_hexpand (picker->toggle, TRUE);
	gtk_box_append (GTK_BOX (button_box), picker->toggle);
	g_signal_connect (picker->toggle, "clicked",
			G_CALLBACK (on_toggle_clicked), picker);

	button = gtk_button_new_with_mnemonic (_("_Cancel"));
	gtk_box_append (GTK_BOX (button_box), button);
	g_signal_connect (button, "clicked", G_CALLBACK (on_cancel_clicked), picker);

	button = gtk_button_new_with_mnemonic (_("_OK"));
	gtk_widget_add_css_class (button, "suggested-action");
	gtk_widget_set_sensitive (button, picker->simple.selected >= 0);
	gtk_box_append (GTK_BOX (button_box), button);
	g_signal_connect (button, "clicked", G_CALLBACK (on_ok_clicked), picker);
	gtk_window_set_default_widget (picker->self, button);

	add_page (picker, &picker->simple);
	show_page (picker, &picker->simple);
	// opacity keeps the place of the button
	if (picker->all.choices->len <= picker->simple.choices->len) {
		gtk_widget_set_opacity (picker->toggle, 0.0);
		gtk_widget_set_sensitive (picker->toggle, FALSE);
	}

	gtk_window_present (picker->self);
	return picker->self;
}
