/*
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

#include <UgtkTraveler.h>
#include <UgtkNodeObject.h>
#include <UgtkApp.h>

#include <glib/gi18n.h>

// signal handlers
static void on_state_selection_changed (GtkSelectionModel* model, guint pos, guint n_items, UgtkTraveler* traveler);
static void on_category_selection_changed (GtkSelectionModel* model, guint pos, guint n_items, UgtkTraveler* traveler);
static void on_download_selection_changed (GtkSelectionModel* model, guint pos, guint n_items, UgtkTraveler* traveler);
static void on_sorter_changed (GtkSorter* sorter, GtkSorterChange change, UgtkTraveler* traveler);

// static data
const static UgCompareFunc  compare_funcs[UGTK_NODE_N_COLUMNS];

// helper: get UgetNode* at position in a GListModel
static UgetNode* get_node_at (GListModel* model, guint pos)
{
	UgtkNodeObject* obj;
	UgetNode* node;

	obj = g_list_model_get_item (model, pos);
	if (obj == NULL)
		return NULL;
	node = obj->node;
	g_object_unref (obj);
	return node;
}

static void traveler_set_state (UgtkTraveler* traveler, guint selected);
static void traveler_update_cursor (UgtkTraveler* traveler);
static void traveler_init_sorter (UgtkTraveler* traveler);

static GtkWidget*  download_hint_new (void)
{
	GtkWidget*  box;
	GtkWidget*  widget;

	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_halign (box, GTK_ALIGN_CENTER);
	gtk_widget_set_valign (box, GTK_ALIGN_CENTER);
	// events go to the list
	gtk_widget_set_can_target (box, FALSE);

	widget = gtk_image_new_from_icon_name ("uget-download-symbolic");
	gtk_image_set_pixel_size (GTK_IMAGE (widget), 64);
	gtk_widget_add_css_class (widget, "uget-hint");
	gtk_box_append (GTK_BOX (box), widget);
	widget = gtk_label_new (_("No downloads"));
	gtk_widget_add_css_class (widget, "uget-empty-title");
	gtk_box_append (GTK_BOX (box), widget);
	widget = gtk_label_new (_("Copy a link, or choose New to add one."));
	gtk_widget_add_css_class (widget, "uget-hint");
	gtk_box_append (GTK_BOX (box), widget);
	return box;
}

static void on_download_items_changed (GListModel* model, guint pos,
                                       guint removed, guint added,
                                       UgtkTraveler* traveler)
{
	gtk_widget_set_visible (traveler->download.hint,
			g_list_model_get_n_items (model) == 0);
}

void  ugtk_traveler_init (UgtkTraveler* traveler, UgtkApp* app)
{
	GtkScrolledWindow*  scroll;

	traveler->app = app;

	// --- state ---
	traveler->state.model = ugtk_node_list_new (NULL, 4, TRUE);
	traveler->state.selection = gtk_single_selection_new (
			G_LIST_MODEL (g_object_ref (traveler->state.model)));
	gtk_single_selection_set_autoselect (traveler->state.selection, FALSE);
	gtk_single_selection_set_can_unselect (traveler->state.selection, TRUE);

	traveler->state.self = ugtk_node_view_new_for_state ();
	traveler->state.view = GTK_LIST_VIEW (traveler->state.self);
	gtk_list_view_set_model (traveler->state.view,
			GTK_SELECTION_MODEL (traveler->state.selection));

	// --- category ---
	traveler->category.model = ugtk_node_tree_new (&app->sorted, FALSE);
	ugtk_node_tree_set_prefix (traveler->category.model, &app->mix, 1);
	traveler->category.selection = gtk_single_selection_new (
			G_LIST_MODEL (g_object_ref (traveler->category.model)));
	gtk_single_selection_set_autoselect (traveler->category.selection, FALSE);
	gtk_single_selection_set_can_unselect (traveler->category.selection, TRUE);

	traveler->category.self = gtk_scrolled_window_new ();
	GtkWidget* cat_view_widget = ugtk_node_view_new_for_category ();
	traveler->category.view = GTK_LIST_VIEW (cat_view_widget);
	gtk_list_view_set_model (traveler->category.view,
			GTK_SELECTION_MODEL (traveler->category.selection));
	gtk_widget_set_size_request (traveler->category.self, 165, 100);
	scroll = GTK_SCROLLED_WINDOW (traveler->category.self);
	gtk_scrolled_window_set_policy (scroll,
			GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child (scroll, GTK_WIDGET (traveler->category.view));

	// --- download ---
	traveler->download.model = ugtk_node_tree_new (NULL, TRUE);
	traveler->download.selection = gtk_multi_selection_new (
			G_LIST_MODEL (g_object_ref (traveler->download.model)));

	traveler->download.self = gtk_scrolled_window_new ();
	GtkWidget* dl_view_widget = ugtk_node_view_new_for_download ();
	traveler->download.view = GTK_COLUMN_VIEW (dl_view_widget);
	gtk_widget_add_css_class (dl_view_widget, "uget-download-list");
	gtk_column_view_set_model (traveler->download.view,
			GTK_SELECTION_MODEL (traveler->download.selection));
	traveler_init_sorter (traveler);
	scroll = GTK_SCROLLED_WINDOW (traveler->download.self);
	gtk_scrolled_window_set_policy (scroll,
			GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child (scroll, GTK_WIDGET (traveler->download.view));

	traveler->download.hint = download_hint_new ();
	g_signal_connect (traveler->download.model, "items-changed",
			G_CALLBACK (on_download_items_changed), traveler);

	// cursor position (must be set before signals fire)
	traveler->state.cursor.pos = -1;
	traveler->category.cursor.pos = -1;
	traveler->download.cursor.pos = -1;

	// signals (must be connected before initial selection)
	g_signal_connect (traveler->state.selection, "selection-changed",
			G_CALLBACK (on_state_selection_changed), traveler);
	g_signal_connect (traveler->category.selection, "selection-changed",
			G_CALLBACK (on_category_selection_changed), traveler);
	g_signal_connect (traveler->download.selection, "selection-changed",
			G_CALLBACK (on_download_selection_changed), traveler);

	// GtkSingleSelection autoselects position 0 during construction
	// (default autoselect=TRUE), so set_selected(0) is a no-op.
	// Manually initialize the state model with the first category node.
	{
		UgetNode* cnode = get_node_at (
				G_LIST_MODEL (traveler->category.model), 0);
		if (cnode) {
			traveler->category.cursor.pos = 0;
			traveler->category.cursor.node = cnode;
			traveler->state.model->root = cnode;
			ugtk_node_list_refresh (traveler->state.model);
		}
	}
	// State model now has items; select first state to populate downloads
	gtk_single_selection_set_selected (traveler->state.selection, 0);
}

void  ugtk_traveler_select_category (UgtkTraveler* traveler,
                                     int nth_category, int nth_state)
{
	if (nth_category >= 0)
		gtk_single_selection_set_selected (traveler->category.selection, nth_category);
	if (nth_state >= 0)
		gtk_single_selection_set_selected (traveler->state.selection, nth_state);
}

void  ugtk_traveler_refresh (UgtkTraveler* traveler)
{
	GtkAdjustment*  vadj;
	gboolean        at_top;
	guint  selected;

	if (traveler->refresh_id) {
		g_source_remove (traveler->refresh_id);
		traveler->refresh_id = 0;
	}

	ugtk_node_tree_refresh (traveler->category.model);
	// position is changed if other category was inserted, removed, or moved
	selected = gtk_single_selection_get_selected (traveler->category.selection);
	if (selected != GTK_INVALID_LIST_POSITION)
		traveler->category.cursor.pos = selected;
	ugtk_node_list_refresh (traveler->state.model);
	// GTK keeps the visible rows, new downloads at the top would be hidden.
	vadj = gtk_scrolled_window_get_vadjustment (
			GTK_SCROLLED_WINDOW (traveler->download.self));
	at_top = gtk_adjustment_get_value (vadj) <= gtk_adjustment_get_lower (vadj);
	ugtk_node_tree_refresh (traveler->download.model);
	if (at_top && g_list_model_get_n_items (G_LIST_MODEL (traveler->download.model)) > 0) {
		gtk_column_view_scroll_to (GTK_COLUMN_VIEW (traveler->download.view),
				0, NULL, GTK_LIST_SCROLL_NONE, NULL);
	}
	traveler_update_cursor (traveler);
	// ugtk_app_init_callback() has been called
	if (traveler->app->action_group)
		ugtk_app_decide_category_sensitive (traveler->app);
}

static gboolean on_refresh_idle (gpointer user_data)
{
	UgtkTraveler* traveler = user_data;

	traveler->refresh_id = 0;
	ugtk_traveler_refresh (traveler);
	return G_SOURCE_REMOVE;
}

void  ugtk_traveler_queue_refresh (UgtkTraveler* traveler)
{
	if (traveler->refresh_id == 0) {
		traveler->refresh_id = g_idle_add_full (G_PRIORITY_HIGH_IDLE,
				on_refresh_idle, traveler, NULL);
	}
}

UgetNode* ugtk_traveler_get_cursor (UgtkTraveler* traveler)
{
	return traveler->download.cursor.node;
}

GList* ugtk_traveler_get_selected (UgtkTraveler* traveler)
{
	GtkBitset*    bitset;
	GtkBitsetIter iter;
	guint         pos;
	guint         nth = 0;
	UgetNode*     node;
	GList*        nodes = NULL;

	if (traveler->refresh_id)
		ugtk_traveler_refresh (traveler);
	if (traveler->download.model->root == NULL)
		return NULL;

	bitset = gtk_selection_model_get_selection (
			GTK_SELECTION_MODEL (traveler->download.selection));
	node = traveler->download.model->root->children;
	if (gtk_bitset_iter_init_first (&iter, bitset, &pos)) {
		do {
			for (;  node && nth < pos;  node = node->next)
				nth++;
			if (node)
				nodes = g_list_prepend (nodes, node);
		} while (gtk_bitset_iter_next (&iter, &pos));
	}
	gtk_bitset_unref (bitset);
	return nodes;
}

gint  ugtk_traveler_move_selected_up (UgtkTraveler* traveler)
{
	UgetNode* node;
	UgetNode* prev;
	UgetNode* top;
	GList*    list;
	GList*    link;
	int       counts = 0;

	UgtkApp* app = (UgtkApp*) traveler->app;
	if (app->setting.download_column.sort.nth != UGTK_NODE_COLUMN_STATE) {
		ugtk_traveler_set_sorting(traveler, TRUE, UGTK_NODE_COLUMN_STATE, GTK_SORT_ASCENDING);
		app->setting.download_column.sort.nth = UGTK_NODE_COLUMN_STATE;
	}

	list = ugtk_traveler_get_selected (traveler);
	list = g_list_reverse (list);
	for (top = NULL, link = list;  link;  link = link->next) {
		node = link->data;
		prev = node->prev;
		if (top == prev) {
			top  = node;
			continue;
		}
		top = node;

		for (;;) {
			if (node->real == NULL || prev->real == NULL)
				break;
			if (node->real->parent != prev->real->parent)
				break;
			node = node->real;
			prev = prev->real;
		}
		uget_node_move (node->parent, prev, node);
		counts++;
	}

	if (counts > 0)
		ugtk_traveler_refresh (traveler);
	g_list_free (list);
	return counts;
}

gint  ugtk_traveler_move_selected_down (UgtkTraveler* traveler)
{
	UgetNode* node;
	UgetNode* next;
	UgetNode* bottom;
	GList*    list;
	GList*    link;
	int       counts = 0;

	UgtkApp* app = (UgtkApp*) traveler->app;
	if (app->setting.download_column.sort.nth != UGTK_NODE_COLUMN_STATE) {
		ugtk_traveler_set_sorting(traveler, TRUE, UGTK_NODE_COLUMN_STATE, GTK_SORT_ASCENDING);
		app->setting.download_column.sort.nth = UGTK_NODE_COLUMN_STATE;
	}

	list = ugtk_traveler_get_selected (traveler);
	for (bottom = NULL, link = list;  link;  link = link->next) {
		node = link->data;
		next = node->next;
		if (bottom == next) {
			bottom  = node;
			continue;
		}
		bottom = node;

		for (;;) {
			if (node->real == NULL || next->real == NULL)
				break;
			if (node->real->parent != next->real->parent)
				break;
			node = node->real;
			next = next->real;
		}
		uget_node_move (node->parent, next->next, node);
		counts++;
	}

	if (counts > 0)
		ugtk_traveler_refresh (traveler);
	g_list_free (list);
	return counts;
}

gint  ugtk_traveler_move_selected_top (UgtkTraveler* traveler)
{
	UgetNode* node;
	UgetNode* sibling;
	UgetNode* top;
	GList*    list;
	GList*    link;
	int       counts = 0;

	UgtkApp* app = (UgtkApp*) traveler->app;
	if (app->setting.download_column.sort.nth != UGTK_NODE_COLUMN_STATE) {
		ugtk_traveler_set_sorting(traveler, TRUE, UGTK_NODE_COLUMN_STATE, GTK_SORT_ASCENDING);
		app->setting.download_column.sort.nth = UGTK_NODE_COLUMN_STATE;
	}

	list = ugtk_traveler_get_selected (traveler);
	list = g_list_reverse (list);
	node = list->data;
	top  = node->parent->children;
	for (link = list;  link;  link = link->next) {
		node = link->data;
		if (top == node) {
			top  = top->next;
			continue;
		}

		sibling = top;
		for (;;) {
			if (node->real == NULL || sibling->real == NULL)
				break;
			if (node->real->parent != sibling->real->parent)
				break;
			node    = node->real;
			sibling = sibling->real;
		}
		uget_node_move (node->parent, sibling, node);
		counts++;
	}

	if (counts > 0)
		ugtk_traveler_refresh (traveler);
	g_list_free (list);
	return counts;
}

gint  ugtk_traveler_move_selected_bottom (UgtkTraveler* traveler)
{
	UgetNode* node;
	UgetNode* sibling;
	UgetNode* bottom;
	GList*    list;
	GList*    link;
	int       counts = 0;

	UgtkApp* app = (UgtkApp*) traveler->app;
	if (app->setting.download_column.sort.nth != UGTK_NODE_COLUMN_STATE) {
		ugtk_traveler_set_sorting(traveler, TRUE, UGTK_NODE_COLUMN_STATE, GTK_SORT_ASCENDING);
		app->setting.download_column.sort.nth = UGTK_NODE_COLUMN_STATE;
	}

	list = ugtk_traveler_get_selected (traveler);
	node = list->data;
	bottom = node->parent->last;
	for (link = list;  link;  link = link->next) {
		node = link->data;
		if (bottom == node) {
			bottom  = bottom->prev;
			continue;
		}

		sibling = bottom;
		for (;;) {
			if (node->real == NULL || sibling->real == NULL)
				break;
			if (node->real->parent != sibling->real->parent)
				break;
			node    = node->real;
			sibling = sibling->real;
		}
		if (sibling->next == node)
			continue;
		uget_node_move (node->parent, sibling->next, node);
		counts++;
	}

	if (counts > 0)
		ugtk_traveler_refresh (traveler);
	g_list_free (list);
	return counts;
}

void  ugtk_traveler_set_sorting (UgtkTraveler*  traveler,
                                 gboolean       sortable,
                                 UgtkNodeColumn nth_col,
                                 GtkSortType    type)
{
	GListModel*          columns;
	GtkColumnViewColumn* column = NULL;
	GtkSorter*           sorter;

	if (nth_col >= UGTK_NODE_N_COLUMNS)
		return;

	if (nth_col <= 0)
		uget_app_set_sorting ((UgetApp*) traveler->app, NULL, FALSE);
	else {
		uget_app_set_sorting ((UgetApp*) traveler->app, compare_funcs[nth_col],
				(type == GTK_SORT_DESCENDING) ? TRUE : FALSE);
	}
	ugtk_traveler_refresh (traveler);

	// show sort indicator, UGTK_NODE_COLUMN_STATE is used for manual order
	columns = gtk_column_view_get_columns (traveler->download.view);
	if (nth_col > UGTK_NODE_COLUMN_STATE)
		column = g_list_model_get_item (columns, nth_col);
	sorter = gtk_column_view_get_sorter (traveler->download.view);
	g_signal_handlers_block_by_func (sorter, on_sorter_changed, traveler);
	gtk_column_view_sort_by_column (traveler->download.view, column, type);
	g_signal_handlers_unblock_by_func (sorter, on_sorter_changed, traveler);
	if (column)
		g_object_unref (column);
}

// ----------------------------------------------------------------------------
// signal handlers

static void on_state_selection_changed (GtkSelectionModel* model, guint pos, guint n_items, UgtkTraveler* traveler)
{
	guint selected;

	selected = gtk_single_selection_get_selected (traveler->state.selection);
	if (selected != GTK_INVALID_LIST_POSITION)
		traveler_set_state (traveler, selected);
}

static void on_category_selection_changed (GtkSelectionModel* model, guint pos, guint n_items, UgtkTraveler* traveler)
{
	guint selected;
	UgetNode* node;

	traveler->category.cursor.pos_last = traveler->category.cursor.pos;
	selected = gtk_single_selection_get_selected (traveler->category.selection);
	if (selected == GTK_INVALID_LIST_POSITION)
		return;

	traveler->category.cursor.pos = selected;
	node = get_node_at (G_LIST_MODEL (traveler->category.model), selected);
	if (node == NULL || traveler->category.cursor.node == node)
		return;
	traveler->category.cursor.node = node;

	// change state.model root and re-select the same state position
	traveler->state.model->root = node;
	ugtk_node_list_refresh (traveler->state.model);
	if (traveler->state.cursor.pos >= 0) {
		gtk_single_selection_set_selected (traveler->state.selection,
				traveler->state.cursor.pos);
	}
}

static void on_download_selection_changed (GtkSelectionModel* model, guint pos, guint n_items, UgtkTraveler* traveler)
{
	traveler_update_cursor (traveler);
}

// user clicked title of column
static void on_sorter_changed (GtkSorter* sorter, GtkSorterChange change, UgtkTraveler* traveler)
{
	struct UgtkDownloadColumnSetting* setting = &traveler->app->setting.download_column;
	GtkColumnViewSorter* cv_sorter = GTK_COLUMN_VIEW_SORTER (sorter);
	GtkColumnViewColumn* column;
	int    nth = UGTK_NODE_COLUMN_STATE;

	column = gtk_column_view_sorter_get_primary_sort_column (cv_sorter);
	if (column)
		nth = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (column), "nth-column"));
	setting->sort.nth = nth;
	setting->sort.type = gtk_column_view_sorter_get_primary_sort_order (cv_sorter);
	ugtk_traveler_set_sorting (traveler, TRUE, nth, setting->sort.type);
}

// Nodes are sorted by UgetApp, sorter only makes title of column clickable.
static void traveler_init_sorter (UgtkTraveler* traveler)
{
	GListModel*          columns;
	GtkColumnViewColumn* column;
	GtkSorter*           sorter;
	guint                nth;

	columns = gtk_column_view_get_columns (traveler->download.view);
	sorter = GTK_SORTER (gtk_custom_sorter_new (NULL, NULL, NULL));
	for (nth = 0;  nth < UGTK_NODE_N_COLUMNS;  nth++) {
		column = g_list_model_get_item (columns, nth);
		gtk_column_view_column_set_sorter (column, sorter);
		g_object_set_data (G_OBJECT (column), "nth-column", GINT_TO_POINTER (nth));
		g_object_unref (column);
	}
	g_object_unref (sorter);
	g_signal_connect (gtk_column_view_get_sorter (traveler->download.view), "changed",
			G_CALLBACK (on_sorter_changed), traveler);
}

static void traveler_set_state (UgtkTraveler* traveler, guint selected)
{
	UgetNode* node;

	traveler->state.cursor.pos_last = traveler->state.cursor.pos;
	traveler->state.cursor.pos = selected;
	node = get_node_at (G_LIST_MODEL (traveler->state.model), selected);
	if (node == NULL || traveler->state.cursor.node == node)
		return;
	traveler->state.cursor.node = node;

	// change download.model root and refresh
	gtk_selection_model_unselect_all (
			GTK_SELECTION_MODEL (traveler->download.selection));
	traveler->download.model->root = node;
	ugtk_traveler_refresh (traveler);
}

// GtkMultiSelection doesn't emit "selection-changed" when selected items
// were removed, so this is also called after updating download.model.
static void traveler_update_cursor (UgtkTraveler* traveler)
{
	GtkBitset*  bitset;
	UgetNode*   node = NULL;
	guint       n_selected;
	int         pos = -1;

	bitset = gtk_selection_model_get_selection (
			GTK_SELECTION_MODEL (traveler->download.selection));
	n_selected = gtk_bitset_get_size (bitset);
	if (n_selected > 0) {
		pos = gtk_bitset_get_nth (bitset, 0);
		node = get_node_at (G_LIST_MODEL (traveler->download.model), pos);
	}
	gtk_bitset_unref (bitset);

	traveler->download.cursor.pos_last = traveler->download.cursor.pos;
	traveler->download.cursor.pos = pos;
	if (traveler->download.cursor.node == node &&
	    traveler->download.n_selected == n_selected)
		return;
	traveler->download.cursor.node = node;
	traveler->download.n_selected = n_selected;
	ugtk_app_download_selection_changed (traveler->app);
}

// ----------------------------------------------------------------------------
// static data

const static UgCompareFunc  compare_funcs[UGTK_NODE_N_COLUMNS] =
{
	(UgCompareFunc) NULL,
	(UgCompareFunc) uget_node_compare_name,
	(UgCompareFunc) uget_node_compare_complete,
	(UgCompareFunc) uget_node_compare_size,
	(UgCompareFunc) uget_node_compare_percent,
	(UgCompareFunc) uget_node_compare_elapsed,
	(UgCompareFunc) uget_node_compare_left,
	(UgCompareFunc) uget_node_compare_speed,
	(UgCompareFunc) uget_node_compare_upload_speed,
	(UgCompareFunc) uget_node_compare_uploaded,
	(UgCompareFunc) uget_node_compare_ratio,
	(UgCompareFunc) uget_node_compare_retry,
	(UgCompareFunc) uget_node_compare_parent_name,
	(UgCompareFunc) uget_node_compare_uri,
	(UgCompareFunc) uget_node_compare_added_time,
	(UgCompareFunc) uget_node_compare_completed_time,
};
