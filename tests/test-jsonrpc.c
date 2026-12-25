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

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <UgString.h>
#include <UgStdio.h>
#include <UgFileUtil.h>
#include <UgSocket.h>
#include <UgJsonrpc.h>
#include <UgJsonrpcCurl.h>
#include <UgJsonrpcSocket.h>

#include <UgetAria2.h>
#include <UgetRpc.h>
#include <curl/curl.h>

#if defined _WIN32 || defined _WIN64
#include <winsock2.h>
#else
#include <unistd.h>    // sleep()
#include <sys/resource.h>
#include <sys/time.h>
#endif

#if defined _WIN32 || defined _WIN64
#define  ug_sleep                 Sleep
#else
#define  ug_sleep(millisecond)    usleep (millisecond * 1000)
#endif

static void socket_receiver (UgSocketServer* server,
                             SOCKET  client_fd, void* data)
{
	char  buf[5];

	ug_socket_server_ref (server);

//	ug_socket_recv (client_fd, buf, 5, 0);
	recv (client_fd, buf, 5, 0);
	puts ("socket server: get ping");
//	ug_socket_send (client_fd, "pong", 4, 0);
	send (client_fd, "pong", 4, 0);

//	ug_socket_close (client_fd);
	closesocket (client_fd);

	ug_socket_server_unref (server);
}

void test_socket_server_client (SOCKET server_fd, SOCKET client_fd)
{
	UgSocketServer*  server;
	char             buf[5];

	server = ug_socket_server_new (server_fd);
	ug_socket_server_set_receiver (server, socket_receiver, NULL);
	ug_socket_server_start (server);

	// --- client begin ---
//	ug_socket_send (client_fd, "ping", 4, 0);
	send (client_fd, "ping", 4, 0);
//	ug_socket_recv (client_fd, buf, 5, 0);
	recv (client_fd, buf, 5, 0);
	puts ("socket client: get pong");

//	ug_socket_close (client_fd);
//	close (client_fd);
	closesocket (client_fd);
	// --- client end ---

	ug_socket_server_stop (server);
	ug_socket_server_unref (server);
}

void test_socket (void)
{
	SOCKET server_fd;
	SOCKET client_fd;

	puts ("------------------");
//	server_fd = ug_socket_new (AF_INET, SOCK_STREAM, 0);
	server_fd = socket (AF_INET, SOCK_STREAM, 0);
	ug_socket_listen (server_fd, "127.0.0.1", "8088", 5);

//	client_fd = ug_socket_new (AF_INET, SOCK_STREAM, 0);
	client_fd = socket (AF_INET, SOCK_STREAM, 0);
	ug_socket_connect (client_fd, "127.0.0.1", "8088");

	test_socket_server_client (server_fd, client_fd);
	ug_sleep (1000);

#if !(defined _WIN32 || defined _WIN64)
	puts ("------------------");
//	server_fd = ug_socket_new (AF_INET, SOCK_STREAM, 0);
	server_fd = socket (AF_UNIX, SOCK_STREAM, 0);
	ug_socket_listen_unix (server_fd, "/tmp/test-socket-unix", -1, 5);

//	client_fd = ug_socket_new (AF_INET, SOCK_STREAM, 0);
	client_fd = socket (AF_UNIX, SOCK_STREAM, 0);
	ug_socket_connect_unix (client_fd, "/tmp/test-socket-unix", -1);

	test_socket_server_client (server_fd, client_fd);
	ug_sleep (1000);
#endif
}

// ----------------------------------------------------------------------------
// test parser & writer

void  parse_rpc_object (UgJsonrpcObject* jobj, const char* json_string)
{
	UgJson    json;
	int       code;

	ug_json_init (&json);
	ug_json_begin_parse (&json);
	ug_json_push (&json, ug_json_parse_entry, jobj, (void*)UgJsonrpcObjectEntry);
	ug_json_push (&json, ug_json_parse_object, NULL, NULL);
	code = ug_json_parse (&json, json_string, -1);
	printf ("ug_json_parse response %d\n", code);
	code = ug_json_end_parse (&json);
	printf ("ug_json_end_parse response %d\n", code);

	ug_json_final (&json);
}

