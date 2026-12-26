/*
 *
 *   Copyright (C) 2026 by Ozgur As
 *
 *   Copyright (C) 2012-2020 by C.H. Huang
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

#include <UgtkApp.h>
#include <UgtkNodeList.h>
#include <UgtkNodeTree.h>
#include <UgtkNodeView.h>
#include <gdk/gdk.h>        // GdkScreen

#include <glib/gi18n.h>

static void ugtk_statusbar_init_ui (struct UgtkStatusbar* app_statusbar);
static void ugtk_toolbar_init_ui   (struct UgtkToolbar* ugt, gpointer accel_group);
static void ugtk_window_init_ui    (struct UgtkWindow* window, UgtkApp* app);
static void ugtk_app_init_size     (UgtkApp* app);
#if defined _WIN32 || defined _WIN64
static void ugtk_app_init_ui_win32 (UgtkApp* app, int screen_width);
#endif

void  ugtk_app_init_ui (UgtkApp* app)
{
	// Registers a new accelerator "Ctrl+N" with the global accelerator map.
	// Registers a new accelerator "Ctrl+N" with the global accelerator map.
	// gtk_accel_map_add_entry (UGTK_APP_ACCEL_PATH_NEW,      GDK_KEY_n,      GDK_CONTROL_MASK);
	// gtk_accel_map_add_entry (UGTK_APP_ACCEL_PATH_LOAD,     GDK_KEY_o,      GDK_CONTROL_MASK);
	// gtk_accel_map_add_entry (UGTK_APP_ACCEL_PATH_SAVE,     GDK_KEY_s,      GDK_CONTROL_MASK);
	// gtk_accel_map_add_entry (UGTK_APP_ACCEL_PATH_SAVE_ALL, GDK_KEY_s,      GDK_CONTROL_MASK | GDK_SHIFT_MASK);
	// gtk_accel_map_add_entry (UGTK_APP_ACCEL_PATH_DELETE,   GDK_KEY_Delete, 0);
//	// gtk_accel_map_add_entry (UGTK_APP_ACCEL_PATH_DELETE_F, GDK_KEY_Delete, GDK_SHIFT_MASK);
	// gtk_accel_map_add_entry (UGTK_APP_ACCEL_PATH_DELETE_F, GDK_KEY_Delete, GDK_CONTROL_MASK);
	// gtk_accel_map_add_entry (UGTK_APP_ACCEL_PATH_OPEN,     GDK_KEY_Return, 0);
	// gtk_accel_map_add_entry (UGTK_APP_ACCEL_PATH_OPEN_F,   GDK_KEY_Return, GDK_SHIFT_MASK);
	// NOTE: GtkAccelGroup is deprecated in GTK4. Keyboard shortcuts are not yet implemented.
	// See UgtkMenubar-ui.c for details on GTK4 migration requirements (GtkShortcutController).
	app->accel_group = NULL;

	// Icons are not in the default search path if uGet is installed in other
	// prefix. Use the source tree if uGet is not installed.
	{
		GtkIconTheme* icon_theme;
		gchar*  path;
		gchar*  check;

		icon_theme = gtk_icon_theme_get_for_display (gdk_display_get_default ());
		path = g_build_filename (ugtk_get_data_dir (), "icons", NULL);
		check = g_build_filename (path, "hicolor", "scalable", "actions",
		                          "uget-new-symbolic.svg", NULL);
		if (g_file_test (check, G_FILE_TEST_IS_REGULAR) == FALSE) {
			g_free (path);
			path = g_build_filename (UG_SOURCE_DIR, "pixmaps", "icons", NULL);
		}
		gtk_icon_theme_add_search_path (icon_theme, path);
		g_free (check);
		g_free (path);
	}

	// tray icon
	ugtk_tray_icon_init (&app->trayicon, app);
	// Main Window and it's widgets
	ugtk_banner_init (&app->banner);
	ugtk_menubar_init_ui (&app->menubar, app->accel_group);
	ugtk_summary_init (&app->summary, app->accel_group);
	ugtk_traveler_init (&app->traveler, app);
	ugtk_statusbar_init_ui (&app->statusbar);
	ugtk_toolbar_init_ui (&app->toolbar, NULL);
	ugtk_window_init_ui (&app->window, app);
	ugtk_app_init_size (app);
}

// set default size
// set default size
static void ugtk_app_init_size (UgtkApp* app)
{
	gint        width = 1000;
	gint        height = 700;
	gint        paned_position = 200;

	// decide window & traveler size
	// Hardcoded defaults for GTK4 port
	if (width <= 1000) {
		width = width * 90 / 100;
		height = height * 8 / 10;
		paned_position = 200;
	}

	gtk_window_set_default_size ((GtkWindow*) app->window.self, width, height);
	gtk_paned_set_position (app->window.hpaned, paned_position);

#if defined _WIN32 || defined _WIN64
	ugtk_app_init_ui_win32 (app, width);
#endif
}

#if defined _WIN32 || defined _WIN64
static void ugtk_app_init_ui_win32 (UgtkApp* app, int screen_width)
{
	// GTK4's file chooser schema. GTK3 called this "org.gtk.Settings.
	// FileChooser"; under GTK4 the id gained a "gtk4" component.
	static const gchar*     schema_id = "org.gtk.gtk4.Settings.FileChooser";
	GSettingsSchemaSource*  source;
	GSettingsSchema*        schema;
	GSettings*              gset;
	gint                    sidebar_width;

	// Icon theme search path is now set in ugtk_app_init_ui() for all platforms.

	if (screen_width <= 800)
		sidebar_width = 0;
	else if (screen_width <= 1200)
		sidebar_width = 180;
	else
		sidebar_width = 220;

	// g_settings_new() aborts the process when the schema is missing, which
	// on Windows means an installation that shipped no schemas takes the
	// whole application down. Tuning the file chooser is not worth that.
	source = g_settings_schema_source_get_default ();
	schema = (source) ? g_settings_schema_source_lookup (source, schema_id, TRUE) : NULL;
	if (schema == NULL) {
		g_warning ("GSettings schema '%s' not installed; "
		           "skipping file chooser defaults", schema_id);
		return;
	}
	g_settings_schema_unref (schema);

	gset = g_settings_new (schema_id);
	g_settings_set_boolean (gset, "sort-directories-first", TRUE);

	// default of "sidebar-width" == 148
	if (sidebar_width > 0 && g_settings_get_int(gset, "sidebar-width") == 148)
		g_settings_set_int (gset, "sidebar-width", sidebar_width);

	g_object_unref (gset);
}
#endif  // _WIN32 || _WIN64

// ----------------------------------------------------------------------------
// UgtkWindow

// Install app-wide CSS
// Shadow and round corners of popovers are black if the display can't draw
// transparent windows.
static void ugtk_install_opaque_css (GdkDisplay* display)
{
	GtkCssProvider*  provider;

#if !(defined _WIN32 || defined _WIN64)
	if (gdk_display_is_composited (display) && gdk_display_is_rgba (display))
		return;
#endif
	provider = gtk_css_provider_new ();
	gtk_css_provider_load_from_string (provider,
		"popover, popover.menu { padding: 0; } "
		"popover > contents, popover.menu > contents { "
		"  border: 1px solid mix(@theme_bg_color, @theme_fg_color, 0.25); "
		"  border-radius: 0; "
		"  box-shadow: none; "
		"  margin: 0; "
		"} "
		"popover > arrow, popover.menu > arrow { "
		"  background: none; "
		"  border: none; "
		"  min-height: 0; "
		"  min-width: 0; "
		"} ");
	gtk_style_context_add_provider_for_display (display,
			GTK_STYLE_PROVIDER (provider),
			GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
	g_object_unref (provider);
}

static void ugtk_install_app_css (void)
{
	static gboolean installed = FALSE;
	if (installed)
		return;
	installed = TRUE;

	GtkCssProvider* css = gtk_css_provider_new ();
	gtk_css_provider_load_from_string (css,
		// main window
		".uget-sidebar { "
		"  background-color: @theme_bg_color; "
		"  padding: 0 8px 8px 8px; "
		"} "
		".uget-sidebar-title { "
		"  font-size: 0.85em; "
		"  font-weight: bold; "
		"  opacity: 0.6; "
		"  margin: 12px 10px 4px 10px; "
		"} "
		"listview.uget-sidebar-nav, .uget-sidebar-nav listview { "
		"  background-color: transparent; "
		"} "
		".uget-sidebar-nav row { "
		"  border-radius: 8px; "
		"  padding: 7px 10px; "
		"  margin: 1px 0; "
		"} "
		".uget-sidebar-nav row:selected { "
		"  background-color: @theme_selected_bg_color; "
		"  color: @theme_selected_fg_color; "
		"} "
		".uget-badge { "
		"  background-color: alpha(@theme_fg_color, 0.1); "
		"  border-radius: 99px; "
		"  font-size: 0.85em; "
		"  padding: 1px 8px; "
		"} "
		"row:selected .uget-badge { "
		"  background-color: alpha(@theme_selected_fg_color, 0.25); "
		"} "
		".uget-toolbar { "
		"  border-top: 1px solid alpha(@theme_fg_color, 0.12); "
		"  border-bottom: 1px solid alpha(@theme_fg_color, 0.12); "
		"  padding: 6px 10px; "
		"} "
		".uget-toolbar separator { "
		"  background-color: alpha(@theme_fg_color, 0.12); "
		"  margin: 4px 6px; "
		"} "
		"columnview.uget-download-list { "
		"  background-color: @theme_base_color; "
		"} "
		"columnview.uget-download-list > header { "
		"  border-bottom: 1px solid alpha(@theme_fg_color, 0.1); "
		"} "
		"columnview.uget-download-list > header > button { "
		"  background: none; "
		"  border: none; "
		"  box-shadow: none; "
		"  font-size: 0.9em; "
		"  opacity: 0.7; "
		"  padding: 6px 10px; "
		"} "
		"columnview.uget-download-list > listview > row > cell { "
		"  border: none; "
		"  padding: 9px 10px; "
		"} "
		"columnview.uget-download-list > listview > row { "
		"  border: none; "
		"} "
		"columnview.uget-download-list > listview > row:hover:not(:selected) { "
		"  background-color: alpha(@theme_fg_color, 0.04); "
		"} "
		"columnview.uget-download-list > listview > row:selected { "
		"  background-color: alpha(@theme_selected_bg_color, 0.18); "
		"  color: @theme_fg_color; "
		"} "
		".uget-number { font-feature-settings: 'tnum'; } "
		"image.uget-active { color: #3584e4; } "
		"image.uget-finished { color: #26a269; } "
		"image.uget-failed { color: #e01b24; } "
		"image.uget-waiting { opacity: 0.55; } "
		".uget-download-list progressbar, .uget-download-list trough { "
		"  min-width: 30px; "
		"} "
		".uget-download-list trough { "
		"  background: alpha(@theme_fg_color, 0.12); "
		"  border: none; "
		"  border-radius: 99px; "
		"  min-height: 6px; "
		"} "
		".uget-download-list trough > progress { "
		"  background: #3584e4; "
		"  border: none; "
		"  border-radius: 99px; "
		"  margin: 0; "
		"  min-height: 6px; "
		"  min-width: 6px; "
		"} "
		"progressbar.uget-finished > trough > progress { background: #26a269; } "
		"progressbar.uget-failed > trough > progress { background: #e01b24; } "
		"progressbar.uget-waiting > trough > progress { "
		"  background: alpha(@theme_fg_color, 0.35); "
		"} "
		".uget-empty-title { "
		"  font-size: 1.4em; "
		"  font-weight: bold; "
		"} "
		".uget-hint { opacity: 0.6; } "
		".uget-card > .uget-hint { margin: 14px; } "
		".uget-summary { "
		"  background-color: @theme_bg_color; "
		"  padding: 0 12px 12px 12px; "
		"} "
		".uget-summary-row { "
		"  padding: 7px 12px; "
		"} "
		".uget-value { opacity: 0.75; } "
		".uget-statusbar { "
		"  border-top: 1px solid alpha(@theme_fg_color, 0.12); "
		"  font-size: 0.92em; "
		"  padding: 5px 14px; "
		"} "
		// forms, see UgtkCard.h
		".uget-stack { "
		"  background-color: @theme_bg_color; "
		"} "
		".uget-stack.uget-redraw { "
		"  background-color: alpha(@theme_bg_color, 0.99); "
		"} "
		".uget-page { "
		"  padding: 6px 18px 18px 18px; "
		"} "
		".uget-heading { "
		"  font-weight: bold; "
		"  margin: 16px 2px 6px 2px; "
		"} "
		".uget-description { "
		"  margin: 0 2px 8px 2px; "
		"  opacity: 0.7; "
		"} "
		".uget-subtitle, .uget-unit { "
		"  opacity: 0.65; "
		"  font-size: 0.9em; "
		"} "
		".uget-banner { "
		"  background-color: alpha(#3584e4, 0.15); "
		"  padding: 6px 12px; "
		"} "
		".uget-banner-title { "
		"  font-weight: bold; "
		"} "
		".uget-tag { "
		"  background-color: alpha(#3584e4, 0.15); "
		"  color: mix(#3584e4, @theme_fg_color, 0.25); "
		"  border-radius: 99px; "
		"  font-size: 0.8em; "
		"  padding: 1px 8px; "
		"} "
		".uget-picker-title { "
		"  padding: 18px 20px 6px 20px; "
		"} "
		".uget-video-title { "
		"  font-weight: bold; "
		"  font-size: 1.05em; "
		"} "
		"list.uget-card { "
		"  background-color: @theme_base_color; "
		"  border: 1px solid alpha(@theme_fg_color, 0.12); "
		"  border-radius: 10px; "
		"  margin-top: 12px; "
		"} "
		".uget-heading + list.uget-card, "
		".uget-description + list.uget-card { "
		"  margin-top: 0; "
		"} "
		"list.uget-card > row { "
		"  padding: 0; "
		"} "
		"list.uget-card > row:not(:selected) { "
		"  background-color: transparent; "
		"} "
		"list.uget-card > row:selected { "
		"  background-color: alpha(@theme_selected_bg_color, 0.18); "
		"  color: @theme_fg_color; "
		"} "
		"list.uget-card > row:not(:first-child) { "
		"  border-top: 1px solid alpha(@theme_fg_color, 0.08); "
		"} "
		"list.uget-card > row:first-child { border-radius: 10px 10px 0 0; } "
		"list.uget-card > row:last-child { border-radius: 0 0 10px 10px; } "
		"list.uget-card > row:only-child { border-radius: 10px; } "
		"list.uget-card > row.activatable:hover { "
		"  background-color: alpha(@theme_fg_color, 0.04); "
		"} "
		".uget-row { "
		"  padding: 8px 12px; "
		"  min-height: 34px; "
		"} "
		".uget-buttons { "
		"  padding: 12px 18px; "
		"} "
		".uget-buttons > button, .uget-tabs button { "
		"  min-width: 72px; "
		"} "
		".uget-tabs { "
		"  padding: 12px 18px 0 18px; "
		"} "
		".uget-settings-sidebar { "
		"  background-color: @theme_base_color; "
		"  border-right: 1px solid alpha(@theme_fg_color, 0.12); "
		"  padding: 8px; "
		"} "
		".uget-settings-sidebar row { "
		"  border-radius: 8px; "
		"  padding: 8px 10px; "
		"  margin: 1px 0; "
		"} "
		".uget-text { "
		"  border: 1px solid alpha(@theme_fg_color, 0.15); "
		"  border-radius: 6px; "
		"} "
		".uget-text textview { "
		"  padding: 6px 8px; "
		"} "
		".uget-list { "
		"  background-color: @theme_base_color; "
		"  border: 1px solid alpha(@theme_fg_color, 0.12); "
		"  border-radius: 10px; "
		"} "
		".uget-list listview, .uget-list list { "
		"  background-color: transparent; "
		"} "
		".uget-list listview > row, .uget-list list > row { "
		"  padding: 6px 12px; "
		"} "
		".uget-page.uget-page-top { "
		"  padding-bottom: 0; "
		"} "
		// transparent parts of a popup are black on Windows
		"dropdown > popover { "
		"  margin-top: 0; "
		"  padding-top: 0; "
		"} "
		"popover.menu modelbutton arrow.right { "
		"  -gtk-icon-source: -gtk-icontheme('uget-next-symbolic'); "
		"  -gtk-icon-size: 16px; "
		"  min-height: 16px; "
		"  min-width: 16px; "
		"  opacity: 0.7; "
		"} "
		"popover.menu modelbutton arrow.right:dir(rtl) { "
		"  -gtk-icon-transform: scaleX(-1); "
		"} "
		".uget-question { "
		"  font-weight: bold; "
		"  font-size: 1.2em; "
		"} "
	);
	gtk_style_context_add_provider_for_display (
		gdk_display_get_default (),
		GTK_STYLE_PROVIDER (css),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref (css);
}

static GtkWidget*  sidebar_title_new (const char* title)
{
	GtkWidget*  label;

	label = gtk_label_new (title);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_widget_add_css_class (label, "uget-sidebar-title");
	return label;
}

static void ugtk_window_init_ui (struct UgtkWindow* window, UgtkApp* app)
{
	GtkBox*  vbox;
	GtkBox*  lbox;    // left side vbox
	GtkBox*  rbox;    // right side vbox
	GtkWidget*  overlay;

	window->self = (GtkWindow*) gtk_window_new ();
	gtk_window_set_title (window->self, UGTK_APP_NAME);
	// Explicitly request no custom titlebar to encourage native decoration
	gtk_window_set_titlebar (window->self, NULL);
//	gtk_window_resize (window->self, 640, 480);
	// GTK4: GtkAccelGroup removed, shortcuts not yet implemented
	gtk_window_set_default_icon_name (UGTK_APP_ICON_NAME);
	// top container for Main Window
	vbox = (GtkBox*) gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child ((GtkWindow*) window->self, GTK_WIDGET (vbox));
	// banner + menubar
	gtk_box_append (vbox, app->banner.self);
	gtk_box_append (vbox, app->menubar.self);
	gtk_box_append (vbox, app->toolbar.self);

	// hpaned
	window->hpaned = (GtkPaned*) gtk_paned_new (GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_set_hexpand (GTK_WIDGET (window->hpaned), TRUE);
	gtk_widget_set_vexpand (GTK_WIDGET (window->hpaned), TRUE);
	gtk_box_append (vbox, GTK_WIDGET (window->hpaned));
	lbox = (GtkBox*) gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	rbox = (GtkBox*) gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_paned_set_start_child (window->hpaned, GTK_WIDGET (lbox));
	gtk_paned_set_end_child (window->hpaned, GTK_WIDGET (rbox));
	gtk_paned_set_resize_start_child (window->hpaned, FALSE);
	gtk_paned_set_shrink_start_child (window->hpaned, FALSE);

	ugtk_install_app_css ();
	ugtk_install_opaque_css (gdk_display_get_default ());

	// sidebar
	gtk_widget_add_css_class (GTK_WIDGET (lbox), "uget-sidebar");
	gtk_widget_add_css_class (app->traveler.state.self,    "uget-sidebar-nav");
	gtk_widget_add_css_class (app->traveler.category.self, "uget-sidebar-nav");
	gtk_box_append (lbox, sidebar_title_new (_("Status")));
	gtk_box_append (lbox, app->traveler.state.self);
	gtk_box_append (lbox, sidebar_title_new (_("Category")));
	gtk_widget_set_hexpand (app->traveler.category.self, TRUE);
	gtk_widget_set_vexpand (app->traveler.category.self, TRUE);
	gtk_box_append (lbox, app->traveler.category.self);

	// download list, there is a hint if it is empty
	overlay = gtk_overlay_new ();
	gtk_overlay_set_child (GTK_OVERLAY (overlay), app->traveler.download.self);
	gtk_overlay_add_overlay (GTK_OVERLAY (overlay), app->traveler.download.hint);

	// vpaned
	window->vpaned = (GtkPaned*) gtk_paned_new (GTK_ORIENTATION_VERTICAL);
	gtk_widget_set_hexpand ((GtkWidget*) window->vpaned, TRUE);
	gtk_widget_set_vexpand ((GtkWidget*) window->vpaned, TRUE);
	gtk_box_append (rbox, (GtkWidget*) window->vpaned);
	gtk_paned_set_start_child (window->vpaned, overlay);
	gtk_paned_set_end_child (window->vpaned, app->summary.self);
	gtk_paned_set_resize_end_child (window->vpaned, FALSE);
	gtk_paned_set_shrink_end_child (window->vpaned, FALSE);

	gtk_box_append (vbox, GTK_WIDGET (app->statusbar.self));
	gtk_widget_set_visible ((GtkWidget*) vbox, TRUE);
}

// ----------------------------------------------------------------------------
// UgtkStatusbar
//
static void ugtk_statusbar_init_ui (struct UgtkStatusbar* sbar)
{
	GtkWidget* widget;
	PangoContext*  context;
	PangoLayout*   layout;
	int            text_width;

	sbar->self = (GtkBox*) gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_widget_add_css_class ((GtkWidget*) sbar->self, "uget-statusbar");

	// calculate text width for speed labels
	context = gtk_widget_get_pango_context (GTK_WIDGET (sbar->self));
	layout = pango_layout_new (context);
	pango_layout_set_text (layout, "9999 MiB/s", -1);
	pango_layout_get_pixel_size (layout, &text_width, NULL);
	g_object_unref (layout);
	if (text_width < 100)
		text_width = 100;

	// info label (selected items count) - expands to fill space
	widget = gtk_label_new ("");
	sbar->info = (GtkLabel*) widget;
	gtk_label_set_xalign ((GtkLabel*) widget, 0.0);
	gtk_widget_set_hexpand (widget, TRUE);
	gtk_box_append (sbar->self, widget);

	// download speed arrow + label
	gtk_box_append (sbar->self, gtk_label_new ("\xE2\x86\x93"));
	widget = gtk_label_new ("");
	sbar->down_speed = (GtkLabel*) widget;
	gtk_widget_set_size_request (widget, text_width, 0);
	gtk_label_set_xalign ((GtkLabel*) widget, 0.0);
	gtk_box_append (sbar->self, widget);

	// upload speed arrow + label
	gtk_box_append (sbar->self, gtk_label_new ("\xE2\x86\x91"));
	widget = gtk_label_new ("");
	sbar->up_speed = (GtkLabel*) widget;
	gtk_widget_set_size_request (widget, text_width, 0);
	gtk_label_set_xalign ((GtkLabel*) widget, 0.0);
	gtk_box_append (sbar->self, widget);
}

// ----------------------------------------------------------------------------
// UgtkToolbar
//
static GtkWidget*  toolbar_add_button (GtkWidget* toolbar, const char* icon_name,
                                       const char* tooltip)
{
	GtkWidget*  button;

	button = gtk_button_new_from_icon_name (icon_name);
	gtk_widget_add_css_class (button, "flat");
	gtk_widget_set_tooltip_text (button, tooltip);
	gtk_box_append (GTK_BOX (toolbar), button);
	return button;
}

static void ugtk_toolbar_init_ui (struct UgtkToolbar* ugt, gpointer accel_group)
{
	GtkWidget*  widget;
	GtkWidget*  toolbar;
	GtkPopover* popover;
	GMenu*      menu;
	GMenu*      section;

	// toolbar
	toolbar = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_widget_add_css_class (toolbar, "uget-toolbar");
	ugt->toolbar = toolbar;
	ugt->self = toolbar;

	// New Download
	widget = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_append (GTK_BOX (widget), gtk_image_new_from_icon_name ("uget-new-symbolic"));
	gtk_box_append (GTK_BOX (widget), gtk_label_new (_("New")));
	ugt->create_download = gtk_button_new ();
	gtk_button_set_child (GTK_BUTTON (ugt->create_download), widget);
	gtk_widget_add_css_class (ugt->create_download, "suggested-action");
	gtk_widget_set_tooltip_text (ugt->create_download, _("Create new download"));
	gtk_box_append (GTK_BOX (toolbar), ugt->create_download);

	// menu for others, actions are in UgtkMenubar-ui.c
	menu = g_menu_new ();
	section = g_menu_new ();
	g_menu_append (section, _("New Category"), "win.new-category");
	g_menu_append (section, _("Clipboard batch"), "win.batch-clipboard");
	g_menu_append (section, _("URL Sequence batch"), "win.batch-sequence");
	g_menu_append_section (menu, NULL, G_MENU_MODEL (section));
	g_object_unref (section);
	section = g_menu_new ();
	g_menu_append (section, _("New Torrent"), "win.new-torrent");
	g_menu_append (section, _("New Metalink"), "win.new-metalink");
	g_menu_append_section (menu, NULL, G_MENU_MODEL (section));
	g_object_unref (section);
	ugt->create = gtk_menu_button_new ();
	gtk_menu_button_set_icon_name (GTK_MENU_BUTTON (ugt->create), "uget-down-symbolic");
	gtk_menu_button_set_has_frame (GTK_MENU_BUTTON (ugt->create), FALSE);
	gtk_menu_button_set_menu_model (GTK_MENU_BUTTON (ugt->create), G_MENU_MODEL (menu));
	g_object_unref (menu);
	popover = gtk_menu_button_get_popover (GTK_MENU_BUTTON (ugt->create));
	gtk_popover_set_has_arrow (popover, FALSE);
	gtk_widget_set_halign (GTK_WIDGET (popover), GTK_ALIGN_START);
	gtk_box_append (GTK_BOX (toolbar), ugt->create);

	gtk_box_append (GTK_BOX (toolbar), gtk_separator_new (GTK_ORIENTATION_VERTICAL));
	ugt->runnable = toolbar_add_button (toolbar, "uget-start-symbolic", _("Start"));
	ugt->pause = toolbar_add_button (toolbar, "uget-pause-symbolic", _("Pause"));
	ugt->properties = toolbar_add_button (toolbar, "uget-edit-symbolic", _("Properties"));

	gtk_box_append (GTK_BOX (toolbar), gtk_separator_new (GTK_ORIENTATION_VERTICAL));
	ugt->move_up = toolbar_add_button (toolbar, "uget-up-symbolic", _("Move Up"));
	ugt->move_down = toolbar_add_button (toolbar, "uget-down-symbolic", _("Move Down"));
	ugt->move_top = toolbar_add_button (toolbar, "uget-top-symbolic", _("Move Top"));
	ugt->move_bottom = toolbar_add_button (toolbar, "uget-bottom-symbolic", _("Move Bottom"));
}
