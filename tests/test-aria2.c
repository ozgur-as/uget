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

// Tests for the aria2 plug-in. They use a script instead of aria2c and a
// minimal JSON-RPC server that listens on 127.0.0.1 only.

#undef NDEBUG
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <glib.h>
#include <glib/gstdio.h>

#include <UgString.h>
#include <UgetData.h>
#include <UgetEvent.h>
#include <UgetPluginAria2.h>

static char*  folder;

// ----------------------------------------------------------------------------
// JSON-RPC server

static GString* removed;       // log of aria2.remove
static int      n_status;      // number of aria2.tellStatus
static GMutex   server_mutex;

static void add_response(GString* response, const char* id, const char* end)
{
	const char*  result = "\"OK\"";
	const char*  method;
	const char*  params;

	method = strstr(id, "\"method\":\"aria2.");
	assert(method && method < end);
	method += strlen("\"method\":\"aria2.");
	params = strstr(method, "\"params\":");

	g_mutex_lock(&server_mutex);
	if (g_str_has_prefix(method, "addMetalink"))
		result = "[\"gid1\",\"gid2\",\"gid3\"]";
	else if (g_str_has_prefix(method, "tellStatus")) {
		result = "{\"status\":\"active\",\"totalLength\":\"9\","
				"\"completedLength\":\"1\",\"uploadLength\":\"0\","
				"\"downloadSpeed\":\"1\",\"uploadSpeed\":\"0\"}";
		n_status++;
	}
	else if (g_str_has_prefix(method, "remove")) {
		g_string_append_len(removed, params, strcspn(params, "]") + 1);
		g_string_append_c(removed, '\n');
	}
	g_mutex_unlock(&server_mutex);

	if (response->len > 1)
		g_string_append_c(response, ',');
	g_string_append_printf(response,
			"{\"jsonrpc\":\"2.0\",\"id\":%d,\"result\":%s}", atoi(id), result);
}

static void serve_request(int fd, const char* body)
{
	GString*     response;
	GString*     head;
	const char*  id;
	const char*  next;

	response = g_string_new("[");
	for (id = strstr(body, "\"id\":");  id;  id = next) {
		id += strlen("\"id\":");
		next = strstr(id, "\"id\":");
		add_response(response, id, (next) ? next : id + strlen(id));
	}
	g_string_append_c(response, ']');
	// single request is not an array
	if (body[0] != '[') {
		g_string_erase(response, 0, 1);
		g_string_truncate(response, response->len - 1);
	}

	head = g_string_new(NULL);
	g_string_printf(head, "HTTP/1.1 200 OK\r\nConnection: close\r\n"
			"Content-Length: %d\r\n\r\n%s", (int) response->len, response->str);
	assert(send(fd, head->str, head->len, MSG_NOSIGNAL) == (gssize) head->len);
	g_string_free(head, TRUE);
	g_string_free(response, TRUE);
}

static gpointer server_thread(gpointer data)
{
	int       listen_fd = GPOINTER_TO_INT(data);
	int       fd;
	GString*  request;
	char*     body;
	char*     length;
	char      buf[4096];
	gssize    n;

	while ((fd = accept(listen_fd, NULL, NULL)) != -1) {
		request = g_string_new(NULL);
		while ((n = recv(fd, buf, sizeof(buf), 0)) > 0) {
			g_string_append_len(request, buf, n);
			body = strstr(request->str, "\r\n\r\n");
			if (body == NULL)
				continue;
			body += 4;
			length = strstr(request->str, "Content-Length: ");
			assert(length != NULL);
			if ((int) strlen(body) >= atoi(length + strlen("Content-Length: "))) {
				serve_request(fd, body);
				break;
			}
		}
		g_string_free(request, TRUE);
		close(fd);
	}
	return NULL;
}

// return port
static int  server_start(void)
{
	struct sockaddr_in  addr;
	socklen_t           length = sizeof(addr);
	int                 fd;

	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	fd = socket(AF_INET, SOCK_STREAM, 0);
	assert(fd != -1);
	assert(bind(fd, (struct sockaddr*) &addr, length) == 0);
	assert(listen(fd, 16) == 0);
	assert(getsockname(fd, (struct sockaddr*) &addr, &length) == 0);
	g_thread_unref(g_thread_new("server", server_thread, GINT_TO_POINTER(fd)));
	return ntohs(addr.sin_port);
}

// ----------------------------------------------------------------------------
// tests

static const char  script[] =
		"#!/bin/sh\n"
		"if [ -e /dev/fd/$2 ]; then\n"
		"  echo open > \"$0.tmp\"\n"
		"else\n"
		"  echo closed > \"$0.tmp\"\n"
		"fi\n"
		"mv \"$0.tmp\" \"$0.log\"\n";

