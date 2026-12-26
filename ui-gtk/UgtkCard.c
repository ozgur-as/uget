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

#include <string.h>
#include <UgtkCard.h>

// "Host:" -> "Host", string must be freed by g_free()
static char*  remove_colon (const char* title)
{
	char*   string;
	gsize   length;

	string = g_strdup (title);
	g_strchomp (string);
	length = strlen (string);
	if (g_str_has_suffix (string, ":"))
		string[length - 1] = 0;
	else if (g_str_has_suffix (string, "\xEF\xBC\x9A"))    // U+FF1A
		string[length - 3] = 0;
	return g_strchomp (string);
}

static void  on_row_activated (GtkListBox* card, GtkListBoxRow* row, gpointer data)
{
	GtkWidget*  widget;

	widget = g_object_get_data (G_OBJECT (row), "uget-widget");
	if (GTK_IS_SWITCH (widget) && gtk_widget_is_sensitive (widget))
		gtk_switch_set_active (GTK_SWITCH (widget),
				!gtk_switch_get_active (GTK_SWITCH (widget)));
	else if (widget) {
		gtk_widget_grab_focus (widget);
		if (GTK_IS_CHECK_BUTTON (widget))
			gtk_check_button_set_active (GTK_CHECK_BUTTON (widget), TRUE);
	}
}

GtkWidget*  ugtk_card_page_new (GtkBox** page)
{
	GtkWidget*  scrolled;
	GtkWidget*  box;

	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class (box, "uget-page");
	*page = GTK_BOX (box);

	scrolled = gtk_scrolled_window_new ();
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
			GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_propagate_natural_height (
			GTK_SCROLLED_WINDOW (scrolled), TRUE);
	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled), box);
	gtk_widget_set_hexpand (scrolled, TRUE);
	gtk_widget_set_vexpand (scrolled, TRUE);
	return scrolled;
}

static void  on_page_changed (GtkStack* stack, GParamSpec* pspec, gpointer data)
{
	// GTK only redraws the differences and leaves some pixels of the previous
	// heading. Both backgrounds look the same, but GTK redraws all.
	if (gtk_widget_has_css_class (GTK_WIDGET (stack), "uget-redraw"))
		gtk_widget_remove_css_class (GTK_WIDGET (stack), "uget-redraw");
	else
		gtk_widget_add_css_class (GTK_WIDGET (stack), "uget-redraw");
}

GtkStack*   ugtk_card_stack_new (void)
{
	GtkWidget*  stack;

	stack = gtk_stack_new ();
	gtk_widget_add_css_class (stack, "uget-stack");
	g_signal_connect (stack, "notify::visible-child",
			G_CALLBACK (on_page_changed), NULL);
	return GTK_STACK (stack);
}

GtkListBox* ugtk_card_new (GtkBox* page, const char* heading,
                           const char* description)
{
	GtkWidget*     card;
	GtkWidget*     label;
	GtkSizeGroup*  group;

	if (heading) {
		label = gtk_label_new (heading);
		gtk_label_set_xalign (GTK_LABEL (label), 0.0);
		gtk_widget_add_css_class (label, "uget-heading");
		gtk_box_append (page, label);
	}
	if (description) {
		label = gtk_label_new (description);
		gtk_label_set_xalign (GTK_LABEL (label), 0.0);
		gtk_label_set_wrap (GTK_LABEL (label), TRUE);
		gtk_widget_add_css_class (label, "uget-description");
		gtk_box_append (page, label);
	}

	card = gtk_list_box_new ();
	gtk_list_box_set_selection_mode (GTK_LIST_BOX (card), GTK_SELECTION_NONE);
	gtk_widget_add_css_class (card, "uget-card");
	g_signal_connect (card, "row-activated", G_CALLBACK (on_row_activated), NULL);
	gtk_box_append (page, card);

	// titles of entries have the same width
	group = gtk_size_group_new (GTK_SIZE_GROUP_HORIZONTAL);
	g_object_set_data_full (G_OBJECT (card), "uget-group", group, g_object_unref);
	return GTK_LIST_BOX (card);
}

