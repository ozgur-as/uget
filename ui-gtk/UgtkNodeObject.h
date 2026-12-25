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

#ifndef UGTK_NODE_OBJECT_H
#define UGTK_NODE_OBJECT_H

#include <gtk/gtk.h>
#include <UgetNode.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UGTK_TYPE_NODE_OBJECT            (ugtk_node_object_get_type ())
#define UGTK_NODE_OBJECT(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), UGTK_TYPE_NODE_OBJECT, UgtkNodeObject))
#define UGTK_IS_NODE_OBJECT(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), UGTK_TYPE_NODE_OBJECT))

typedef struct UgtkNodeObject       UgtkNodeObject;
typedef struct UgtkNodeObjectClass  UgtkNodeObjectClass;

// GObject wrapper for UgetNode*, required by GListModel.
// Each UgetNode has at most one object. It emits "changed" when the data
// of node was changed.
struct UgtkNodeObject
{
	GObject    parent;
	UgetNode*  node;    // NULL if node was removed
	UgetNode*  key;
};

struct UgtkNodeObjectClass
{
	GObjectClass  parent_class;
};

GType            ugtk_node_object_get_type (void);

// return new reference to the object of node
UgtkNodeObject*  ugtk_node_object_get (UgetNode* node);

// functions for UgetNode.notification
void  ugtk_node_object_inserted (UgetNode* node);
void  ugtk_node_object_removed (UgetNode* node);
void  ugtk_node_object_changed (UgetNode* node);

// replace array of UgtkNodeObject in model and emit "items-changed" for the
// different part. This function takes ownership of new_items.
void  ugtk_node_object_replace_items (GListModel* model, GPtrArray** items,
                                      GPtrArray* new_items);

#ifdef __cplusplus
}
#endif

#endif // UGTK_NODE_OBJECT_H
