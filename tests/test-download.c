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

// Download tests for the curl plug-in. They use a small HTTP server that
// listens on 127.0.0.1 only.

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <glib.h>
#include <glib/gstdio.h>

#include <UgString.h>
#include <UgetData.h>
#include <UgetEvent.h>
#include <UgetFiles.h>
#include <UgetA2cf.h>
#include <UgetPluginCurl.h>

// ----------------------------------------------------------------------------
// HTTP server

#define MAX_ROUTES    8

enum {
	ROUTE_NO_RANGE = 1 << 0,    // ignore header "Range"
	ROUTE_IF_RANGE = 1 << 1,    // handle header "If-Range"
	ROUTE_CHUNKED  = 1 << 2,    // don't send header "Content-Length"
};

typedef struct {
	const char*  path;
	int          status;
	const char*  headers;   // additional header lines
	gint64       size;      // body length
	char         fill;      // body is filled with this character
	int          flags;
	gint64       limit;     // close connection after sending these bytes
	int          delay;     // microseconds between blocks
} Route;

typedef struct {
	int      listen_fd;
	int      port;
} Server;

static Route    routes[MAX_ROUTES];
static GString* requests;       // log of received requests
static GMutex   requests_mutex;

static int  send_all(int fd, const char* data, gsize length)
{
	gssize  n;

	while (length > 0) {
		n = send(fd, data, length, MSG_NOSIGNAL);
		if (n <= 0)
			return FALSE;
		data += n;
		length -= n;
	}
	return TRUE;
}

static void send_body(int fd, Route* route, gint64 beg)
{
	char    buf[16384];
	char    chunk[32];
	gint64  end;
	gsize   length;

	memset(buf, route->fill, sizeof(buf));
	end = route->size;
	if (route->limit && beg + route->limit < end)
		end = beg + route->limit;
	while (beg < end) {
		length = MIN(end - beg, (gint64) sizeof(buf));
		if (route->flags & ROUTE_CHUNKED) {
			g_snprintf(chunk, sizeof(chunk), "%x\r\n", (unsigned int) length);
			send_all(fd, chunk, strlen(chunk));
		}
		if (send_all(fd, buf, length) == FALSE)
			return;
		if (route->flags & ROUTE_CHUNKED)
			send_all(fd, "\r\n", 2);
		beg += length;
		if (route->delay)
			g_usleep(route->delay);
	}
	if ((route->flags & ROUTE_CHUNKED) && end == route->size)
		send_all(fd, "0\r\n\r\n", 5);
}

// value must be freed by g_free()
static char* get_header(const char* request, const char* name)
{
	const char*  line;
	gsize        length = strlen(name);

	for (line = strstr(request, "\r\n");  line;  line = strstr(line, "\r\n")) {
		line += 2;
		if (strncasecmp(line, name, length) == 0 && line[length] == ':') {
			line += length + 1;
			line += strspn(line, " ");
			return g_strndup(line, strcspn(line, "\r\n"));
		}
	}
	return NULL;
}