void  print_rpc_object (UgJsonrpcObject* jobj)
{
	UgJson    json;
	UgBuffer  buffer;

	ug_json_init (&json);
	ug_buffer_init (&buffer, 4096);
	ug_json_begin_write (&json, UG_JSON_FORMAT_INDENT, &buffer);
//	ug_json_write_entry (&json, req, requestEntry);
	ug_json_write_rpc_object (&json, jobj);
	ug_json_end_write (&json);
	ug_json_final (&json);

	ug_buffer_write_char (&buffer, '\0');
	puts (buffer.beg);
}

void  test_rpc_parser (void)
{
	UgJsonrpcArray*   jarray;
	UgJsonrpcObject*  jobj;
	const char*	json_string1 =
//		"{\"jsonrpc\": \"2.0\", \"method\": \"update\", \"params\": [1,2,3,4,5], \"id\":1}";
		"{\"jsonrpc\": \"2.0\", \"method\": \"foobar\", \"id\":2}";
	const char*	json_string2 =
		"{\"jsonrpc\": \"2.0\", \"error\": {\"code\": -32601, \"message\": \"Method not found.\"}, \"id\": 1}";
//		"{\"jsonrpc\": \"2.0\", \"result\": 19, \"id\":1}";
	const char*	json_string3 =
		"{\"id\":2,\"jsonrpc\":\"2.0\",\"result\":\"fc585c5fec7319bf\"}";

	puts ("----- test_rpc_parser()");

	jarray = malloc (sizeof (UgJsonrpcArray));
	ug_jsonrpc_array_init (jarray, 8);

	jobj = ug_jsonrpc_array_alloc (jarray);
	parse_rpc_object (jobj, json_string1);
	print_rpc_object (jobj);

	jobj = ug_jsonrpc_array_alloc (jarray);
	parse_rpc_object (jobj, json_string2);
	print_rpc_object (jobj);

	jobj = ug_jsonrpc_array_alloc (jarray);
	parse_rpc_object (jobj, json_string3);
	print_rpc_object (jobj);

	ug_jsonrpc_array_clear (jarray, 1);
	free (jarray);
}

void  test_rpc_curl_packet (UgJsonrpcCurl* jrcurl)
{
	int  error;
	UgJsonrpcObject*  request;
	UgJsonrpcObject*  response;
	const char* json_string =
			"{"
			  "\"jsonrpc\": \"2.0\","
			  "\"method\": \"aria2.addUri\","
			  "\"params\": [[\"http:\\/\\/localhost\\/file\"], {}],"
			  "\"id\":2"
			"}";

	request = ug_jsonrpc_object_new ();
	response = ug_jsonrpc_object_new ();
	parse_rpc_object (request, json_string);
	print_rpc_object (request);

	error = ug_jsonrpc_call (&jrcurl->rpc, request, response);
	if (error == 0)
		print_rpc_object (response);

	ug_jsonrpc_object_free (request);
	ug_jsonrpc_object_free (response);
}

void test_jsonrpc_curl (void)
{
//	UgJsonrpcHttp*   jrhttp;
	UgJsonrpcCurl*   jrcurl;
	UgJsonrpcArray*  jarray;

	puts ("----- test_jsonrpc_curl()");

//	jrhttp = malloc (sizeof (UgJsonrpcHttp));
//	ug_jsonrpc_http_init (jrhttp);

	jrcurl = malloc (sizeof (UgJsonrpcCurl));
	ug_jsonrpc_curl_init (jrcurl);

	jarray = malloc (sizeof (UgJsonrpcArray));
	ug_jsonrpc_array_init (jarray, 8);

//	ug_jsonrpc_http_set_client (jrhttp, "http://localhost:6800/jsonrpc");
//	test_rpc_http_packet (jrhttp);

	ug_jsonrpc_curl_set_url (jrcurl, "http://localhost:6800/jsonrpc");
//	test_rpc_curl_packet (jrcurl);

//	ug_jsonrpc_http_final (jrhttp);
//	free (jrhttp);

	ug_jsonrpc_curl_final (jrcurl);
	free (jrcurl);

	ug_jsonrpc_array_clear (jarray, 1);
	free (jarray);
}