static void test_launch(void)
{
	const UgetPluginInfo*  pinfo = UgetPluginAria2Info;
	char*  path;
	char*  log_path;
	char*  args;
	char*  text = NULL;
	int    fd[2];
	int    count;

	path = g_build_filename(folder, "aria2c", NULL);
	log_path = g_strconcat(path, ".log", NULL);
	assert(g_file_set_contents(path, script, -1, NULL));
	assert(g_chmod(path, 0700) == 0);
	assert(pipe(fd) == 0);
	args = g_strdup_printf("--fd %d", fd[0]);

	uget_plugin_global_set(pinfo, UGET_PLUGIN_ARIA2_GLOBAL_ARGUMENT, args);
	uget_plugin_global_set(pinfo, UGET_PLUGIN_ARIA2_GLOBAL_PATH, "/nonexistent");
	assert(uget_plugin_global_set(pinfo, UGET_PLUGIN_ARIA2_GLOBAL_LAUNCH,
			(void*) TRUE) == UGET_RESULT_ERROR);
	uget_plugin_global_set(pinfo, UGET_PLUGIN_ARIA2_GLOBAL_PATH, path);
	assert(uget_plugin_global_set(pinfo, UGET_PLUGIN_ARIA2_GLOBAL_LAUNCH,
			(void*) TRUE) == UGET_RESULT_OK);

	for (count = 0;  count < 100 && text == NULL;  count++) {
		g_usleep(50 * 1000);
		g_file_get_contents(log_path, &text, NULL, NULL);
	}
	assert(g_strcmp0(text, "closed\n") == 0);
	// no zombie process
	g_usleep(200 * 1000);
	assert(waitpid(-1, NULL, WNOHANG) == -1 && errno == ECHILD);

	close(fd[0]);
	close(fd[1]);
	g_unlink(log_path);
	g_unlink(path);
	g_free(text);
	g_free(args);
	g_free(log_path);
	g_free(path);
}

static UgInfo* create_info(const char* uri)
{
	UgInfo*      info;
	UgetCommon*  common;

	info = ug_info_new(8, 0);
	common = ug_info_realloc(info, UgetCommonInfo);
	common->uri = ug_strdup(uri);
	common->folder = ug_strdup(folder);
	return info;
}

static void free_events(UgetPlugin* plugin)
{
	UgetEvent*  event;
	UgetEvent*  next;

	for (event = uget_plugin_pop(plugin);  event;  event = next) {
		next = event->next;
		uget_event_free(event);
	}
}

static void test_file_uri(void)
{
	UgetPlugin*  plugin;
	UgInfo*      info;
	char*        path;
	char*        uri[3];
	int          index;

	path = g_build_filename(folder, "a b+c.torrent", NULL);
	assert(g_file_set_contents(path, "d8:announce3:abce", -1, NULL));
	uri[0] = g_strdup(path);
	uri[1] = g_filename_to_uri(path, NULL, NULL);
	uri[2] = g_strconcat("file://", folder, "/missing.torrent", NULL);
	for (index = 0;  index < 3;  index++) {
		info = create_info(uri[index]);
		plugin = uget_plugin_new(UgetPluginAria2Info);
		assert(uget_plugin_accept(plugin, info) == (index < 2));
		free_events(plugin);
		uget_plugin_unref(plugin);
		ug_info_unref(info);
		g_free(uri[index]);
	}
	g_unlink(path);
	g_free(path);
}

static void test_stop_metalink(void)
{
	UgetPlugin*  plugin;
	UgInfo*      info;
	char*        path;
	int          count;

	path = g_build_filename(folder, "test.metalink", NULL);
	assert(g_file_set_contents(path, "<?xml version=\"1.0\"?>", -1, NULL));
	info = create_info(path);
	plugin = uget_plugin_new(UgetPluginAria2Info);
	assert(uget_plugin_accept(plugin, info));
	assert(uget_plugin_start(plugin));
	for (count = 0;  count < 200 && g_atomic_int_get(&n_status) == 0;  count++) {
		uget_plugin_sync(plugin, info);
		free_events(plugin);
		g_usleep(50 * 1000);
	}
	assert(g_atomic_int_get(&n_status) > 0);

	uget_plugin_stop(plugin);
	while (uget_plugin_get_state(plugin))
		g_usleep(50 * 1000);
	free_events(plugin);
	uget_plugin_unref(plugin);
	ug_info_unref(info);

	// aria2.remove accepts only one gid
	g_mutex_lock(&server_mutex);
	assert(strcmp(removed->str,
			"\"params\":[\"gid1\"]\n"
			"\"params\":[\"gid2\"]\n"
			"\"params\":[\"gid3\"]\n") == 0);
	g_mutex_unlock(&server_mutex);
	g_unlink(path);
	g_free(path);
}

// ----------------------------------------------------------------------------
// main

int main(void)
{
	char*  uri;

	removed = g_string_new(NULL);
	folder = g_dir_make_tmp("uget-test-XXXXXX", NULL);
	assert(folder != NULL);
	uri = g_strdup_printf("http://127.0.0.1:%d/jsonrpc", server_start());
	uget_plugin_global_set(UgetPluginAria2Info, UGET_PLUGIN_GLOBAL_INIT, (void*) TRUE);
	uget_plugin_global_set(UgetPluginAria2Info, UGET_PLUGIN_ARIA2_GLOBAL_URI, uri);
	g_free(uri);

	test_launch();
	test_file_uri();
	test_stop_metalink();

	uget_plugin_global_set(UgetPluginAria2Info, UGET_PLUGIN_GLOBAL_INIT, (void*) FALSE);
	g_rmdir(folder);
	g_free(folder);
	return 0;
}
