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

#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <UgArray.h>
#include <UgString.h>
#include <UgtkCategoryForm.h>

#include <UgtkCard.h>

#include <glib/gi18n.h>

static gchar* string_from_ug_array (UgArrayStr* uarray);
static void   string_to_ug_array (const gchar* string, UgArrayStr* uarray);

void  ugtk_category_form_init (UgtkCategoryForm* cform)
{
	GtkListBox*  card;
	GtkBox*      page;

	cform->self = ugtk_card_page_new (&page);
	card = ugtk_card_new (page, NULL, NULL);
	cform->name_entry = (GtkWidget*) ugtk_card_add_entry (card, _("Category _name:"));

	// ------------------------------------------------------------------------
	// Capacity
	card = ugtk_card_new (page, _("Limits"), NULL);
	cform->spin_active = (GtkWidget*) ugtk_card_add_spin (card,
			_("Active _downloads:"), _("Others wait in the queue"),
			1.0, 20.0, 1.0, NULL);
	cform->spin_finished = (GtkWidget*) ugtk_card_add_spin (card,
			_("Capacity of Finished:"), _("The oldest ones are removed from the list"),
			0.0, 99999.0, 1.0, NULL);
	cform->spin_recycled = (GtkWidget*) ugtk_card_add_spin (card,
			_("Capacity of Recycled:"), NULL,
			0.0, 99999.0, 1.0, NULL);

	// ------------------------------------------------------------------------
	// URI Matching conditions
	card = ugtk_card_new (page, _("URI Matching conditions"),
			_("Matching downloads are added to this category. "
			  "Separate the values with ';'."));
	cform->hosts_entry = (GtkWidget*) ugtk_card_add_entry (card, _("Matched _Hosts:"));
	cform->schemes_entry = (GtkWidget*) ugtk_card_add_entry (card, _("Matched _Schemes:"));
	cform->types_entry = (GtkWidget*) ugtk_card_add_entry (card, _("Matched _Types:"));
}

void  ugtk_category_form_get (UgtkCategoryForm* cform, UgInfo* cnode_info)
{
	UgetCategory*  category;
	UgetCommon*    common;
	const gchar*   text;

	category = ug_info_realloc(cnode_info, UgetCategoryInfo);
	common   = ug_info_realloc(cnode_info, UgetCommonInfo);
	if (gtk_widget_is_sensitive (cform->name_entry) == TRUE) {
		text = gtk_editable_get_text ((GtkEditable*) cform->name_entry);
		ug_free(common->name);
		common->name = (*text) ? ug_strdup(text) : NULL;
	}
	category->active_limit = gtk_spin_button_get_value_as_int (
			(GtkSpinButton*) cform->spin_active);
	// Finished
	category->finished_limit = gtk_spin_button_get_value_as_int (
			(GtkSpinButton*) cform->spin_finished);
	// Recycled
	category->recycled_limit = gtk_spin_button_get_value_as_int (
			(GtkSpinButton*) cform->spin_recycled);

	// matching - clear
	ug_array_foreach_str (&category->hosts, (UgForeachFunc) ug_free, NULL);
	ug_array_foreach_str (&category->schemes, (UgForeachFunc) ug_free, NULL);
	ug_array_foreach_str (&category->file_exts, (UgForeachFunc) ug_free, NULL);
	category->hosts.length = 0;
	category->schemes.length = 0;
	category->file_exts.length = 0;
	// matching - set
	string_to_ug_array (gtk_editable_get_text ((GtkEditable*) cform->hosts_entry),
			&category->hosts);
	string_to_ug_array (gtk_editable_get_text ((GtkEditable*) cform->schemes_entry),
			&category->schemes);
	string_to_ug_array (gtk_editable_get_text ((GtkEditable*) cform->types_entry),
			&category->file_exts);
}

void  ugtk_category_form_set (UgtkCategoryForm* cform, UgInfo* cnode_info)
{
	UgetCommon*    common;
	UgetCategory*  category;
	gchar*  str;

	category = ug_info_realloc(cnode_info, UgetCategoryInfo);
	common   = ug_info_get(cnode_info, UgetCommonInfo);
	if (gtk_widget_is_sensitive (cform->name_entry) == TRUE) {
		gtk_editable_set_text ((GtkEditable*) cform->name_entry,
				(common->name) ? common->name : "");
	}
	gtk_spin_button_set_value ((GtkSpinButton*) cform->spin_active,
			(gdouble) category->active_limit);
	// Finished
	gtk_spin_button_set_value ((GtkSpinButton*) cform->spin_finished,
			(gdouble) category->finished_limit);
	// Recycled
	gtk_spin_button_set_value ((GtkSpinButton*) cform->spin_recycled,
			(gdouble) category->recycled_limit);

	// matching
	str = string_from_ug_array (&category->hosts);
	gtk_editable_set_text ((GtkEditable*) cform->hosts_entry, str);
	g_free (str);
	str = string_from_ug_array (&category->schemes);
	gtk_editable_set_text ((GtkEditable*) cform->schemes_entry, str);
	g_free (str);
	str = string_from_ug_array (&category->file_exts);
	gtk_editable_set_text ((GtkEditable*) cform->types_entry, str);
	g_free (str);
}

void  ugtk_category_form_set_multiple (UgtkCategoryForm*  cform, gboolean multiple_mode)
{
	ugtk_card_set_row_visible (cform->name_entry, !multiple_mode);
	gtk_widget_set_sensitive (cform->name_entry, !multiple_mode);
}

// ----------------------------------------------------------------------------
// static function

static gchar* string_from_ug_array (UgArrayStr* uarray)
{
	int   index, length;
	char* buffer;

	for (length = 0, index = 0;  index < uarray->length;  index++)
		length += strlen(uarray->at[index]) + 1;  // + ';'

	buffer = g_malloc (length + 1);
	buffer[0] = 0;

	for (index = 0;  index < uarray->length;  index++) {
		strcat (buffer, uarray->at[index]);
		strcat (buffer, ";");
	}

	return buffer;
}

static void string_to_ug_array (const gchar* string, UgArrayStr* uarray)
{
	const gchar*  cur;
	const gchar*  prev;

	for (prev = string, cur = string; ;  cur++) {
		if ((cur[0] == ';' || cur[0] == 0) && cur != prev) {
			*(char**)ug_array_alloc (uarray, 1) = ug_strndup (prev, cur - prev);
			prev = cur + 1;
		}
		if (cur[0] == 0)
			break;
	}
}