// ----------------------------------------------------------------------------
// test UgJsonrpcSocket

// get the port chosen by the system
static void get_server_port (UgSocketServer* server, char* port, int port_size)
{
	struct sockaddr_in  addr;
	socklen_t           len = sizeof (addr);

	assert (getsockname (server->socket, (struct sockaddr*) &addr, &len) == 0);
	snprintf (port, port_size, "%d", ntohs (addr.sin_port));
}

static void jsonrpc_accepted (UgJsonrpc* jrpc, void* data, void* data2)
{
	UgJsonrpcObject* request;
	UgJsonrpcObject* response;
	int  result;

	request  = ug_jsonrpc_object_new ();
	response = ug_jsonrpc_object_new ();
	response->result.type = UG_VALUE_STRING;
	response->result.c.string = "pong";

	do {
		result = ug_jsonrpc_receive (jrpc, request, NULL);
		if (result == UG_JSON_OBJECT) {
			print_rpc_object (request);
			response->id.type = request->id.type;
			response->id.c    = request->id.c;
			ug_jsonrpc_response (jrpc, response);
			ug_jsonrpc_object_clear (request);
		}
	} while (result != 0);

	response->id.type = UG_JSON_NULL;
	response->result.c.string = NULL;
	ug_jsonrpc_object_free (response);
	ug_jsonrpc_object_free (request);
	puts ("server: client connection closed.");
}

void test_jsonrpc_socket (void)
{
	UgJsonrpcObject* request;
	UgJsonrpcObject* response;
	UgJsonrpcSocket* jclient;
	UgSocketServer*  server;
	char             port[8];
#if 0
	UgJsonrpcSocket* jserver;
#endif

	puts ("----- test_jsonrpc_socket()");

	server = ug_socket_server_new_addr ("127.0.0.1", "0");
	if (server == NULL) {
		puts ("failed to create UgJsonrpcSocketServer");
		return;
	}
	get_server_port (server, port, sizeof (port));

#if 0
	jserver = ug_malloc (sizeof (UgJsonrpcSocket));
	ug_jsonrpc_socket_init (jserver);
	ug_jsonrpc_socket_use_server (jserver, server, jsonrpc_accepted, NULL, NULL);
	ug_socket_server_start (server);
#else
	ug_socket_server_run_jsonrpc (server, jsonrpc_accepted, NULL, NULL);
#endif
	ug_sleep (1000);

	jclient = ug_malloc (sizeof (UgJsonrpcSocket));
	ug_jsonrpc_socket_init (jclient);
	ug_jsonrpc_socket_connect (jclient, "127.0.0.1", port);

	// ping server
	request = ug_jsonrpc_object_new ();
	response = ug_jsonrpc_object_new ();
	request->method_static = "ping";
	ug_jsonrpc_call (&jclient->rpc, request, response);
	print_rpc_object (response);
	ug_jsonrpc_object_free (response);
	ug_jsonrpc_object_free (request);

	ug_jsonrpc_socket_close (jclient);
	ug_jsonrpc_socket_final (jclient);
	ug_free (jclient);
	ug_sleep (1000);

#if 0
	ug_jsonrpc_socket_final(jserver);
#endif
	ug_socket_server_stop (server);
	ug_socket_server_unref (server);
}

// ----------------------------------------------------------------------------
// test ug_jsonrpc_socket_use_server()

typedef struct
{
	UgJsonrpcSocket   jrsock;
	UgJsonrpcObject   request;
	UgJsonrpcArray    batch;
	UgSocketServer*   server;
	char              port[8];
} RpcServer;

