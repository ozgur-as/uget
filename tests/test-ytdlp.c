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

// yt-dlp only warns if it can't start ffmpeg
static void check_no_merge(const char* script)
{
	UgetPlugin*  plugin;
	UgetCommon*  common;
	UgetEvent*   event;
	UgInfo*      info;
	char*        folder;
	char*        path;
	int          has_error = FALSE;

	folder = g_dir_make_tmp("uget-test-XXXXXX", NULL);
	path = g_build_filename(folder, "extractor", NULL);
	assert(g_file_set_contents(path, script, -1, NULL));
	assert(g_chmod(path, 0700) == 0);
	uget_resolver_set_path(path);

	info = ug_info_new(8, 0);
	common = ug_info_realloc(info, UgetCommonInfo);
	common->uri = ug_strdup("https://www.youtube.com/watch?v=1");
	common->format_id = ug_strdup("1+2");
	plugin = uget_plugin_new(UgetPluginYtdlpInfo);
	assert(uget_plugin_accept(plugin, info));
	assert(uget_plugin_start(plugin));
	while (uget_plugin_sync(plugin, info))
		g_usleep(20 * 1000);
	for (event = plugin->events;  event;  event = event->next) {
		assert(event->type != UGET_EVENT_COMPLETED);
		has_error |= (event->type == UGET_EVENT_ERROR);
	}
	assert(has_error);
	uget_plugin_unref(plugin);
	ug_info_unref(info);

	uget_resolver_set_path(NULL);
	g_unlink(path);
	g_rmdir(folder);
	g_free(path);
	g_free(folder);
}

static void test_no_merge(void)
{
	check_no_merge("#!/bin/sh\necho \"WARNING: You have requested merging of multiple "
			"formats but ffmpeg is not installed. The formats won't be merged\"\n"
			"echo \"[uget-progress]500|500|1|100%|0\"\nsleep 1\n");
	// it returns the name of a file that doesn't exist
	check_no_merge("#!/bin/sh\necho \"[uget-progress]500|500|1|100%|0\"\n"
			"echo \"[uget-filepath]$0.webm\"\n");
}

#define VIDEO(id, ext, codec, width, height, fps, size) \
	"{\"format_id\":\"" id "\",\"ext\":\"" ext "\",\"vcodec\":\"" codec "\"," \
	"\"acodec\":\"none\",\"width\":" #width ",\"height\":" #height ",\"fps\":" #fps "," \
	"\"audio_channels\":null,\"language\":null,\"filesize\":" #size "," \
	"\"protocol\":\"https\",\"dynamic_range\":\"SDR\",\"url\":\"http://a/" id "\"}"
#define AUDIO(id, ext, codec, channels, lang, size) \
	"{\"format_id\":\"" id "\",\"ext\":\"" ext "\",\"vcodec\":\"none\"," \
	"\"acodec\":\"" codec "\",\"width\":null,\"height\":null,\"fps\":null," \
	"\"audio_channels\":" #channels ",\"language\":\"" lang "\",\"filesize\":" #size "," \
	"\"protocol\":\"https\",\"url\":\"http://a/" id "\"}"

static void on_resolved(UgetResolverResult* result, void* data)
{
	*(UgetResolverResult**) data = result;
}

// folder has the extractor that prints formats
static UgetResolverResult*  resolve(const char* formats)
{
	UgetResolverResult*  result = NULL;
	char*  folder;
	char*  path;
	char*  json_path;
	char*  json;

	folder = g_dir_make_tmp("uget-test-XXXXXX", NULL);
	path = g_build_filename(folder, "extractor", NULL);
	json_path = g_strconcat(path, ".json", NULL);
	json = g_strdup_printf("{\"title\":\"Title\",\"duration\":100.5,"
			"\"webpage_url_domain\":\"example.com\",\"formats\":[%s]}\n", formats);
	assert(g_file_set_contents(json_path, json, -1, NULL));
	assert(g_file_set_contents(path, "#!/bin/sh\ncat \"$0.json\"\n", -1, NULL));
	assert(g_chmod(path, 0700) == 0);
	uget_resolver_set_path(path);
	uget_resolver_set_ffmpeg_path(path);

	uget_resolver_resolve_async("https://example.com/1", FALSE, NULL,
			on_resolved, &result);
	while (result == NULL)
		g_main_context_iteration(NULL, TRUE);
	assert(result->error == NULL);
	// keep the cached path of ffmpeg
	assert(uget_resolver_get_ffmpeg());

	g_unlink(json_path);
	g_unlink(path);
	g_rmdir(folder);
	g_free(json);
	g_free(json_path);
	g_free(path);
	g_free(folder);
	return result;
}

static void check_choice(GArray* choices, guint index, int quality,
                         const char* video, const char* audio)
{
	UgetFormatChoice*  choice;

	assert(index < choices->len);
	choice = &g_array_index(choices, UgetFormatChoice, index);
	assert(choice->quality == quality);
	assert((video == NULL) == (choice->video == NULL));
	assert((audio == NULL) == (choice->audio == NULL));
	assert(video == NULL || strcmp(choice->video->format_id, video) == 0);
	assert(audio == NULL || strcmp(choice->audio->format_id, audio) == 0);
}