static void serve_request(int fd, const char* request)
{
	GString*  head;
	Route*    route = NULL;
	char*     path;
	char*     range;
	char*     if_range;
	gint64    beg = 0;
	int       status;
	int       index;

	g_mutex_lock(&requests_mutex);
	g_string_append(requests, request);
	g_mutex_unlock(&requests_mutex);

	path = strchr(request, ' ');
	path = g_strndup(path + 1, strcspn(path + 1, " "));
	for (index = 0;  index < MAX_ROUTES;  index++) {
		if (g_strcmp0(routes[index].path, path) == 0)
			route = &routes[index];
	}
	g_free(path);
	assert(route != NULL);

	range = get_header(request, "Range");
	if_range = get_header(request, "If-Range");
	status = route->status;
	if (range && status == 200 && (route->flags & ROUTE_NO_RANGE) == 0) {
		if ((route->flags & ROUTE_IF_RANGE) == 0 || if_range == NULL ||
		    strstr(route->headers, if_range))
		{
			beg = g_ascii_strtoll(range + strlen("bytes="), NULL, 10);
			status = 206;
		}
	}
	g_free(range);
	g_free(if_range);

	head = g_string_new(NULL);
	g_string_append_printf(head, "HTTP/1.1 %d Test\r\n"
			"Connection: close\r\n%s", status,
			(route->headers) ? route->headers : "");
	if (route->flags & ROUTE_CHUNKED)
		g_string_append(head, "Transfer-Encoding: chunked\r\n");
	else {
		g_string_append_printf(head, "Content-Length: %" G_GINT64_FORMAT
				"\r\n", route->size - beg);
	}
	if (status == 206) {
		g_string_append_printf(head, "Content-Range: bytes %"
				G_GINT64_FORMAT "-%" G_GINT64_FORMAT "/%" G_GINT64_FORMAT
				"\r\n", beg, route->size - 1, route->size);
	}
	g_string_append(head, "\r\n");
	if (send_all(fd, head->str, head->len))
		send_body(fd, route, beg);
	g_string_free(head, TRUE);
}

static gpointer connection_thread(gpointer data)
{
	int       fd = GPOINTER_TO_INT(data);
	GString*  request;
	char      buf[1024];
	gssize    n;

	request = g_string_new(NULL);
	while (strstr(request->str, "\r\n\r\n") == NULL) {
		n = recv(fd, buf, sizeof(buf), 0);
		if (n <= 0)
			break;
		g_string_append_len(request, buf, n);
	}
	if (strstr(request->str, "\r\n\r\n"))
		serve_request(fd, request->str);
	g_string_free(request, TRUE);
	shutdown(fd, SHUT_WR);
	// wait for the client to close
	while (recv(fd, buf, sizeof(buf), 0) > 0)
		;
	close(fd);
	return NULL;
}

static gpointer server_thread(gpointer data)
{
	Server*  server = data;
	int      fd;

	for (;;) {
		fd = accept(server->listen_fd, NULL, NULL);
		if (fd == -1)
			break;
		g_thread_unref(g_thread_new("connection", connection_thread,
				GINT_TO_POINTER(fd)));
	}
	return NULL;
}

static void server_start(Server* server)
{
	struct sockaddr_in  addr;
	socklen_t           length = sizeof(addr);

	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	server->listen_fd = socket(AF_INET, SOCK_STREAM, 0);
	assert(server->listen_fd != -1);
	assert(bind(server->listen_fd, (struct sockaddr*) &addr, length) == 0);
	assert(listen(server->listen_fd, 16) == 0);
	assert(getsockname(server->listen_fd, (struct sockaddr*) &addr, &length) == 0);
	server->port = ntohs(addr.sin_port);
	g_thread_unref(g_thread_new("server", server_thread, server));
}

static Route* set_route(int index, const char* path, int status,
                        const char* headers, gint64 size, char fill)
{
	Route*  route = &routes[index];

	memset(route, 0, sizeof(Route));
	route->path = path;
	route->status = status;
	route->headers = headers;
	route->size = size;
	route->fill = fill;
	return route;
}

// ----------------------------------------------------------------------------
// download

typedef struct {
	int     completed;
	char*   error;      // last error message
} Result;

static Server  server;
static char*   folder;

static UgInfo* create_info(const char* path, const char* file)
{
	UgInfo*      info;
	UgetCommon*  common;

	info = ug_info_new(8, 0);
	common = ug_info_realloc(info, UgetCommonInfo);
	common->uri = ug_strdup_printf("http://127.0.0.1:%d%s", server.port, path);
	common->folder = ug_strdup(folder);
	common->file = (file) ? ug_strdup(file) : NULL;
	common->retry_delay = 0;
	common->retry_limit = 4;
	common->debug_level = 0;
	return info;
}