// same as the one in UgetRpc.c
static void rpc_server_accepted (UgJsonrpc* jrpc, void* data, void* data2)
{
	RpcServer*  rserver = data;
	int         type;
	int         index;

	type = ug_jsonrpc_receive (jrpc, &rserver->request, &rserver->batch);
	if (type == UG_JSON_OBJECT) {
		rserver->request.result.type = UG_VALUE_BOOL;
		rserver->request.result.c.boolean = (rserver->request.method != NULL);
		ug_jsonrpc_response (jrpc, &rserver->request);
		ug_jsonrpc_object_clear (&rserver->request);
	}
	else if (type == UG_JSON_ARRAY) {
		for (index = 0;  index < rserver->batch.length;  index++) {
			rserver->batch.at[index]->result.type = UG_VALUE_BOOL;
			rserver->batch.at[index]->result.c.boolean = TRUE;
		}
		ug_jsonrpc_response_batch (jrpc, &rserver->batch);
		ug_jsonrpc_array_clear (&rserver->batch, TRUE);
	}
}

static RpcServer* rpc_server_new (void)
{
	RpcServer*  rserver;

	rserver = ug_malloc0 (sizeof (RpcServer));
	ug_jsonrpc_socket_init (&rserver->jrsock);
	ug_jsonrpc_object_init (&rserver->request);
	ug_jsonrpc_array_init (&rserver->batch, 8);
	rserver->server = ug_socket_server_new_addr ("127.0.0.1", "0");
	assert (rserver->server != NULL);
	get_server_port (rserver->server, rserver->port, sizeof (rserver->port));
	ug_jsonrpc_socket_use_server (&rserver->jrsock, rserver->server,
	                              rpc_server_accepted, rserver, NULL);
	ug_socket_server_start (rserver->server);
	return rserver;
}

static void rpc_server_free (RpcServer* rserver)
{
	ug_socket_server_stop (rserver->server);
	ug_socket_server_unref (rserver->server);
	ug_sleep (1500);    // wait for the server thread
	ug_jsonrpc_socket_final (&rserver->jrsock);
	ug_jsonrpc_object_clear (&rserver->request);
	ug_jsonrpc_array_clear (&rserver->batch, TRUE);
	ug_free (rserver);
}

static SOCKET rpc_server_connect (RpcServer* rserver)
{
	SOCKET  fd;
#if defined _WIN32 || defined _WIN64
	DWORD   timeout = 10 * 1000;
#else
	struct timeval  timeout = {10, 0};
#endif

	fd = socket (AF_INET, SOCK_STREAM, 0);
	assert (fd != INVALID_SOCKET);
	setsockopt (fd, SOL_SOCKET, SO_RCVTIMEO, (void*) &timeout, sizeof (timeout));
	assert (ug_socket_connect (fd, "127.0.0.1", rserver->port) != SOCKET_ERROR);
	return fd;
}

// return length of reply
static int  recv_reply (SOCKET fd, char* reply, int reply_size)
{
	int  length;

	length = recv (fd, reply, reply_size - 1, 0);
	assert (length > 0);
	reply[length] = 0;
	puts (reply);
	return length;
}

static const char*  rpc_ping  = "{\"jsonrpc\":\"2.0\",\"method\":\"ping\",\"id\":1}";
static const char*  rpc_reply = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":true}";

void test_rpc_server_close (RpcServer* rserver)
{
	SOCKET  fd;
	char    reply[256];
	int     count;

	puts ("----- test_rpc_server_close()");

	for (count = 0;  count < 3;  count++) {
		fd = rpc_server_connect (rserver);
		send (fd, rpc_ping, strlen (rpc_ping), 0);
		recv_reply (fd, reply, sizeof (reply));
		assert (strcmp (reply, rpc_reply) == 0);
		// server must close the connection
		assert (recv (fd, reply, sizeof (reply), 0) == 0);
		closesocket (fd);
	}
}

static void check_rpc_reply (SOCKET fd, const char* expected)
{
	char  reply[256];

	recv_reply (fd, reply, sizeof (reply));
	assert (strcmp (reply, expected) == 0);
	closesocket (fd);
}

static const char*  rpc_parse_error =
		"{\"jsonrpc\":\"2.0\",\"id\":null,"
		"\"error\":{\"code\":-32700,\"message\":\"Parse error\"}}";