GtkWidget*  ugtk_card_insert (GtkListBox* card, int position, const char* title,
                              const char* subtitle, GtkWidget* widget)
{
	GtkWidget*  row;
	GtkWidget*  hbox;
	GtkWidget*  vbox;
	GtkWidget*  label;
	char*       string;
	gboolean    expand;

	hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_add_css_class (hbox, "uget-row");

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_valign (vbox, GTK_ALIGN_CENTER);
	gtk_box_append (GTK_BOX (hbox), vbox);
	string = remove_colon (title);
	label = gtk_label_new_with_mnemonic (string);
	g_free (string);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_mnemonic_widget (GTK_LABEL (label), widget);
	gtk_box_append (GTK_BOX (vbox), label);
	if (subtitle) {
		label = gtk_label_new (subtitle);
		gtk_label_set_xalign (GTK_LABEL (label), 0.0);
		gtk_label_set_wrap (GTK_LABEL (label), TRUE);
		gtk_widget_add_css_class (label, "uget-subtitle");
		gtk_box_append (GTK_BOX (vbox), label);
	}

	expand = GTK_IS_ENTRY (widget);
	gtk_widget_set_hexpand (vbox, !expand);
	gtk_widget_set_hexpand (widget, expand);
	gtk_widget_set_valign (widget, GTK_ALIGN_CENTER);
	if (expand) {
		gtk_size_group_add_widget (g_object_get_data (G_OBJECT (card), "uget-group"),
				vbox);
	}
	gtk_box_append (GTK_BOX (hbox), widget);

	row = gtk_list_box_row_new ();
	gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), hbox);
	gtk_list_box_row_set_activatable (GTK_LIST_BOX_ROW (row), GTK_IS_SWITCH (widget));
	// focus goes to the widget
	gtk_widget_set_focusable (row, FALSE);
	g_object_set_data (G_OBJECT (row), "uget-widget", widget);
	gtk_list_box_insert (card, row, position);
	return row;
}

GtkWidget*  ugtk_card_add (GtkListBox* card, const char* title,
                           const char* subtitle, GtkWidget* widget)
{
	return ugtk_card_insert (card, -1, title, subtitle, widget);
}

GtkWidget*  ugtk_card_add_wide (GtkListBox* card, GtkWidget* widget)
{
	GtkWidget*  row;

	gtk_widget_add_css_class (widget, "uget-row");
	row = gtk_list_box_row_new ();
	gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), widget);
	gtk_list_box_row_set_activatable (GTK_LIST_BOX_ROW (row), FALSE);
	gtk_widget_set_focusable (row, FALSE);
	gtk_list_box_append (card, row);
	return row;
}

GtkSwitch*  ugtk_card_add_switch (GtkListBox* card, const char* title,
                                  const char* subtitle)
{
	GtkWidget*  widget;

	widget = gtk_switch_new ();
	ugtk_card_add (card, title, subtitle, widget);
	return GTK_SWITCH (widget);
}

GtkEntry*  ugtk_card_add_entry (GtkListBox* card, const char* title)
{
	GtkWidget*  widget;

	widget = gtk_entry_new ();
	gtk_entry_set_activates_default (GTK_ENTRY (widget), TRUE);
	ugtk_card_add (card, title, NULL, widget);
	return GTK_ENTRY (widget);
}

GtkEntry*  ugtk_card_add_password (GtkListBox* card, const char* title)
{
	GtkEntry*  entry;

	entry = ugtk_card_add_entry (card, title);
	gtk_entry_set_visibility (entry, FALSE);
	gtk_entry_set_input_purpose (entry, GTK_INPUT_PURPOSE_PASSWORD);
	return entry;
}

GtkSpinButton*  ugtk_card_add_spin (GtkListBox* card, const char* title,
                                    const char* subtitle,
                                    double min, double max, double step,
                                    const char* unit)
{
	GtkWidget*  spin;
	GtkWidget*  hbox;
	GtkWidget*  label;
	GtkWidget*  row;

	spin = gtk_spin_button_new_with_range (min, max, step);
	gtk_spin_button_set_activates_default (GTK_SPIN_BUTTON (spin), TRUE);
	gtk_editable_set_width_chars (GTK_EDITABLE (spin), 6);
	gtk_editable_set_max_width_chars (GTK_EDITABLE (spin), 10);
	if (unit == NULL) {
		ugtk_card_add (card, title, subtitle, spin);
		return GTK_SPIN_BUTTON (spin);
	}

	hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
	label = gtk_label_new (unit);
	gtk_widget_add_css_class (label, "uget-unit");
	gtk_box_append (GTK_BOX (hbox), label);
	gtk_box_append (GTK_BOX (hbox), spin);
	row = ugtk_card_add (card, title, subtitle, hbox);
	g_object_set_data (G_OBJECT (row), "uget-widget", spin);
	return GTK_SPIN_BUTTON (spin);
}

void  ugtk_card_set_row_visible (GtkWidget* widget, gboolean visible)
{
	widget = gtk_widget_get_ancestor (widget, GTK_TYPE_LIST_BOX_ROW);
	if (widget)
		gtk_widget_set_visible (widget, visible);
}

void  ugtk_card_set_row_sensitive (GtkWidget* widget, gboolean sensitive)
{
	widget = gtk_widget_get_ancestor (widget, GTK_TYPE_LIST_BOX_ROW);
	if (widget)
		gtk_widget_set_sensitive (widget, sensitive);
}

GtkBox*  ugtk_dialog_button_box_new (void)
{
	GtkWidget*  box;

	box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_halign (box, GTK_ALIGN_END);
	gtk_widget_add_css_class (box, "uget-buttons");
	return GTK_BOX (box);
}