static void result_clear(Result* result)
{
	g_free(result->error);
	result->error = NULL;
	result->completed = FALSE;
}

static void download(UgInfo* info, Result* result)
{
	UgetPlugin*  plugin;
	UgetEvent*   event;
	UgetEvent*   next;
	int          active;

	result_clear(result);
	g_mutex_lock(&requests_mutex);
	g_string_truncate(requests, 0);
	g_mutex_unlock(&requests_mutex);

	plugin = uget_plugin_new(UgetPluginCurlInfo);
	assert(uget_plugin_accept(plugin, info));
	assert(uget_plugin_start(plugin));
	do {
		g_usleep(50 * 1000);
		active = uget_plugin_sync(plugin, info);
		for (event = uget_plugin_pop(plugin);  event;  event = next) {
			next = event->next;
			if (event->type == UGET_EVENT_COMPLETED)
				result->completed = TRUE;
			else if (event->type == UGET_EVENT_ERROR) {
				g_free(result->error);
				result->error = g_strdup(event->string ? event->string : "");
			}
			uget_event_free(event);
		}
	} while (active);
	uget_plugin_unref(plugin);
}

static int  count_requests(const char* text)
{
	const char*  cur;
	int          count = 0;

	g_mutex_lock(&requests_mutex);
	for (cur = requests->str;  (cur = strstr(cur, text));  cur++)
		count++;
	g_mutex_unlock(&requests_mutex);
	return count;
}

static int  file_exists(const char* name)
{
	char*  path = g_build_filename(folder, name, NULL);
	int    result = g_file_test(path, G_FILE_TEST_EXISTS);

	g_free(path);
	return result;
}

// return TRUE if file has this size and is filled with this character.
static int  file_is_filled(const char* name, gsize size, char fill)
{
	char*  path = g_build_filename(folder, name, NULL);
	char*  data = NULL;
	gsize  length = 0;
	gsize  index = 0;
	int    result = FALSE;

	if (g_file_get_contents(path, &data, &length, NULL) && length == size) {
		while (index < length && data[index] == fill)
			index++;
		result = (index == length);
	}
	g_free(data);
	g_free(path);
	return result;
}

static void create_file(const char* name, const char* text)
{
	char*  path = g_build_filename(folder, name, NULL);

	assert(g_file_set_contents(path, text, -1, NULL));
	g_free(path);
}

static void create_filled(const char* name, gsize size, char fill)
{
	char*  path;
	char*  data;

	path = g_build_filename(folder, name, NULL);
	data = g_malloc(size);
	memset(data, fill, size);
	assert(g_file_set_contents(path, data, size, NULL));
	g_free(data);
	g_free(path);
}

static void clear_folder(void)
{
	GDir*        dir = g_dir_open(folder, 0, NULL);
	const char*  name;
	char*        path;

	while ((name = g_dir_read_name(dir))) {
		path = g_build_filename(folder, name, NULL);
		g_unlink(path);
		g_free(path);
	}
	g_dir_close(dir);
}

// ----------------------------------------------------------------------------
// tests