// send request that has 'length' bytes, wait after every 'piece' bytes
static void check_rpc_length (RpcServer* rserver, int length, int piece)
{
	const char*  head = "{\"id\":1,\"method\":\"ping\",\"params\":[\"";
	const char*  tail = "\"]}";
	char*   string;
	SOCKET  fd;
	int     head_len = strlen (head);
	int     tail_len = strlen (tail);
	int     pos;

	string = ug_malloc (length + 1);
	memset (string, 'a', length);
	memcpy (string, head, head_len);
	strcpy (string + length - tail_len, tail);

	fd = rpc_server_connect (rserver);
	for (pos = 0;  pos < length;  pos += piece) {
		if (piece > length - pos)
			piece = length - pos;
		send (fd, string + pos, piece, 0);
		ug_sleep (20);
	}
	check_rpc_reply (fd, rpc_reply);
	ug_free (string);
}

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL    0
#endif

// server must drop a client that sends too much
static void check_rpc_too_long (RpcServer* rserver)
{
	char    piece[65536];
	SOCKET  fd;
	int     count;

	memset (piece, 'a', sizeof (piece));
	fd = rpc_server_connect (rserver);
	send (fd, "[\"", 2, 0);
	for (count = 0;  count < 1024;  count++) {
		if (send (fd, piece, sizeof (piece), MSG_NOSIGNAL) <= 0)
			break;
	}
	assert (count < 1024);
	closesocket (fd);

	fd = rpc_server_connect (rserver);
	send (fd, rpc_ping, strlen (rpc_ping), 0);
	check_rpc_reply (fd, rpc_reply);
}

void test_rpc_server_framing (RpcServer* rserver)
{
	SOCKET  fd;
	SOCKET  fd_idle;

	puts ("----- test_rpc_server_framing()");

	check_rpc_length (rserver, 4095, 4095);
	check_rpc_length (rserver, 4096, 4096);
	check_rpc_length (rserver, 8192, 8192);
	check_rpc_length (rserver, 100, 30);
	check_rpc_length (rserver, 100000, 5000);
	check_rpc_too_long (rserver);

	// malformed request
	fd = rpc_server_connect (rserver);
	send (fd, "{\"id\":1 \"id\"", 12, 0);
	check_rpc_reply (fd, rpc_parse_error);

	// client closed its side before the end of request
	fd = rpc_server_connect (rserver);
	send (fd, rpc_ping, 10, 0);
	shutdown (fd, 1);
	check_rpc_reply (fd, rpc_parse_error);

	// clients that send nothing or stop sending
	fd_idle = rpc_server_connect (rserver);
	fd = rpc_server_connect (rserver);
	send (fd, rpc_ping, strlen (rpc_ping), 0);
	check_rpc_reply (fd, rpc_reply);
	closesocket (fd_idle);
	fd_idle = rpc_server_connect (rserver);
	send (fd_idle, rpc_ping, 10, 0);
	fd = rpc_server_connect (rserver);
	send (fd, rpc_ping, strlen (rpc_ping), 0);
	check_rpc_reply (fd, rpc_reply);
	closesocket (fd_idle);
}

// a request must not use data of the failed one before it
void test_rpc_server_failed (RpcServer* rserver)
{
	const char*  request;
	SOCKET  fd;

	puts ("----- test_rpc_server_failed()");

	fd = rpc_server_connect (rserver);
	send (fd, rpc_ping, strlen (rpc_ping) - 1, 0);
	shutdown (fd, 1);
	check_rpc_reply (fd, rpc_parse_error);
	fd = rpc_server_connect (rserver);
	request = "{\"id\":1}";
	send (fd, request, strlen (request), 0);
	check_rpc_reply (fd, "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":false}");

	fd = rpc_server_connect (rserver);
	request = "[{\"id\":1,\"method\":\"ping\"},{\"id\"";
	send (fd, request, strlen (request), 0);
	shutdown (fd, 1);
	check_rpc_reply (fd, rpc_parse_error);
	fd = rpc_server_connect (rserver);
	request = "[{\"id\":2,\"method\":\"ping\"}]";
	send (fd, request, strlen (request), 0);
	check_rpc_reply (fd, "[{\"jsonrpc\":\"2.0\",\"id\":2,\"result\":true}]");
}

