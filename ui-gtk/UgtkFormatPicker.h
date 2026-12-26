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
 */

// Modal-ish dialog that displays UgetFormat entries and lets the user pick
// one. The result is delivered to a callback so the dialog stays compatible
// with GTK4's async pattern (no gtk_dialog_run).

#ifndef UGTK_FORMAT_PICKER_H
#define UGTK_FORMAT_PICKER_H

#include <gtk/gtk.h>
#include <UgetResolver.h>

#ifdef __cplusplus
extern "C" {
#endif

// Called once with the picked choice, or NULL if the user cancelled. The choice
// is only valid in the callback. The result must remain valid until after the
// callback runs; the picker does NOT take ownership of it.
typedef void (*UgtkFormatPickerCallback)(const UgetFormatChoice* picked,
                                         void* user_data);

// Show the picker. The result is read-only — caller retains ownership and
// must keep it alive until callback fires. The returned window is destroyed
// before the callback runs.
// max_height and preferred_ext are settings of the user, 0 and NULL = best.
GtkWindow*  ugtk_format_picker_show (GtkWindow*               parent,
                                     UgetResolverResult*      result,
                                     int                      max_height,
                                     const char*              preferred_ext,
                                     UgtkFormatPickerCallback callback,
                                     void*                    user_data);

#ifdef __cplusplus
}
#endif

#endif  // UGTK_FORMAT_PICKER_H