static void test_rename_existing(void)
{
	// original name and names of the next 2 downloads
	static const char*  names[][3] = {
		{"linux-6.12.tar.gz", "linux-6.12 (1).tar.gz", "linux-6.12 (2).tar.gz"},
		{"my.photo.JPG",      "my.photo (1).JPG",      "my.photo (2).JPG"},
		{"video.mp4",         "video (1).mp4",         "video (2).mp4"},
		{"linux-6.12",        "linux-6.12 (1)",        "linux-6.12 (2)"},
		{"README",            "README (1)",            "README (2)"},
		{".tar.gz",           ".tar (1).gz",           ".tar (2).gz"},
		{".profile",          ".profile (1)",          ".profile (2)"},
	};
	char*    uri;
	int      index;
	Result   result = {0};
	UgInfo*  info;

	for (index = 0;  index < (int) G_N_ELEMENTS(names);  index++) {
		uri = g_strconcat("/", names[index][0], NULL);
		create_file(names[index][0], "old");
		set_route(0, uri, 200, NULL, 100000, 'a');
		info = create_info(uri, NULL);
		download(info, &result);
		assert(result.completed);
		ug_info_unref(info);
		set_route(0, uri, 200, NULL, 100000, 'b');
		info = create_info(uri, NULL);
		download(info, &result);
		assert(result.completed);
		ug_info_unref(info);
		assert(file_is_filled(names[index][0], 100000, 'a') == FALSE);
		assert(file_is_filled(names[index][1], 100000, 'a'));
		assert(file_is_filled(names[index][2], 100000, 'b'));
		clear_folder();
		g_free(uri);
	}

	// name contains printf() conversions
	set_route(0, "/get", 200,
			"Content-Disposition: attachment; filename=\"%s%s%n%99d.bin\"\r\n",
			100000, 'b');
	create_file("%s%s%n%99d.bin", "old");
	create_file("%s%s%n%99d (1).bin", "old");
	info = create_info("/get", NULL);
	download(info, &result);
	assert(result.completed);
	assert(file_is_filled("%s%s%n%99d (2).bin", 100000, 'b'));
	ug_info_unref(info);
	clear_folder();
	result_clear(&result);
}

#define PART_SIZE    (3 * 1024 * 1024)
#define FULL_SIZE    (5 * 1024 * 1024 + 123)

// create partially downloaded file
static UgInfo* create_partial(const char* headers, char fill)
{
	Result       result = {0};
	UgInfo*      info;
	UgetCommon*  common;
	Route*       route;

	route = set_route(0, "/part.bin", 200, headers, FULL_SIZE, fill);
	route->limit = PART_SIZE;
	info = create_info("/part.bin", "part.bin");
	common = ug_info_get(info, UgetCommonInfo);
	common->retry_limit = 1;
	download(info, &result);
	assert(result.completed == FALSE);
	assert(file_exists("part.bin.aria2"));
	common->retry_limit = 4;
	result_clear(&result);
	return info;
}

static void test_resume(void)
{
	Result       result = {0};
	UgInfo*      info;
	UgetCommon*  common;
	Route*       route;
	int          flags;

	// file is the same
	info = create_partial("ETag: \"v1\"\r\n", 'a');
	common = ug_info_get(info, UgetCommonInfo);
	assert(g_strcmp0(common->validator, "\"v1\"") == 0);
	route = set_route(0, "/part.bin", 200, "ETag: \"v1\"\r\n", FULL_SIZE, 'a');
	route->flags = ROUTE_IF_RANGE;
	download(info, &result);
	assert(result.completed);
	assert(count_requests("GET ") == 1);
	assert(count_requests("If-Range: \"v1\"\r\n") == 1);
	assert(file_is_filled("part.bin", FULL_SIZE, 'a'));
	ug_info_unref(info);
	clear_folder();

	// file was changed, server may ignore "If-Range"
	for (flags = 0;  flags <= ROUTE_IF_RANGE;  flags += ROUTE_IF_RANGE) {
		info = create_partial("ETag: \"v1\"\r\n", 'a');
		common = ug_info_get(info, UgetCommonInfo);
		route = set_route(0, "/part.bin", 200, "ETag: \"v2\"\r\n",
				FULL_SIZE, 'b');
		route->flags = flags;
		download(info, &result);
		assert(result.completed);
		assert(file_is_filled("part.bin", FULL_SIZE, 'b'));
		assert(g_strcmp0(common->validator, "\"v2\"") == 0);
		ug_info_unref(info);
		clear_folder();
	}

	// weak ETag can't be used
	info = create_partial("ETag: W/\"v1\"\r\n"
			"Last-Modified: Mon, 01 Jan 2024 00:00:00 GMT\r\n", 'a');
	set_route(0, "/part.bin", 200, "ETag: W/\"v2\"\r\n"
			"Last-Modified: Tue, 02 Jan 2024 00:00:00 GMT\r\n", FULL_SIZE, 'b');
	download(info, &result);
	assert(result.completed);
	assert(count_requests("If-Range: Mon, 01 Jan 2024 00:00:00 GMT\r\n") == 1);
	assert(file_is_filled("part.bin", FULL_SIZE, 'b'));
	ug_info_unref(info);
	clear_folder();

	// data saved by older version
	info = create_partial("ETag: \"v1\"\r\n", 'a');
	common = ug_info_get(info, UgetCommonInfo);
	ug_free(common->validator);
	common->validator = NULL;
	set_route(0, "/part.bin", 200, "ETag: \"v1\"\r\n", FULL_SIZE, 'a');
	download(info, &result);
	assert(result.completed);
	assert(count_requests("GET ") == 1);
	assert(count_requests("If-Range") == 0);
	assert(count_requests("Range: bytes=") == 1);
	assert(file_is_filled("part.bin", FULL_SIZE, 'a'));
	ug_info_unref(info);
	clear_folder();
	result_clear(&result);
}