#if !(defined _WIN32 || defined _WIN64)
static int  n_accepted = 0;

static void check_accepted (UgSocketServer* server, SOCKET client_fd, void* data)
{
	assert (client_fd != INVALID_SOCKET);
	closesocket (client_fd);
	n_accepted++;
}

// accept() fails if process has no free file descriptor
void test_accept_failed (void)
{
	UgSocketServer*  server;
	struct rlimit    limit;
	rlim_t           limit_cur;
	SOCKET  fd;
	int     free_fd;
	char    port[8];
	char    buf[4];

	puts ("----- test_accept_failed()");

	server = ug_socket_server_new_addr ("127.0.0.1", "0");
	assert (server != NULL);
	get_server_port (server, port, sizeof (port));
	fd = socket (AF_INET, SOCK_STREAM, 0);
	assert (ug_socket_connect (fd, "127.0.0.1", port) != SOCKET_ERROR);

	free_fd = dup (fd);
	close (free_fd);
	getrlimit (RLIMIT_NOFILE, &limit);
	limit_cur = limit.rlim_cur;
	limit.rlim_cur = free_fd;
	setrlimit (RLIMIT_NOFILE, &limit);

	ug_socket_server_set_receiver (server, check_accepted, NULL);
	ug_socket_server_start (server);
	ug_sleep (500);
	assert (n_accepted == 0);

	limit.rlim_cur = limit_cur;
	setrlimit (RLIMIT_NOFILE, &limit);
	assert (recv (fd, buf, sizeof (buf), 0) == 0);
	closesocket (fd);

	ug_socket_server_stop (server);
	ug_socket_server_unref (server);
	ug_sleep (1500);
	assert (n_accepted == 1);
}
#endif // ! (_WIN32 || _WIN64)

void test_rpc_server (void)
{
	RpcServer*  rserver;

	rserver = rpc_server_new ();
	test_rpc_server_close (rserver);
	test_rpc_server_framing (rserver);
	test_rpc_server_failed (rserver);
	rpc_server_free (rserver);
}

// ----------------------------------------------------------------------------
// test UgetRpc

// return NULL if command was rejected.
static UgetRpcCmd* do_command (UgetRpc* urpc, const char* arg1, const char* arg2)
{
	UgJsonrpcObject*  jobj;
	UgetRpcCmd*       cmd;
	UgValue*          value;
	int               result;

	jobj = ug_jsonrpc_object_new ();
	jobj->method_static = "uget.sendCommand";
	ug_value_init_array (&jobj->params, 2);
	value = ug_value_alloc (&jobj->params, 2);
	value[0].type = UG_VALUE_STRING;
	value[0].c.string = ug_strdup (arg1);
	value[1].type = UG_VALUE_STRING;
	value[1].c.string = ug_strdup (arg2);

	result = uget_rpc_do_request (urpc, jobj);
	assert ((jobj->error.code == 0) == result);
	ug_jsonrpc_object_free (jobj);

	cmd = (UgetRpcCmd*) uget_rpc_get_request (urpc);
	assert ((cmd != NULL) == result);
	return cmd;
}

void test_uget_rpc_offline (void)
{
	UgetRpc*     urpc;
	UgetRpcCmd*  cmd;

	puts ("----- test_uget_rpc_offline()");
	urpc = uget_rpc_new (NULL);

	// control without URI
	cmd = do_command (urpc, "--set-offline=1", NULL);
	assert (cmd != NULL && cmd->value.ctrl.offline == 1);
	cmd->free (cmd);
	cmd = do_command (urpc, "--set-offline=0", NULL);
	assert (cmd != NULL && cmd->value.ctrl.offline == 0);
	cmd->free (cmd);
	// no URI and no control
	assert (do_command (urpc, "--quiet", NULL) == NULL);
	assert (do_command (urpc, NULL, NULL) == NULL);
	// URI
	cmd = do_command (urpc, "--quiet", "http://example.org/");
	assert (cmd != NULL && cmd->uris.size == 1);
	assert (cmd->value.ctrl.offline == -1);
	cmd->free (cmd);

	uget_rpc_free (urpc);
}