static void test_choices(void)
{
	UgetResolverResult*  result;
	UgetFormatChoice*    choice;
	GArray*  choices;
	char*    selector;

	result = resolve(
			"{\"format_id\":\"sb\",\"ext\":\"mhtml\",\"vcodec\":\"none\",\"acodec\":\"none\"},"
			AUDIO("140-es", "m4a", "mp4a.40.2", 2, "es", 1000) ","
			AUDIO("140", "m4a", "mp4a.40.2", 2, "en", 1000) ","
			AUDIO("251", "webm", "opus", 2, "en", 900) ","
			AUDIO("258", "m4a", "mp4a.40.2", 6, "en", 3000) ","
			VIDEO("160", "mp4", "avc1.4D", 256, 144, 30, 100) ","
			VIDEO("136", "mp4", "avc1.4D", 1280, 720, 30, 4000) ","
			VIDEO("298", "mp4", "avc1.4D", 1280, 720, 60, 5000) ","
			VIDEO("398", "mp4", "av01.0", 1280, 720, 60, 2000) ","
			VIDEO("299", "mp4", "avc1.64", 1920, 804, 60, 8000) ","
			VIDEO("303", "webm", "vp9", 1920, 804, 60, 7000) ","
			VIDEO("315", "webm", "vp9", 3840, 1608, 60, 30000) ","
			VIDEO("401", "mp4", "av01.0", 3840, 1608, 60, 20000));
	assert(result->duration == 100);
	assert(strcmp(result->domain, "example.com") == 0);

	choices = uget_resolver_result_get_choices(result, NULL, FALSE);
	assert(choices->len == 4);
	check_choice(choices, 0, 2160, "401", "140");
	check_choice(choices, 1, 1080, "299", "140");
	check_choice(choices, 2, 720, "298", "140");
	check_choice(choices, 3, 0, NULL, "140");
	assert(uget_format_choices_find(choices, 0) == 0);
	assert(uget_format_choices_find(choices, 1080) == 1);
	assert(uget_format_choices_find(choices, 480) == 2);
	choice = &g_array_index(choices, UgetFormatChoice, 1);
	assert(choice->size == 9000 && choice->estimated == 0);
	assert(uget_format_choice_get_url(choice) == NULL);
	selector = uget_format_choice_get_selector(choice);
	assert(strcmp(selector, "299+140/299+bestaudio/299/"
			"bestvideo[height<=804]+bestaudio/best") == 0);
	g_free(selector);
	selector = uget_format_choice_get_selector(
			&g_array_index(choices, UgetFormatChoice, 3));
	assert(strcmp(selector, "140/bestaudio") == 0);
	g_free(selector);
	g_array_unref(choices);

	choices = uget_resolver_result_get_choices(result, "webm", FALSE);
	check_choice(choices, 0, 2160, "315", "251");
	check_choice(choices, 1, 1080, "303", "251");
	check_choice(choices, 2, 720, "298", "140");
	check_choice(choices, 3, 0, NULL, "251");
	g_array_unref(choices);

	choices = uget_resolver_result_get_choices(result, NULL, TRUE);
	assert(choices->len == 12);
	g_array_unref(choices);
	uget_resolver_result_free(result);

	// Videos with sound. Only the first one can be downloaded by one request.
	result = resolve(
			"{\"format_id\":\"http\",\"ext\":\"mp4\",\"vcodec\":null,\"acodec\":null,"
			"\"height\":480,\"tbr\":800.5,\"protocol\":\"https\",\"url\":\"http://a/v.mp4\"},"
			"{\"format_id\":\"hls\",\"ext\":\"mp4\",\"vcodec\":\"avc1\",\"acodec\":\"mp4a\","
			"\"height\":720,\"protocol\":\"m3u8_native\",\"url\":\"http://a/v.m3u8\"}");
	choices = uget_resolver_result_get_choices(result, "mkv", FALSE);
	assert(choices->len == 2);
	check_choice(choices, 0, 720, "hls", NULL);
	check_choice(choices, 1, 480, "http", NULL);
	choice = &g_array_index(choices, UgetFormatChoice, 0);
	assert(choice->size == 0);
	assert(uget_format_choice_get_url(choice) == NULL);
	choice = &g_array_index(choices, UgetFormatChoice, 1);
	assert(choice->size == 10000000 && choice->estimated);
	assert(strcmp(uget_format_choice_get_url(choice), "http://a/v.mp4") == 0);
	g_array_unref(choices);
	uget_resolver_result_free(result);

	// Video and audio can't be joined without ffmpeg.
	result = resolve(
			AUDIO("140", "m4a", "mp4a.40.2", 2, "en", 1000) ","
			VIDEO("134", "mp4", "avc1.4D", 640, 360, 30, 100) ","
			VIDEO("136", "mp4", "avc1.4D", 1280, 720, 30, 4000) ","
			"{\"format_id\":\"18\",\"ext\":\"mp4\",\"vcodec\":\"avc1\",\"acodec\":\"mp4a\","
			"\"height\":360,\"url\":\"http://a/18\"}");
	choices = uget_resolver_result_get_choices(result, NULL, FALSE);
	check_choice(choices, 1, 360, "134", "140");
	g_array_unref(choices);
	uget_resolver_set_ffmpeg_path("/nonexistent/ffmpeg");
	assert(uget_resolver_get_ffmpeg() == NULL);
	choices = uget_resolver_result_get_choices(result, NULL, FALSE);
	check_choice(choices, 0, 720, "136", "140");
	check_choice(choices, 1, 360, "18", NULL);
	selector = uget_format_choice_get_selector(
			&g_array_index(choices, UgetFormatChoice, 0));
	assert(uget_resolver_format_needs_ffmpeg(selector));
	g_free(selector);
	selector = uget_format_choice_get_selector(
			&g_array_index(choices, UgetFormatChoice, 1));
	assert(uget_resolver_format_needs_ffmpeg(selector) == FALSE);
	g_free(selector);
	g_array_unref(choices);
	uget_resolver_result_free(result);

	uget_resolver_set_ffmpeg_path(NULL);
	uget_resolver_set_path(NULL);
}

int main(void)
{
	test_choices();
	test_video_page();
	test_sort_order();
	test_no_format();
	test_no_merge();
	test_output_template();
	return 0;
}