// All data were saved, but program was stopped before file was completed.
static void test_resume_finished(void)
{
	Result       result = {0};
	UgetA2cf     ctrl = {0};
	UgInfo*      info;
	UgetCommon*  common;
	char*        path;
	int          is_new;

	for (is_new = FALSE;  is_new <= TRUE;  is_new++) {
		info = create_partial(NULL, 'a');
		set_route(0, "/part.bin", 200, NULL, FULL_SIZE, 'a');
		if (is_new) {
			// add the same URI again
			ug_info_unref(info);
			info = create_info("/part.bin", NULL);
		}
		create_filled("part.bin", FULL_SIZE, 'a');
		path = g_build_filename(folder, "part.bin.aria2", NULL);
		assert(uget_a2cf_load(&ctrl, path));
		uget_a2cf_fill(&ctrl, 0, FULL_SIZE);
		assert(uget_a2cf_completed(&ctrl) == FULL_SIZE);
		assert(uget_a2cf_save(&ctrl, path));
		uget_a2cf_clear(&ctrl);
		g_free(path);

		download(info, &result);
		assert(result.error == NULL);
		assert(result.completed);
		common = ug_info_get(info, UgetCommonInfo);
		assert(g_strcmp0(common->file, "part.bin") == 0);
		assert(file_is_filled("part.bin", FULL_SIZE, 'a'));
		assert(file_exists("part.bin.aria2") == FALSE);
		ug_info_unref(info);
		clear_folder();
	}
	result_clear(&result);
}

// server doesn't send file size when resuming
static void test_resume_unknown_size(void)
{
	Result       result = {0};
	UgInfo*      info;
	UgetCommon*  common;
	Route*       route;
	int          flags;

	for (flags = 0;  flags <= ROUTE_NO_RANGE;  flags += ROUTE_NO_RANGE) {
		info = create_partial(NULL, 'a');
		common = ug_info_get(info, UgetCommonInfo);
		// new file is larger than the old one
		route = set_route(0, "/part.bin", 200, NULL, FULL_SIZE + 100000, 'b');
		route->flags = ROUTE_CHUNKED | flags;
		download(info, &result);
		assert(result.completed);
		assert(file_is_filled(common->file, FULL_SIZE + 100000, 'b'));
		ug_info_unref(info);
		clear_folder();
	}
	result_clear(&result);
}

static int  folder_is_empty(void)
{
	GDir*  dir = g_dir_open(folder, 0, NULL);
	int    result = (g_dir_read_name(dir) == NULL);

	g_dir_close(dir);
	return result;
}