static void write_file (const char* path, const char* string)
{
	FILE*  file;

	file = ug_fopen (path, "wb");
	assert (file != NULL);
	fputs (string, file);
	fclose (file);
}

static void check_file (const char* path, const char* expected)
{
	FILE*  file;
	char   buf[64];
	int    length;

	file = ug_fopen (path, "rb");
	assert (file != NULL);
	length = fread (buf, 1, sizeof (buf) - 1, file);
	buf[length] = 0;
	assert (strcmp (buf, expected) == 0);
	fclose (file);
}

// commands in the same second must not share backup files
void test_uget_rpc_backup (void)
{
	UgetRpc*     urpc;
	UgetRpcCmd*  cmd[4];
	char*  dir;
	char*  path;
	char*  arg[2];
	char   string[16];
	int    index;

	puts ("----- test_uget_rpc_backup()");
	dir = g_dir_make_tmp ("test-uget-XXXXXX", NULL);
	assert (dir != NULL);
	path = ug_strdup_printf ("%s" UG_DIR_SEPARATOR_S "source", dir);
	arg[0] = ug_strdup_printf ("--http-cookie-file=%s", path);
	arg[1] = ug_strdup_printf ("--http-post-file=%s", path);
	urpc = uget_rpc_new (dir);

	for (index = 0;  index < 4;  index++) {
		snprintf (string, sizeof (string), "command %d", index);
		write_file (path, string);
		cmd[index] = do_command (urpc, arg[index & 1], "http://example.org/");
		assert (cmd[index] != NULL);
	}
	for (index = 0;  index < 4;  index++) {
		snprintf (string, sizeof (string), "command %d", index);
		if (index & 1) {
			check_file (cmd[index]->value.http.post_file, string);
			ug_unlink (cmd[index]->value.http.post_file);
		}
		else {
			check_file (cmd[index]->value.http.cookie_file, string);
			ug_unlink (cmd[index]->value.http.cookie_file);
		}
		cmd[index]->free (cmd[index]);
	}
	uget_rpc_free (urpc);

	// ug_file_copy() must replace old content
	write_file (path, "new");
	ug_free (arg[1]);
	arg[1] = ug_strdup_printf ("%s" UG_DIR_SEPARATOR_S "copy", dir);
	write_file (arg[1], "old content");
	assert (ug_file_copy (path, arg[1]) == 0);
	check_file (arg[1], "new");

	ug_unlink (arg[1]);
	ug_unlink (path);
	ug_delete_dir (dir);
	ug_free (arg[0]);
	ug_free (arg[1]);
	ug_free (path);
	g_free (dir);
}

// ----------------------------------------------------------------------------
// test_uget_aria2

void test_uget_aria2_rpc_object (UgetAria2* uaria2)
{
	UgValue*          value;
	UgValue*          vobj;
	UgJsonrpcObject*  req1;
	UgJsonrpcObject*  res1;
	UgJsonrpcObject*  req2;
	UgJsonrpcObject*  res2;

	// request 1
	req1 = uget_aria2_alloc (uaria2, TRUE, TRUE);
	req1->method_static = "aria2.getGlobalStat";
	uget_aria2_request (uaria2, req1);

	// request 2
	req2 = uget_aria2_alloc (uaria2, TRUE, TRUE);
	req2->method_static = "aria2.changeGlobalOption";
	ug_value_init_array (&req2->params, 2);
	vobj = ug_value_alloc (&req2->params, 1);
	ug_value_init_object (vobj, 2);
	value = ug_value_alloc (vobj, 1);
	value->name = "max-overall-download-limit";
	value->type = UG_VALUE_STRING;
	value->c.string = "100k";
	value = ug_value_alloc (vobj, 1);
	value->name = "max-overall-upload-limit";
	value->type = UG_VALUE_STRING;
	value->c.string = "100k";
	uget_aria2_request (uaria2, req2);

	// response 1
	res1 = uget_aria2_respond (uaria2, req1);
	if (res1) {
		print_rpc_object (res1);
		ug_value_sort_name (&res1->result);
		value = ug_value_find_name (&res1->result, "downloadSpeed");
		printf ("current downloadSpeed %d\n", ug_value_get_int (value));
	}
	// recycle 1
	uget_aria2_recycle (uaria2, req1);
	uget_aria2_recycle (uaria2, res1);

	// response 2
	res2 = uget_aria2_respond (uaria2, req2);
	if (res2) {
		print_rpc_object (res2);
	}
	// recycle 2
	ug_value_foreach (&req2->params, ug_value_set_name_string, NULL);
	uget_aria2_recycle (uaria2, req2);
	uget_aria2_recycle (uaria2, res2);
}

