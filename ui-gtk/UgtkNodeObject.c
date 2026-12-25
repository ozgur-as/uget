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

#include <UgtkNodeObject.h>

G_DEFINE_TYPE (UgtkNodeObject, ugtk_node_object, G_TYPE_OBJECT)

// UgetNode* -> UgtkNodeObject*, objects are not referenced by this table.
static GHashTable* node_objects = NULL;
static guint       changed_signal = 0;

static void ugtk_node_object_forget (UgtkNodeObject* self)
{
	if (g_hash_table_lookup (node_objects, self->key) == self)
		g_hash_table_remove (node_objects, self->key);
}

static void ugtk_node_object_finalize (GObject* object)
{
	ugtk_node_object_forget (UGTK_NODE_OBJECT (object));
	G_OBJECT_CLASS (ugtk_node_object_parent_class)->finalize (object);
}

static void ugtk_node_object_class_init (UgtkNodeObjectClass* klass)
{
	G_OBJECT_CLASS (klass)->finalize = ugtk_node_object_finalize;
	node_objects = g_hash_table_new (NULL, NULL);
	changed_signal = g_signal_new ("changed", UGTK_TYPE_NODE_OBJECT,
			G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void ugtk_node_object_init (UgtkNodeObject* self)
{
	self->node = NULL;
	self->key = NULL;
}

static UgtkNodeObject* ugtk_node_object_lookup (UgetNode* node)
{
	if (node_objects == NULL)
		return NULL;
	return g_hash_table_lookup (node_objects, node);
}

UgtkNodeObject* ugtk_node_object_get (UgetNode* node)
{
	UgtkNodeObject* obj;

	obj = ugtk_node_object_lookup (node);
	if (obj)
		g_object_ref (obj);
	else {
		obj = g_object_new (UGTK_TYPE_NODE_OBJECT, NULL);
		obj->key = node;
		g_hash_table_insert (node_objects, node, obj);
	}
	obj->node = node;
	return obj;
}

void  ugtk_node_object_inserted (UgetNode* node)
{
	UgtkNodeObject* obj;

	// node may be inserted again after changing its state or position
	obj = ugtk_node_object_lookup (node);
	if (obj) {
		obj->node = node;
		g_signal_emit (obj, changed_signal, 0);
	}
}

void  ugtk_node_object_removed (UgetNode* node)
{
	UgtkNodeObject* obj;

	obj = ugtk_node_object_lookup (node);
	if (obj)
		obj->node = NULL;
}

void  ugtk_node_object_changed (UgetNode* node)
{
	UgtkNodeObject* obj;

	obj = ugtk_node_object_lookup (node);
	if (obj && obj->node)
		g_signal_emit (obj, changed_signal, 0);
}

void  ugtk_node_object_replace_items (GListModel* model, GPtrArray** items,
                                      GPtrArray* new_items)
{
	GPtrArray*  old_items;
	guint       head, old_tail, new_tail, index;

	old_items = *items;
	old_tail = old_items->len;
	new_tail = new_items->len;
	// skip the same items at head and tail
	for (head = 0;  head < old_tail && head < new_tail;  head++) {
		if (old_items->pdata[head] != new_items->pdata[head])
			break;
	}
	while (old_tail > head && new_tail > head &&
	       old_items->pdata[old_tail-1] == new_items->pdata[new_tail-1])
	{
		old_tail--;
		new_tail--;
	}
	// address of removed node may be used by new node later
	for (index = head;  index < old_tail;  index++) {
		UgtkNodeObject* obj = old_items->pdata[index];
		if (obj->node == NULL)
			ugtk_node_object_forget (obj);
	}

	*items = new_items;
	if (old_tail > head || new_tail > head)
		g_list_model_items_changed (model, head, old_tail - head, new_tail - head);
	g_ptr_array_unref (old_items);
}
