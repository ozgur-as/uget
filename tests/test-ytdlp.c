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

// Check arguments passed to the extractor, a shell script is used as extractor.

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <glib.h>
#include <glib/gstdio.h>

#include <UgString.h>
#include <UgetData.h>
#include <UgetEvent.h>
#include <UgetResolver.h>
#include <UgetPluginYtdlp.h>

#define N_PLUGINS    8

// it writes arguments to the output folder
static const char  script[] =
		"#!/bin/sh\n"
		"for arg in \"$@\"; do\n"
		"  if [ \"$prev\" = -o ]; then echo \"$arg\" >> \"$0.log\"; fi\n"
		"  if [ \"$arg\" = --no-check-certificates ]; then\n"
		"    echo insecure >> \"$0.log\"\n"
		"  fi\n"
		"  prev=$arg\n"
		"done\n";

static void test_output_template(void)
{
	UgetPlugin*  plugin[N_PLUGINS];
	UgetEvent*   event;
	UgetEvent*   next;
	UgetCommon*  common;
	UgInfo*      info[N_PLUGINS];
	char*        folder;
	char*        path;
	char*        log_path;
	char*        text;
	char*        line;
	int          index;

	folder = g_dir_make_tmp("uget-test-XXXXXX", NULL);
	assert(folder != NULL);
	path = g_build_filename(folder, "extractor", NULL);
	log_path = g_strconcat(path, ".log", NULL);
	assert(g_file_set_contents(path, script, -1, NULL));
	assert(g_chmod(path, 0700) == 0);
	uget_resolver_set_path(path);

	for (index = 0;  index < N_PLUGINS;  index++) {
		info[index] = ug_info_new(8, 0);
		common = ug_info_realloc(info[index], UgetCommonInfo);
		common->uri = ug_strdup("http://127.0.0.1/");
		common->format_id = ug_strdup("1");
		common->folder = ug_strdup("/100% (id)s");
		common->file = ug_strdup_printf("%d %%(id)s.mp4", index);
		common->insecure = (index == 0);
		plugin[index] = uget_plugin_new(UgetPluginYtdlpInfo);
		assert(uget_plugin_accept(plugin[index], info[index]));
	}
	for (index = 0;  index < N_PLUGINS;  index++)
		assert(uget_plugin_start(plugin[index]));
	for (index = 0;  index < N_PLUGINS;  index++) {
		while (uget_plugin_sync(plugin[index], info[index]))
			g_usleep(20 * 1000);
		for (event = uget_plugin_pop(plugin[index]);  event;  event = next) {
			next = event->next;
			assert(event->type != UGET_EVENT_ERROR);
			uget_event_free(event);
		}
		uget_plugin_unref(plugin[index]);
		ug_info_unref(info[index]);
	}

	// every download has its own output template
	assert(g_file_get_contents(log_path, &text, NULL, NULL));
	for (index = 0;  index < N_PLUGINS;  index++) {
		line = g_strdup_printf("/100%%%% (id)s/%d %%%%(id)s.%%(ext)s\n", index);
		assert(strstr(text, line));
		g_free(line);
	}
	// only the first one skips the certificate check
	line = strstr(text, "insecure\n");
	assert(line != NULL);
	assert(strstr(line + 1, "insecure\n") == NULL);
	g_free(text);

	uget_resolver_set_path(NULL);
	g_unlink(log_path);
	g_unlink(path);
	g_rmdir(folder);
	g_free(log_path);
	g_free(path);
	g_free(folder);
}

static void test_video_page(void)
{
	assert(uget_resolver_is_video_page("https://www.youtube.com/watch?v=1"));
	assert(uget_resolver_is_video_page("https://m.youtube.com/shorts/1"));
	assert(uget_resolver_is_video_page("https://youtu.be/1"));
	assert(uget_resolver_is_video_page("https://youtu.be/") == FALSE);
	assert(uget_resolver_is_video_page("https://www.youtube.com/") == FALSE);
	assert(uget_resolver_is_video_page("https://notyoutube.com/watch?v=1") == FALSE);
	assert(uget_resolver_is_video_page("https://example.com/watch?v=1") == FALSE);
	assert(uget_resolver_is_video_page("https://example.com/1.zip") == FALSE);
}

static void test_sort_order(void)
{
	char*  order;

	assert(uget_resolver_get_sort_order() == NULL);
	uget_resolver_set_preferred(1080, NULL);
	order = uget_resolver_get_sort_order();
	assert(strcmp(order, "res:1080") == 0);
	g_free(order);
	uget_resolver_set_preferred(720, "mp4");
	order = uget_resolver_get_sort_order();
	assert(strcmp(order, "res:720,ext:mp4") == 0);
	g_free(order);
	uget_resolver_set_preferred(0, "");
	assert(uget_resolver_get_sort_order() == NULL);
}

// download without format id
static void test_no_format(void)
{
	UgetPlugin*  plugin;
	UgetCommon*  common;
	UgInfo*      info;
	char*        folder;
	char*        path;
	char*        log_path;
	char*        text;
	UgetProgress*  progress;

	folder = g_dir_make_tmp("uget-test-XXXXXX", NULL);
	path = g_build_filename(folder, "extractor", NULL);
	log_path = g_strconcat(path, ".log", NULL);
	assert(g_file_set_contents(path,
			"#!/bin/sh\necho \"$@\" > \"$0.log\"\n"
			"echo \"[uget-progress]500|500|1|100%|0\"\nsleep 1\n", -1, NULL));
	assert(g_chmod(path, 0700) == 0);
	uget_resolver_set_path(path);
	uget_resolver_set_preferred(720, "mp4");

	info = ug_info_new(8, 0);
	common = ug_info_realloc(info, UgetCommonInfo);
	common->uri = ug_strdup("https://www.youtube.com/watch?v=1");
	plugin = uget_plugin_new(UgetPluginYtdlpInfo);
	assert(uget_plugin_accept(plugin, info));
	assert(uget_plugin_start(plugin));
	while (uget_plugin_sync(plugin, info))
		g_usleep(20 * 1000);
	progress = ug_info_get(info, UgetProgressInfo);
	assert(progress->percent == 100);
	assert(progress->total == 500);
	assert(progress->elapsed >= 1);
	uget_plugin_unref(plugin);
	ug_info_unref(info);

	assert(g_file_get_contents(log_path, &text, NULL, NULL));
	assert(strstr(text, " -S res:720,ext:mp4 "));
	assert(strstr(text, " -f ") == NULL);
	g_free(text);

	uget_resolver_set_preferred(0, NULL);
	uget_resolver_set_path(NULL);
	g_unlink(log_path);
	g_unlink(path);
	g_rmdir(folder);
	g_free(log_path);
	g_free(path);
	g_free(folder);
}

int main(void)
{
	test_video_page();
	test_sort_order();
	test_no_format();
	test_output_template();
	return 0;
}