void test_uget_aria2 (void)
{
	UgetAria2*    uaria2;

	puts ("----- test_uget_aria2()");

	uaria2 = uget_aria2_new ();
	uget_aria2_start_thread (uaria2);

#if defined _WIN32 || defined _WIN64
	uget_aria2_set_path (uaria2, "C:\\Program Files\\uGet\\bin\\aria2c.exe");
#endif
	uget_aria2_launch (uaria2);
	uaria2->shutdown = TRUE;
	test_uget_aria2_rpc_object (uaria2);
//	uget_aria2_shutdown (uaria2);

	uget_aria2_stop_thread (uaria2);
	uget_aria2_unref (uaria2);
	ug_sleep (2000);
}

// queue more requests than batch_len
void test_uget_aria2_batch (void)
{
	UgetAria2*        uaria2;
	UgJsonrpcObject*  req[10];
	UgSLink*          prev;
	int  index, count, retry;

	puts ("----- test_uget_aria2_batch()");

	uaria2 = uget_aria2_new ();
	// closed port, all responses are NULL
	uget_aria2_set_uri (uaria2, "http://127.0.0.1:1/jsonrpc");
	uaria2->batch_len = 3;
	uaria2->polling_interval = 50;
	for (index = 0;  index < 10;  index++) {
		req[index] = uget_aria2_alloc (uaria2, TRUE, TRUE);
		req[index]->method_static = "aria2.getVersion";
		uget_aria2_request (uaria2, req[index]);
	}
	uget_aria2_start_thread (uaria2);

	for (count = 0, retry = 0;  count < 10 && retry < 100;  retry++) {
		ug_sleep (50);
		ug_mutex_lock (&uaria2->completed_mutex);
		for (count = 0, index = 0;  index < 10;  index++) {
			if (ug_slinks_find (&uaria2->requested, req[index], &prev))
				count++;
		}
		ug_mutex_unlock (&uaria2->completed_mutex);
	}
	printf ("%d of 10 requests completed\n", count);
	assert (count == 10);

	for (index = 0;  index < 10;  index++) {
		uget_aria2_recycle (uaria2, uget_aria2_respond (uaria2, req[index]));
		uget_aria2_recycle (uaria2, req[index]);
	}
	uget_aria2_stop_thread (uaria2);
	uget_aria2_unref (uaria2);
	ug_sleep (200);
}

// ----------------------------------------------------------------------------
// main

int   main (void)
{
#if defined _WIN32 || defined _WIN64
	WSADATA WSAData;

	WSAStartup (MAKEWORD (2, 2), &WSAData);
#endif // _WIN32 || _WIN64
	// libcurl
	curl_global_init (CURL_GLOBAL_ALL);

	test_socket ();
	test_rpc_parser ();
	test_jsonrpc_socket ();
	test_rpc_server ();
#if !(defined _WIN32 || defined _WIN64)
	test_accept_failed ();
#endif
	test_uget_rpc_offline ();
	test_uget_rpc_backup ();
	test_jsonrpc_curl ();
	test_uget_aria2 ();
	test_uget_aria2_batch ();

	// libcurl
	curl_global_cleanup ();

#if defined _WIN32 || defined _WIN64
	WSACleanup ();
#endif

	return 0;
}

