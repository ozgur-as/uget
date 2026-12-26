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

#include <UgtkBanner.h>

#include <glib/gi18n.h>

static void  on_button_clicked (GtkButton* button, UgtkBanner* banner)
{
	UgtkBannerResponse  response = UGTK_BANNER_CLOSED;

	if (button == banner->accept_button)
		response = UGTK_BANNER_ACCEPTED;
	else if (button == banner->skip_button)
		response = UGTK_BANNER_SKIPPED;
	gtk_widget_set_visible (banner->self, FALSE);
	if (banner->func)
		banner->func (response, banner->data);
}

static GtkWidget*  add_button (UgtkBanner* banner, GtkWidget* button)
{
	gtk_button_set_use_underline (GTK_BUTTON (button), TRUE);
	gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
	g_signal_connect (button, "clicked", G_CALLBACK (on_button_clicked), banner);
	gtk_box_append (GTK_BOX (banner->self), button);
	return button;
}

void  ugtk_banner_init (UgtkBanner* banner)
{
	GtkWidget*  widget;

	banner->self = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_add_css_class (banner->self, "uget-banner");
	gtk_widget_set_visible (banner->self, FALSE);

	widget = gtk_label_new (NULL);
	gtk_widget_add_css_class (widget, "uget-banner-title");
	banner->title = GTK_LABEL (widget);
	gtk_box_append (GTK_BOX (banner->self), widget);

	widget = gtk_label_new (NULL);
	gtk_label_set_xalign (GTK_LABEL (widget), 0.0);
	gtk_label_set_wrap (GTK_LABEL (widget), TRUE);
	gtk_label_set_lines (GTK_LABEL (widget), 2);
	gtk_label_set_ellipsize (GTK_LABEL (widget), PANGO_ELLIPSIZE_END);
	gtk_widget_set_hexpand (widget, TRUE);
	banner->message = GTK_LABEL (widget);
	gtk_box_append (GTK_BOX (banner->self), widget);

	widget = add_button (banner, gtk_button_new ());
	gtk_button_set_has_frame (GTK_BUTTON (widget), FALSE);
	banner->skip_button = GTK_BUTTON (widget);

	widget = add_button (banner, gtk_button_new ());
	gtk_widget_add_css_class (widget, "suggested-action");
	banner->accept_button = GTK_BUTTON (widget);

	widget = add_button (banner, gtk_button_new_from_icon_name ("window-close-symbolic"));
	gtk_button_set_has_frame (GTK_BUTTON (widget), FALSE);
	gtk_widget_set_tooltip_text (widget, _("Close"));
}

void  ugtk_banner_show (UgtkBanner* banner, const char* title,
                        const char* message,
                        const char* accept_label, const char* skip_label,
                        UgtkBannerFunc func, gpointer data)
{
	gtk_label_set_text (banner->title, title);
	gtk_label_set_text (banner->message, message ? message : "");
	gtk_widget_set_tooltip_text (GTK_WIDGET (banner->message), message);
	gtk_button_set_label (banner->accept_button, accept_label);
	gtk_button_set_label (banner->skip_button, skip_label);
	banner->func = func;
	banner->data = data;
	gtk_widget_set_visible (banner->self, TRUE);
}
