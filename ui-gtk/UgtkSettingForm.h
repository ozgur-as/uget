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


#ifndef UGTK_SETTING_FORM_H
#define UGTK_SETTING_FORM_H

#include <gtk/gtk.h>
#include <UgtkSetting.h>

#ifdef __cplusplus
extern "C" {
#endif


// ----------------------------------------------------------------------------
// UgtkClipboardForm
struct UgtkClipboardForm
{
	GtkWidget*    self;

	GtkTextBuffer*      buffer;
	GtkSwitch*     monitor;
	GtkSwitch*     quiet;
	// add download to Nth category
	GtkSpinButton*		nth_spin;

	// Monitor media website address
	GtkSwitch*     website;
};

void  ugtk_clipboard_form_init (struct UgtkClipboardForm* cbform);
void  ugtk_clipboard_form_set (struct UgtkClipboardForm* cbform, UgtkSetting* setting);
void  ugtk_clipboard_form_get (struct UgtkClipboardForm* cbform, UgtkSetting* setting);

// ----------------------------------------------------------------------------
// UgtkUserInterfaceForm
struct UgtkUserInterfaceForm
{
	GtkWidget*    self;

	GtkSwitch*     confirm_exit;
	GtkSwitch*     confirm_delete;
	GtkSwitch*     show_trayicon;
	GtkSwitch*     start_in_tray;
	GtkSwitch*     close_to_tray;
	GtkSwitch*     start_in_offline_mode;
	GtkSwitch*     start_notification;
	GtkSwitch*     sound_notification;
	GtkSwitch*     apply_recent;
};

void  ugtk_user_interface_form_init (struct UgtkUserInterfaceForm* uiform);
void  ugtk_user_interface_form_set (struct UgtkUserInterfaceForm* uiform, UgtkSetting* setting);
void  ugtk_user_interface_form_get (struct UgtkUserInterfaceForm* uiform, UgtkSetting* setting);

// ----------------------------------------------------------------------------
// UgtkBandwidthForm

struct UgtkBandwidthForm
{
	GtkWidget*  self;

	GtkSpinButton*    upload;
	GtkSpinButton*    download;
};

void  ugtk_bandwidth_form_init (struct UgtkBandwidthForm* bwform);
void  ugtk_bandwidth_form_set (struct UgtkBandwidthForm* bwform, UgtkSetting* setting);
void  ugtk_bandwidth_form_get (struct UgtkBandwidthForm* bwform, UgtkSetting* setting);

// ----------------------------------------------------------------------------
// UgtkCompletionForm
struct UgtkCompletionForm
{
	GtkWidget*  self;

	GtkEntry*   command;
	GtkEntry*   on_error;
};

void  ugtk_completion_form_init (struct UgtkCompletionForm* csform);
void  ugtk_completion_form_set (struct UgtkCompletionForm* csform, UgtkSetting* setting);
void  ugtk_completion_form_get (struct UgtkCompletionForm* csform, UgtkSetting* setting);

// ----------------------------------------------------------------------------
// UgtkAutoSaveForm
struct UgtkAutoSaveForm
{
	GtkWidget*  self;

	// auto save and interval
	GtkSwitch*   enable;
	GtkSpinButton*    interval_spin;
};

void  ugtk_auto_save_form_init (struct UgtkAutoSaveForm* asform);
void  ugtk_auto_save_form_set (struct UgtkAutoSaveForm* asform, UgtkSetting* setting);
void  ugtk_auto_save_form_get (struct UgtkAutoSaveForm* asform, UgtkSetting* setting);

// ----------------------------------------------------------------------------
// UgtkUpdateForm
struct UgtkUpdateForm
{
	GtkWidget*  self;
	GtkSwitch*  enable;
};

void  ugtk_update_form_init (struct UgtkUpdateForm* upform);
void  ugtk_update_form_set (struct UgtkUpdateForm* upform, UgtkSetting* setting);
void  ugtk_update_form_get (struct UgtkUpdateForm* upform, UgtkSetting* setting);

// ----------------------------------------------------------------------------
// UgtkCommandlineForm
struct UgtkCommandlineForm
{
	GtkWidget*  self;

	// --quiet
	GtkSwitch*     quiet;
	// --category-index
	GtkSpinButton*      index_spin;
};

void  ugtk_commandline_form_init (struct UgtkCommandlineForm* clform);
void  ugtk_commandline_form_set (struct UgtkCommandlineForm* clform, UgtkSetting* setting);
void  ugtk_commandline_form_get (struct UgtkCommandlineForm* clform, UgtkSetting* setting);

// ----------------------------------------------------------------------------
// UgtkProgramForm  (program that is not part of uGet)
struct UgtkProgramForm
{
	GtkEntry*    path;
	GtkWidget*   status;   // visible if the program was not found
#ifdef _WIN32
	GtkWidget*   command;  // command to install it
#endif
};

// ----------------------------------------------------------------------------
// UgtkPluginForm
struct UgtkPluginForm
{
	GtkWidget*  self;

	GtkDropDown*        order;

	// Aria2 options
	GtkSwitch*     launch;
	GtkSwitch*     shutdown;
	GtkEntry*           uri;
	GtkEntry*           token;
	GtkWidget*          local;  // options for launching
	struct UgtkProgramForm  program;
	GtkTextBuffer*      args_buffer;
	// Speed Limits for Aria2
	GtkSpinButton*      upload;    // KiB/s
	GtkSpinButton*      download;  // KiB/s
};

void  ugtk_plugin_form_init (struct UgtkPluginForm* psform);
void  ugtk_plugin_form_set (struct UgtkPluginForm* psform, UgtkSetting* setting);
void  ugtk_plugin_form_get (struct UgtkPluginForm* psform, UgtkSetting* setting);

// ----------------------------------------------------------------------------
// UgtkResolverForm  (external URL extractor settings)
struct UgtkResolverForm
{
	GtkWidget*       self;
	GtkSwitch*  enable;
	GtkDropDown*     max_height;
	GtkDropDown*     preferred_ext;
	GtkSwitch*  auto_pick;
	struct UgtkProgramForm  ytdlp;
	struct UgtkProgramForm  ffmpeg;
};

void  ugtk_resolver_form_init (struct UgtkResolverForm* rform);
void  ugtk_resolver_form_set  (struct UgtkResolverForm* rform, UgtkSetting* setting);
void  ugtk_resolver_form_get  (struct UgtkResolverForm* rform, UgtkSetting* setting);

#ifdef __cplusplus
}
#endif

#endif // End of UGTK_SETTING_FORM_H
