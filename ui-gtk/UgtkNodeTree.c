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

// GListModel implementation for UgetNode children (with optional prefix).

#include <UgtkNodeTree.h>
#include <UgtkNodeObject.h>

// GListModel interface
static GType    list_model_get_item_type (GListModel* list);
static guint    list_model_get_n_items   (GListModel* list);
static gpointer list_model_get_item      (GListModel* list, guint position);

static void ugtk_node_tree_list_model_init (GListModelInterface* iface)
{
	iface->get_item_type = list_model_get_item_type;
	iface->get_n_items   = list_model_get_n_items;
	iface->get_item      = list_model_get_item;
}

G_DEFINE_TYPE_WITH_CODE (UgtkNodeTree, ugtk_node_tree, G_TYPE_OBJECT,
	G_IMPLEMENT_INTERFACE (G_TYPE_LIST_MODEL, ugtk_node_tree_list_model_init))

static void ugtk_node_tree_finalize (GObject* object)
{
	g_ptr_array_unref (UGTK_NODE_TREE (object)->items);
	G_OBJECT_CLASS (ugtk_node_tree_parent_class)->finalize (object);
}

static void ugtk_node_tree_class_init (UgtkNodeTreeClass* klass)
{
	G_OBJECT_CLASS (klass)->finalize = ugtk_node_tree_finalize;
}

static void ugtk_node_tree_init (UgtkNodeTree* utree)
{
	utree->root = NULL;
	utree->use_base = FALSE;
	utree->items = g_ptr_array_new_with_free_func (g_object_unref);
	utree->prefix.root = NULL;
	utree->prefix.len = 0;
}

// --- helpers ---

static gint ugtk_node_tree_prefix_count (UgtkNodeTree* utree)
{
	gint n;

	if (utree->prefix.root == NULL)
		return 0;
	n = utree->prefix.len;
	if (n > utree->prefix.root->n_children || n == 0)
		n = utree->prefix.root->n_children;
	return n;
}

// --- GListModel interface ---

static GType list_model_get_item_type (GListModel* list)
{
	return UGTK_TYPE_NODE_OBJECT;
}

static guint list_model_get_n_items (GListModel* list)
{
	return UGTK_NODE_TREE (list)->items->len;
}

static gpointer list_model_get_item (GListModel* list, guint position)
{
	GPtrArray* items = UGTK_NODE_TREE (list)->items;

	if (position >= items->len)
		return NULL;
	return g_object_ref (items->pdata[position]);
}

// --- public API ---

UgtkNodeTree* ugtk_node_tree_new (UgetNode* root, gboolean use_base)
{
	UgtkNodeTree* utree;

	utree = g_object_new (UGTK_TYPE_NODE_TREE, NULL);
	utree->root = root;
	utree->use_base = use_base;
	ugtk_node_tree_refresh (utree);
	return utree;
}

void ugtk_node_tree_set_prefix (UgtkNodeTree* utree, UgetNode* prefix_root, gint prefix_len)
{
	utree->prefix.root = prefix_root;
	utree->prefix.len = prefix_len;
	ugtk_node_tree_refresh (utree);
}

void ugtk_node_tree_refresh (UgtkNodeTree* utree)
{
	GPtrArray* items;
	UgetNode*  node;
	gint       n;

	items = g_ptr_array_new_with_free_func (g_object_unref);
	n = ugtk_node_tree_prefix_count (utree);
	if (n > 0) {
		for (node = utree->prefix.root->children;  node && n > 0;  node = node->next, n--)
			g_ptr_array_add (items, ugtk_node_object_get (node));
	}
	if (utree->root) {
		for (node = utree->root->children;  node;  node = node->next) {
			g_ptr_array_add (items, ugtk_node_object_get (
					(utree->use_base) ? node->base : node));
		}
	}
	ugtk_node_object_replace_items (G_LIST_MODEL (utree), &utree->items, items);
}