// All segments must use the redirected URL. Login data and cookie must not
// be sent to other server.
static void test_redirect_split(void)
{
	static Server  server2;
	const gint64   size = 40 * 1024 * 1024;
	Result       result = {0};
	UgInfo*      info;
	UgetCommon*  common;
	UgetHttp*    http;
	Route*       route;
	char*        headers[2];
	int          index;
	int          count;

	server_start(&server2);
	headers[0] = g_strdup("Location: /big.bin\r\n");
	headers[1] = g_strdup_printf("Location: http://127.0.0.1:%d/big.bin\r\n",
			server2.port);
	for (index = 0;  index < 2;  index++) {
		set_route(0, "/get", 302, headers[index], 0, 0);
		route = set_route(1, "/big.bin", 200, NULL, size, 'c');
		route->delay = 5000;
		info = create_info("/get", NULL);
		common = ug_info_get(info, UgetCommonInfo);
		common->max_connections = 2;
		common->user = ug_strdup("user");
		common->password = ug_strdup("password");
		http = ug_info_realloc(info, UgetHttpInfo);
		http->cookie_data = ug_strdup("id=1");
		http->redirection_limit = 5;
		download(info, &result);
		assert(result.completed);
		assert(file_is_filled("big.bin", size, 'c'));
		assert(count_requests("GET /get ") == 1);
		assert(count_requests("GET /big.bin ") > 1);
		count = (index == 0) ? count_requests("GET ") : 1;
		assert(count_requests("Authorization: ") == count);
		assert(count_requests("Cookie: ") == count);
		ug_info_unref(info);
		g_free(headers[index]);
		clear_folder();
	}
	result_clear(&result);
}

static void test_redirect_error(void)
{
	Result   result = {0};
	UgInfo*  info;
	char*    headers[2];
	int      index;

	headers[0] = g_strdup("Location: /gone\r\n");
	headers[1] = g_strdup_printf("Location: http://127.0.0.1:%d/gone\r\n",
			server.port);
	for (index = 0;  index < 2;  index++) {
		set_route(0, "/get", 302, headers[index], 0, 0);
		set_route(1, "/gone", 404, NULL, 1000, 'e');
		info = create_info("/get", NULL);
		download(info, &result);
		assert(result.completed == FALSE);
		assert(strstr(result.error, "404"));
		assert(folder_is_empty());
		ug_info_unref(info);
		g_free(headers[index]);
	}
	result_clear(&result);
}

static void test_empty_file(void)
{
	Result   result = {0};
	UgInfo*  info;

	set_route(0, "/empty.txt", 200, NULL, 0, 0);
	info = create_info("/empty.txt", NULL);
	download(info, &result);
	assert(result.completed);
	assert(file_exists("empty.txt"));
	assert(file_is_filled("empty.txt", 0, 0));
	assert(file_exists("empty.txt.aria2") == FALSE);
	// don't overwrite existing file
	ug_info_unref(info);
	create_file("empty.txt", "old");
	info = create_info("/empty.txt", NULL);
	download(info, &result);
	assert(result.completed);
	assert(file_is_filled("empty (1).txt", 0, 0));
	assert(file_is_filled("empty.txt", 0, 0) == FALSE);
	ug_info_unref(info);
	clear_folder();
	result_clear(&result);
}

// ----------------------------------------------------------------------------
// main

int main(void)
{
	requests = g_string_new(NULL);
	folder = g_dir_make_tmp("uget-test-XXXXXX", NULL);
	assert(folder != NULL);
	server_start(&server);
	uget_plugin_global_set(UgetPluginCurlInfo, UGET_PLUGIN_GLOBAL_INIT, (void*) TRUE);

	test_rename_existing();
	test_resume();
	test_resume_finished();
	test_resume_unknown_size();
	test_redirect_error();
	test_redirect_split();
	test_empty_file();

	uget_plugin_global_set(UgetPluginCurlInfo, UGET_PLUGIN_GLOBAL_INIT, (void*) FALSE);
	g_rmdir(folder);
	g_free(folder);
	return 0;
}
