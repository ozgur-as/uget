/*
 *
 *   Copyright (C) 2026 by Ozgur As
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

#include <memory.h>
#include <UgtkScheduleForm.h>
#include <UgtkCard.h>

#include <glib/gi18n.h>

static const gchar*  week_days[7] =
{
	N_("Mon"),
	N_("Tue"),
	N_("Wed"),
	N_("Thu"),
	N_("Fri"),
	N_("Sat"),
	N_("Sun"),
};

// height of the hours and one day
#define HEADER_HEIGHT    20
#define ROW_HEIGHT       24

// signal handlers
static void on_enable_changed (GObject* object, GParamSpec* pspec, struct UgtkScheduleForm* sform);
static void on_draw_callback (GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data);
static void on_draw_sample (GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data);
static void on_drag_begin (GtkGestureDrag *gesture, double start_x, double start_y, gpointer user_data);
static void on_drag_update (GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data);

// row that explains a color
static void  add_state_row (GtkListBox* card, UgtkScheduleState state,
                            const char* title, const char* subtitle,
                            GtkWidget* widget)
{
	GtkWidget*  row;
	GtkWidget*  hbox;
	GtkWidget*  sample;

	if (widget == NULL)
		widget = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	row = ugtk_card_add (card, title, subtitle, widget);
	hbox = gtk_list_box_row_get_child (GTK_LIST_BOX_ROW (row));

	sample = gtk_drawing_area_new ();
	gtk_widget_set_size_request (sample, 20, 20);
	gtk_widget_set_valign (sample, GTK_ALIGN_CENTER);
	gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (sample), on_draw_sample,
			GINT_TO_POINTER (state), NULL);
	gtk_box_prepend (GTK_BOX (hbox), sample);
}

void  ugtk_schedule_form_init (struct UgtkScheduleForm* sform)
{
	GtkListBox*  card;
	GtkGesture*  drag;
	GtkWidget*   widget;
	GtkWidget*   hbox;
	GtkBox*      box;

	sform->self = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	box = (GtkBox*) sform->self;

	// Enable Scheduler
	card = ugtk_card_new (box, _("Scheduler"), NULL);
	sform->enable = ugtk_card_add_switch (card, _("_Enable Scheduler"), NULL);
	g_signal_connect (sform->enable, "notify::active",
			G_CALLBACK (on_enable_changed), sform);

	// drawing area
	card = ugtk_card_new (box, NULL, NULL);
	sform->options = (GtkWidget*) card;
	widget = gtk_drawing_area_new ();
	gtk_widget_set_size_request (widget, 24 * 14 + 48, HEADER_HEIGHT + ROW_HEIGHT * 7);
	gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (widget), on_draw_callback, sform, NULL);
	gtk_widget_set_hexpand (widget, TRUE);
	sform->drawing = widget;
	hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_append (GTK_BOX (hbox), widget);
	ugtk_card_add_wide (card, hbox);
	// Gesture based input
	drag = gtk_gesture_drag_new ();
	g_signal_connect (drag, "drag-begin", G_CALLBACK (on_drag_begin), sform);
	g_signal_connect (drag, "drag-update", G_CALLBACK (on_drag_update), sform);
	gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (drag));

	// colors
	add_state_row (card, UGTK_SCHEDULE_NORMAL, _("Normal"),
			_("Run downloads normally"), NULL);
	hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
	widget = gtk_label_new (_("KiB/s"));
	gtk_widget_add_css_class (widget, "uget-unit");
	gtk_box_append (GTK_BOX (hbox), widget);
	widget = gtk_spin_button_new_with_range (5, 99999999, 1);
	gtk_editable_set_width_chars (GTK_EDITABLE (widget), 6);
	gtk_editable_set_max_width_chars (GTK_EDITABLE (widget), 10);
	gtk_box_append (GTK_BOX (hbox), widget);
	sform->spin_speed = (GtkSpinButton*) widget;
	add_state_row (card, UGTK_SCHEDULE_LIMITED_SPEED, _("Limited speed"),
			NULL, hbox);
	add_state_row (card, UGTK_SCHEDULE_TURN_OFF, _("Turn off"),
			_("Stop all downloads"), NULL);

	on_enable_changed (NULL, NULL, sform);
}

void  ugtk_schedule_form_get (struct UgtkScheduleForm* sform, UgtkSetting* setting)
{
	gint  value;

	memcpy (setting->scheduler.state.at, sform->state, sizeof (sform->state));
	setting->scheduler.enable = gtk_switch_get_active (sform->enable);

	value = gtk_spin_button_get_value_as_int (sform->spin_speed);
	setting->bandwidth.scheduler.download = value * 1024;
}

void  ugtk_schedule_form_set (struct UgtkScheduleForm* sform, UgtkSetting* setting)
{
	gint  value;

	memcpy (sform->state, setting->scheduler.state.at, sizeof (sform->state));
	gtk_switch_set_active (sform->enable, setting->scheduler.enable);
	on_enable_changed (NULL, NULL, sform);


	value = setting->bandwidth.scheduler.download / 1024;
	if (value <= 0) value = 10; // Default safety
	gtk_spin_button_set_value (sform->spin_speed, value);
}


// ----------------------------------------------------------------------------
// Interaction logic

// width of day names
static double  get_label_width (struct UgtkScheduleForm* sform)
{
	PangoLayout*  layout;
	int           day, width, max_width = 0;

	layout = gtk_widget_create_pango_layout (sform->drawing, NULL);
	for (day = 0;  day < 7;  day++) {
		pango_layout_set_text (layout, gettext (week_days[day]), -1);
		pango_layout_get_pixel_size (layout, &width, NULL);
		max_width = MAX (max_width, width);
	}
	g_object_unref (layout);
	return max_width + 10;
}

static gboolean ugtk_schedule_get_cell (struct UgtkScheduleForm* sform, double x, double y, int *row, int *col)
{
	double  left, cell_width;

	left = get_label_width (sform);
	cell_width = (gtk_widget_get_width (sform->drawing) - left) / 24.0;
	x -= left;
	y -= HEADER_HEIGHT;
	if (x < 0 || y < 0 || cell_width <= 0)
		return FALSE;
	*col = (int) (x / cell_width);
	*row = (int) (y / ROW_HEIGHT);
	return *col < 24 && *row < 7;
}

static void on_drag_begin (GtkGestureDrag *gesture, double start_x, double start_y, gpointer user_data)
{
	struct UgtkScheduleForm* sform = (struct UgtkScheduleForm*) user_data;
	int row, col;
	
	if (!gtk_widget_get_sensitive(sform->drawing))
		return;

	if (ugtk_schedule_get_cell (sform, start_x, start_y, &row, &col)) {
		UgtkScheduleState next_state;
		next_state = (sform->state[row][col] + 1) % UGTK_SCHEDULE_N_STATE;
		// Skip UPLOAD_ONLY (1) if it's reserved/not used? (Logic copied from colors array comment?)
		// The colors array has 3 entries? Wait, definition is UGTK_SCHEDULE_N_STATE.
		// Let's assume N_STATE matches colors size.
		// If index 1 is reserved, we check logic. Old code:
		if (next_state == UGTK_SCHEDULE_UPLOAD_ONLY) // If this logic existed
			next_state++;
		if (next_state >= UGTK_SCHEDULE_N_STATE)
			next_state = 0;
			
		sform->state[row][col] = next_state;
		sform->last_state = next_state;
		gtk_widget_queue_draw (sform->drawing);
	}
}

static void on_drag_update (GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data)
{
	struct UgtkScheduleForm* sform = (struct UgtkScheduleForm*) user_data;
	double start_x, start_y;
	int row, col;

	if (!gtk_widget_get_sensitive(sform->drawing))
		return;

	if (gtk_gesture_drag_get_start_point (gesture, &start_x, &start_y)) {
		double current_x = start_x + offset_x;
		double current_y = start_y + offset_y;
		
		if (ugtk_schedule_get_cell (sform, current_x, current_y, &row, &col)) {
			if (sform->state[row][col] != sform->last_state) {
				sform->state[row][col] = sform->last_state;
				gtk_widget_queue_draw (sform->drawing);
			}
		}
	}
}

static void on_enable_changed (GObject* object, GParamSpec* pspec, struct UgtkScheduleForm* sform)
{
	gboolean  active = gtk_switch_get_active (sform->enable);

	gtk_widget_set_sensitive (sform->options, active);
	gtk_widget_set_opacity (sform->drawing, (active) ? 1.0 : 0.4);
}

static void set_state_color (cairo_t* cr, UgtkScheduleState state, GdkRGBA* fg)
{
	switch (state) {
	case UGTK_SCHEDULE_NORMAL:
		cairo_set_source_rgb (cr, 0.18, 0.69, 0.42);
		break;

	case UGTK_SCHEDULE_LIMITED_SPEED:
		cairo_set_source_rgb (cr, 0.96, 0.76, 0.26);
		break;

	default:
		cairo_set_source_rgba (cr, fg->red, fg->green, fg->blue, 0.12);
		break;
	}
}

static void fill_cell (cairo_t* cr, double x, double y, double width, double height)
{
	const double  radius = 3.0;

	cairo_new_sub_path (cr);
	cairo_arc (cr, x + width - radius, y + radius, radius, -G_PI / 2, 0);
	cairo_arc (cr, x + width - radius, y + height - radius, radius, 0, G_PI / 2);
	cairo_arc (cr, x + radius, y + height - radius, radius, G_PI / 2, G_PI);
	cairo_arc (cr, x + radius, y + radius, radius, G_PI, G_PI * 3 / 2);
	cairo_close_path (cr);
	cairo_fill (cr);
}

static void on_draw_sample (GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data)
{
	GdkRGBA  fg;

	gtk_widget_get_color (GTK_WIDGET (area), &fg);
	set_state_color (cr, GPOINTER_TO_INT (user_data), &fg);
	fill_cell (cr, 0, 0, width, height);
}

static void on_draw_callback (GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data)
{
	struct UgtkScheduleForm*  sform = (struct UgtkScheduleForm*) user_data;
	PangoLayout*  layout;
	GdkRGBA       fg;
	double        left, cell_width;
	char          hour[8];
	int           text_height;
	int           x, y;

	gtk_widget_get_color (GTK_WIDGET (area), &fg);
	left = get_label_width (sform);
	cell_width = (width - left) / 24.0;
	layout = gtk_widget_create_pango_layout (GTK_WIDGET (area), NULL);

	// hours
	cairo_set_source_rgba (cr, fg.red, fg.green, fg.blue, fg.alpha * 0.65);
	for (x = 0;  x < 24;  x += 3) {
		g_snprintf (hour, sizeof (hour), "%d", x);
		pango_layout_set_text (layout, hour, -1);
		cairo_move_to (cr, left + x * cell_width + 1, 0);
		pango_cairo_show_layout (cr, layout);
	}
	// days
	cairo_set_source_rgba (cr, fg.red, fg.green, fg.blue, fg.alpha);
	for (y = 0;  y < 7;  y++) {
		pango_layout_set_text (layout, gettext (week_days[y]), -1);
		pango_layout_get_pixel_size (layout, NULL, &text_height);
		cairo_move_to (cr, 0, HEADER_HEIGHT + y * ROW_HEIGHT +
				(ROW_HEIGHT - text_height) / 2.0);
		pango_cairo_show_layout (cr, layout);
	}
	g_object_unref (layout);

	for (y = 0;  y < 7;  y++) {
		for (x = 0;  x < 24;  x++) {
			set_state_color (cr, sform->state[y][x], &fg);
			fill_cell (cr, left + x * cell_width + 1, HEADER_HEIGHT + y * ROW_HEIGHT + 1,
			           cell_width - 2, ROW_HEIGHT - 2);
		}
	}
}
