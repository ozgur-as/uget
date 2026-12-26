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

#ifndef UGTK_CARD_H
#define UGTK_CARD_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

// Forms are built from pages. A page has cards, and a card has rows with a
// title at the left side and a widget at the right side.
//
// A colon at the end of the title is removed, "_" is mnemonic.

// GtkScrolledWindow, page is GtkBox in it.
GtkWidget*  ugtk_card_page_new (GtkBox** page);

// GtkStack for pages
GtkStack*   ugtk_card_stack_new (void);

// heading and description can be NULL.
GtkListBox* ugtk_card_new (GtkBox* page, const char* heading,
                           const char* description);

// return GtkListBoxRow, subtitle can be NULL.
GtkWidget*  ugtk_card_add (GtkListBox* card, const char* title,
                           const char* subtitle, GtkWidget* widget);
GtkWidget*  ugtk_card_insert (GtkListBox* card, int position, const char* title,
                              const char* subtitle, GtkWidget* widget);
// widget uses the full width
GtkWidget*  ugtk_card_add_wide (GtkListBox* card, GtkWidget* widget);

GtkSwitch*      ugtk_card_add_switch (GtkListBox* card, const char* title,
                                      const char* subtitle);
GtkEntry*       ugtk_card_add_entry (GtkListBox* card, const char* title);
GtkEntry*       ugtk_card_add_password (GtkListBox* card, const char* title);
// unit can be NULL
GtkSpinButton*  ugtk_card_add_spin (GtkListBox* card, const char* title,
                                    const char* subtitle,
                                    double min, double max, double step,
                                    const char* unit);

// functions for the row that contains the widget
void  ugtk_card_set_row_visible (GtkWidget* widget, gboolean visible);
void  ugtk_card_set_row_sensitive (GtkWidget* widget, gboolean sensitive);

// GtkBox for buttons at the bottom of a dialog
GtkBox*  ugtk_dialog_button_box_new (void);

#ifdef __cplusplus
}
#endif

#endif  // UGTK_CARD_H
