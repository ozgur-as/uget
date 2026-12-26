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
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <UgArray.h>
#include <UgetNode.h>

#include <UgString.h>
#include <UgData.h>
#include <UgetData.h>
#include <UgetFiles.h>
#include <UgJson.h>
//#include <UgetPlugin.h>

#include <UgetA2cf.h>
#include <UgetCurl.h>
#include <UgetSequence.h>
#include <UgetApp.h>
#include <UgetOption.h>
#include <UgetUpdate.h>
#include <UgetProgram.h>
#include <UgStdio.h>
#include <UgFileUtil.h>

#include <glib.h>
#if !(defined _WIN32 || defined _WIN64)
#include <signal.h>
#include <sys/resource.h>
#endif

// ----------------------------------------------------------------------------
// UgetNode

UgEntry	NodeChildrenEntry[] = {
	{NULL, 0, UG_ENTRY_ARRAY,
			(UgJsonParseFunc) ug_json_parse_uget_node_children,
			(UgJsonWriteFunc) ug_json_write_uget_node_children},
	{NULL}
};

void init_node (UgetNode* parent)
{
	UgetNode*  newone;
	UgetNode*  newtwo;

	newone = uget_node_new (NULL);
	uget_node_append (parent, newone);
	newtwo = uget_node_new (NULL);
	uget_node_append (parent, newtwo);

	parent = newtwo;
	newone = uget_node_new (NULL);
	uget_node_append (parent, newone);
	newtwo = uget_node_new (NULL);
	uget_node_append (parent, newtwo);
}

// "01-03-02"
void dump_int_array (UgArrayInt* array)
{
	int  index;

	for (index = 0;  index < array->length;  index++) {
		if (index)
			printf ("-");
		printf ("%.2d", array->at[index]);
	}
	puts ("");
}

void dump_fake_path (UgetNode* node, UgArrayInt* array)
{
	UgetNode*   cur;
	int         index;

	for (index = 0, cur = node->fake;  cur;  cur = cur->peer, index++) {
		*(int*) ug_array_alloc(array, 1) = index;
		dump_int_array (array);
		dump_fake_path (cur, array);
		array->length--;
	}
}

void print_fake_path (UgetNode* node)
{
	UgArrayInt  array;
	ug_array_init(&array, sizeof (int), 20);
	dump_fake_path (node, &array);
	ug_array_clear (&array);
}

void test_fake_path ()
{
	UgetNode*  node;
	UgetNode*  fake0;
	UgetNode*  fake1;
	UgetNode*  fake2;

	node = uget_node_new (NULL);
	fake0 = uget_node_new (node);
	fake1 = uget_node_new (node);
	fake2 = uget_node_new (node);

	uget_node_new (fake0);

	uget_node_new (fake1);
	uget_node_new (fake1);

	uget_node_new (fake2);
	uget_node_new (fake2);
	uget_node_new (fake2);

	print_fake_path (node);

	uget_node_free (node);
}

void parse_node (UgetNode* parent)
{
	int     code;
	UgJson  json;
	const char* json_string = {
		"["
		"  {"
		"    \"name\": null,"
		"    \"type\": 1,"
		"    \"info\": {"
		"    },"
		"    \"children\": ["
		"    ]"
		"  },"
		"  {"
		"    \"name\": null,"
		"    \"type\": 2,"
		"    \"info\": {"
		"    },"
		"    \"children\": ["
		"      {"
		"        \"name\": null,"
		"        \"type\": 3,"
		"        \"info\": {"
		"        },"
		"        \"children\": ["
		"        ]"
		"      },"
		"      {"
		"        \"name\": null,"
		"        \"type\": 4,"
		"        \"info\": {"
		"        },"
		"        \"children\": ["
		"        ]"
		"      }"
		"    ]"
		"  }"
		"]"
	};

	ug_json_init (&json);
	ug_json_begin_parse (&json);
#if 1
	// method 1: use UgEntry to parse start of array
	ug_json_push (&json, ug_json_parse_entry, parent, NodeChildrenEntry);
#else
	// method 2: push ug_json_parse_array() to parse start of array
	ug_json_push (&json, ug_json_parse_uget_node_children, parent, NULL);
	ug_json_push (&json, ug_json_parse_array, NULL, NULL);
#endif
	code = ug_json_parse (&json, json_string, -1);
	printf ("ug_json_parse response %d\n", code);
	code = ug_json_end_parse (&json);
	printf ("ug_json_end_parse response %d\n", code);
	ug_json_final (&json);
}

// UgBufferFunc
static int  buffer_to_file (UgBuffer* buffer)
{
	FILE*   file = buffer->data;

	printf ("write %d bytes to file\n", ug_buffer_length (buffer));
	fwrite (buffer->beg, 1, ug_buffer_length(buffer), file);
	buffer->cur = buffer->beg;
	return 0;
}

void write_node_to_file (UgetNode* node, char* filename)
{
	UgBuffer  buffer;
	UgJson    json;
	FILE*     file;

	file = fopen (filename, "w");
	ug_buffer_init (&buffer, 128);
	buffer.more = buffer_to_file;
	buffer.data = file;

	ug_json_init (&json);
	ug_json_begin_write (&json, UG_JSON_FORMAT_INDENT, &buffer);
#if 1
	// method 1: use UgEntry to write start of object
	ug_json_write_entry (&json, node, NodeChildrenEntry);
#else
	// method 2: call ug_json_write_object_head() to write start of object
	ug_json_write_array_head (&json);
	ug_json_write_uget_node_children (&json, node);
	ug_json_write_array_tail (&json);
#endif
	ug_json_end_write (&json);
	ug_json_final (&json);

	ug_buffer_clear (&buffer, 1);
	fclose (file);
}

void test_uget_node ()
{
	UgetNode* root;

	root = uget_node_new (NULL);
#if 0
	init_node (root);
#else
	parse_node (root);
#endif
	write_node_to_file (root, "test-UgetNode.json");
}

// ----------------------------------------------------------------------------
// UgetA2cf

void print_bitfield (uint8_t* bytes, int length)
{
	int  count;
	int  index;
	int  temp;

	for (index = 0;  index < length;  index++) {
		for (count = 0;  count < 8;  count++) {
			temp = (bytes[0] << count) & 0x80;
			if (temp)
				printf ("1");
			else
				printf ("0");
		}
		printf ("\n");
		bytes++;
	}
}

void print_a2cf (UgetA2cf* a2cf)
{
	UgetA2cfPiece* piece;

	if (a2cf == NULL)
		return;

	printf ("ver : %d\n", (int)a2cf->ver);
	printf ("ext : %d\n", (int)a2cf->ext);
	printf ("info_hash_len : %d\n", (int)a2cf->info_hash_len);

	printf ("piece_len : %d\n", (int)a2cf->piece_len);
	printf ("total_len : %d\n", (int)a2cf->total_len);
	printf ("upload_len : %d\n", (int)a2cf->upload_len);

	printf ("bitfield_len : %d\n", (int)a2cf->bitfield_len);
	if (a2cf->bitfield_len) {
		printf ("bitfield:\n");
		print_bitfield (a2cf->bitfield, a2cf->bitfield_len);
	}

	printf ("n_pieces : %d\n", (int)a2cf->piece.list.size);
	for (piece = (void*)a2cf->piece.list.head;  piece;  piece = piece->next) {
		printf ("index : %d\n", (int)piece->index);
		printf ("length : %d\n", (int)piece->length);
		printf ("bitfield_length : %d\n", (int)piece->bitfield_len);
		printf ("bitfield:\n");
		print_bitfield (piece->bitfield, piece->bitfield_len);
	}
}

void test_uget_a2cf (void)
{
	UgetA2cf     a2cf;
	const char*  fname;
	uint64_t  beg, end;

	memset (&a2cf, 0, sizeof (UgetA2cf));
	fname = "D:\\Downloads\\TestData-Aria2\\npp.6.4.2.Installer.exe.aria2-1";
	printf ("%s\n", fname);
	uget_a2cf_load (&a2cf, fname);
	print_a2cf (&a2cf);
	uget_a2cf_clear (&a2cf);

	fname = "D:\\Downloads\\TestData-Aria2\\npp.6.4.2.Installer.exe.aria2-2";
	printf ("%s\n", fname);
	uget_a2cf_load (&a2cf, fname);
	// fill
	beg = 3145728 + 16384 * 2;
	end = 5242880 + 16384 * 4 + 1;
//	beg = 7340032; // + 16384 * 2;
//	end = 7401344;
	printf ("fill %d - %d\n", (int)beg, (int)end);
	printf ("fill result %d\n", (int)uget_a2cf_fill (&a2cf, beg, end));
	// lack
	beg = 0;
//	beg = 3145728 - 16384 * 2;
//	beg = 5242880;
//	beg = 7340032;
//	beg = 7401344;
	if (uget_a2cf_lack (&a2cf, &beg, &end))
		printf ("lack %d - %d\n", (int)beg, (int)end);
	print_a2cf (&a2cf);
	// completed
	printf ("completed: %u\n", (unsigned)uget_a2cf_completed (&a2cf));
	// clear
	uget_a2cf_clear (&a2cf);

	fname = "D:\\Downloads\\TestData-Aria2\\npp.6.4.3.Installer.exe.aria2";
	printf ("%s\n", fname);
	uget_a2cf_load (&a2cf, fname);
	print_a2cf (&a2cf);
	// lack
	beg = 0;
	uget_a2cf_lack (&a2cf, &beg, &end);
	printf ("lack %d - %d\n", (int)beg, (int)end);
	uget_a2cf_clear (&a2cf);

	fname = "D:\\Downloads\\TestData-Aria2\\ubuntu-13.04-desktop-amd64.iso.aria2";
	printf ("%s\n", fname);
	uget_a2cf_load (&a2cf, fname);
	print_a2cf (&a2cf);
	uget_a2cf_clear (&a2cf);

	fname = "D:\\Downloads\\TestData-Aria2\\eclipse-cpp-kepler-R-win32.zip.aria2";
	printf ("%s\n", fname);
	uget_a2cf_load (&a2cf, fname);
	print_a2cf (&a2cf);
	uget_a2cf_clear (&a2cf);
}

// ----------------------------------------------------------------------------
// UgetCurl

void test_uget_curl (void)
{
	UgetCurl*  ugcurl;

	ugcurl = uget_curl_new ();
	uget_curl_set_url (ugcurl, "http://msysgit.googlecode.com/files/Git-1.8.5.2-preview20131230.exe");
	uget_curl_open_file (ugcurl, NULL);
	ugcurl->header_store = TRUE;
	uget_curl_run (ugcurl, TRUE);
	ug_thread_join (&ugcurl->thread);
	uget_curl_free (ugcurl);
}

// ----------------------------------------------------------------------------
// uget_name_from_uri_str

void test_name_from_uri (void)
{
	char*  name;

	name = uget_name_from_uri_str ("http://example.org/a+b%20c.zip?d+e");
	assert (strcmp (name, "a+b c.zip") == 0);
	ug_free (name);
	// '+' is a space in query
	name = uget_name_from_uri_str ("magnet:?xt=urn:btih:abc&dn=My+File%2B1&tr=x");
	assert (strcmp (name, "My File+1") == 0);
	ug_free (name);
}

// ----------------------------------------------------------------------------
// UgetSeq

void test_seq (void)
{
	UgetSequence  useq;
	UgList  list;
	UgLink* link;

	ug_list_init (&list);

	uget_sequence_init (&useq);

	// digits
	uget_sequence_add (&useq, 0, 5, 2);
	// ASCII or Unicode
	uget_sequence_add (&useq, 'a', 'b', 0);
	uget_sequence_add (&useq, 0x7532, 0x7535, 0);

	printf (" --- sequence ---  count = %d\n",
			uget_sequence_count (&useq, "http://sample/*-*-*.mp4"));
	uget_sequence_get_list (&useq, "http://sample/*-*-*.mp4", &list);
	for (link = list.head;  link;  link = link->next)
		puts (link->data);
	uget_sequence_clear_result(&list);

	puts (" --- preview ---");
	uget_sequence_get_preview (&useq, "http://sample/*-*.mp4", &list);
	for (link = list.head;  link;  link = link->next)
		puts (link->data);
	uget_sequence_clear_result(&list);

	uget_sequence_final (&useq);
}

// ----------------------------------------------------------------------------
// UgetFiles

void test_files_json(UgetFiles* files)
{
	UgJson       json;
	UgBuffer     buffer;
	UgJsonError  code;
	UgetFiles*   files2;

	ug_json_init(&json);
	ug_buffer_init(&buffer, 4096);

	// write
	ug_json_begin_write(&json, UG_JSON_FORMAT_INDENT, &buffer);
	ug_json_write_object_head(&json);
    ug_json_write_entry(&json, files, files->info->entry);
	ug_json_write_object_tail(&json);
	ug_json_end_write(&json);
	ug_buffer_write_char(&buffer, '\0');
	puts("\n--- print files ---");
	puts(buffer.beg);

	files2 = ug_data_new(UgetFilesInfo);
	// parse
	ug_json_begin_parse(&json);
	ug_json_push(&json, ug_json_parse_entry, files2, (void*)files2->info->entry);
	ug_json_push(&json, ug_json_parse_object, NULL, NULL);
	code = ug_json_parse(&json, buffer.beg, -1);
	ug_json_end_parse(&json);
	printf("\n" "parse return %d\n", code);

	// write
	buffer.cur = buffer.beg;
	ug_json_begin_write(&json, UG_JSON_FORMAT_INDENT, &buffer);
    ug_json_write_entry(&json, files2, files2->info->entry);
	ug_json_end_write(&json);
	ug_buffer_write_char(&buffer, '\0');
	puts("\n--- print files2 ---");
	puts(buffer.beg);

	ug_data_free(files2);

	ug_buffer_clear(&buffer, TRUE);
	ug_json_final(&json);
}

void test_files(void)
{
	UgetFiles* files;
	UgetFiles* src;
	UgetFile*  element;

	files = ug_data_new(UgetFilesInfo);
	src   = ug_data_new(UgetFilesInfo);

	element = uget_files_realloc(files, "0.mp4");
	element = uget_files_realloc(files, "1.mp4");
	element = uget_files_realloc(files, "2.mp4");
	element = uget_files_realloc(files, "xyz.mp4");

	test_files_json(files);

	element = uget_files_realloc(src, "0.mp4");
	element = uget_files_realloc(src, "1.mp4");
	element = uget_files_realloc(src, "2.mp4");
	element = uget_files_realloc(src, "3.mp4");

	element = uget_files_realloc(src, "foo.mp4");
	element = uget_files_realloc(src, "xxx.apk");

	uget_files_sync(files, src);
	test_files_json(files);

	element->state |= UGET_FILE_STATE_DELETED;
	src->sync_count++;

	uget_files_sync(files, src);
	test_files_json(files);

	ug_data_free(files);
	ug_data_free(src);
}

// ----------------------------------------------------------------------------
// save/load categories

static void  add_category (UgetApp* app, const char* name, int n_downloads)
{
	UgetNode*    cnode;
	UgetCommon*  common;
	char*        uri;
	int          count;

	cnode = uget_node_new (NULL);
	common = ug_info_realloc (cnode->info, UgetCommonInfo);
	common->name = ug_strdup (name);
	uget_app_add_category (app, cnode, FALSE);
	for (count = 0;  count < n_downloads;  count++) {
		uri = ug_strdup_printf ("http://localhost/%s/%d", name, count);
		uget_app_add_download_uri (app, uri, cnode, FALSE);
		ug_free (uri);
	}
}

static void  check_category (UgetApp* app, int nth, const char* name, int n_downloads)
{
	UgetNode*    cnode;
	UgetCommon*  common;

	cnode = uget_node_nth_child (&app->real, nth);
	assert (cnode != NULL);
	common = ug_info_get (cnode->info, UgetCommonInfo);
	assert (strcmp (common->name, name) == 0);
	assert (cnode->n_children == n_downloads);
}

static UgetApp*  load_app (const char* dir)
{
	UgetApp*  app;

	app = ug_malloc0 (sizeof (UgetApp));
	uget_app_init (app);
	uget_app_set_config_dir (app, dir);
	uget_app_load_categories (app, NULL);
	return app;
}

static void  free_app (UgetApp* app)
{
	uget_app_final (app);
	ug_free (app);
}

static int  has_file (const char* dir, const char* name)
{
	char*  path;
	int    result;

	path = g_build_filename (dir, "category", name, NULL);
	result = g_file_test (path, G_FILE_TEST_EXISTS);
	g_free (path);
	return result;
}

static void  damage_file (const char* dir, const char* name)
{
	char*  path;

	path = g_build_filename (dir, "category", name, NULL);
	assert (g_file_set_contents (path, "{\"info\": {", -1, NULL));
	g_free (path);
}

static void  remove_dir (const char* dir)
{
	const char*  name;
	char*        base;
	char*        path;
	GDir*        gdir;

	base = g_build_filename (dir, "category", NULL);
	gdir = g_dir_open (base, 0, NULL);
	while (gdir && (name = g_dir_read_name (gdir))) {
		path = g_build_filename (base, name, NULL);
		ug_unlink (path);
		g_free (path);
	}
	if (gdir)
		g_dir_close (gdir);
	ug_remove (base);
	g_free (base);
	ug_remove (dir);
}

void test_save_categories (void)
{
	UgetApp*  app;
	char*     dir;

	dir = g_dir_make_tmp ("uget-test-XXXXXX", NULL);
	assert (dir != NULL);

	app = load_app (dir);
	add_category (app, "A", 40);
	add_category (app, "B", 40);
	add_category (app, "C", 40);
	assert (uget_app_save_categories (app, NULL) == 3);
	free_app (app);

	app = load_app (dir);
	assert (app->real.n_children == 3);
	check_category (app, 0, "A", 40);
	check_category (app, 2, "C", 40);
	assert (app->n_damaged == 0);

#if !(defined _WIN32 || defined _WIN64)
	// writing fails, old files must be kept.
	{
		struct rlimit  limit, limit_old;

		signal (SIGXFSZ, SIG_IGN);
		getrlimit (RLIMIT_FSIZE, &limit_old);
		limit = limit_old;
		limit.rlim_cur = 4096;
		setrlimit (RLIMIT_FSIZE, &limit);
		assert (uget_app_save_categories (app, NULL) == 0);
		setrlimit (RLIMIT_FSIZE, &limit_old);
		assert (has_file (dir, "0000.json.temp") == FALSE);
	}
#endif
	free_app (app);

	// one damaged file must not affect others
	damage_file (dir, "0001.json");
	app = load_app (dir);
	assert (app->n_damaged == 1);
	assert (app->real.n_children == 2);
	check_category (app, 0, "A", 40);
	check_category (app, 1, "C", 40);
	assert (has_file (dir, "0001.json.bad"));
	assert (has_file (dir, "0001.json"));
	assert (has_file (dir, "0002.json") == FALSE);

	// category that has not been saved can be moved
	add_category (app, "D", 1);
	assert (uget_app_move_category (app,
			uget_node_nth_child (&app->real, 2),
			uget_node_nth_child (&app->real, 1)));
	free_app (app);
	app = load_app (dir);
	assert (app->real.n_children == 3);
	check_category (app, 0, "A", 40);
	check_category (app, 1, "D", 1);
	check_category (app, 2, "C", 40);
	free_app (app);

	// damaged file must not overwrite the previous one
	damage_file (dir, "0001.json");
	app = load_app (dir);
	assert (app->real.n_children == 2);
	assert (has_file (dir, "0001.json.bad"));
	assert (has_file (dir, "0001.json.bad.1"));
	free_app (app);

	remove_dir (dir);
	g_free (dir);
}

// ----------------------------------------------------------------------------
// download queue

typedef struct
{
	UGET_PLUGIN_MEMBERS;
	int  running;
} FakePlugin;

static void  fake_init (FakePlugin* plugin)
{
	plugin->running = FALSE;
}

static void  fake_final (FakePlugin* plugin)
{
	(void) plugin;
}

static int  fake_accept (FakePlugin* plugin, UgInfo* info)
{
	(void) plugin;
	(void) info;
	return TRUE;
}

static int  fake_sync (FakePlugin* plugin, UgInfo* info)
{
	(void) info;
	return plugin->running;
}

static int  fake_ctrl (FakePlugin* plugin, int code, void* data)
{
	(void) data;
	if (code == UGET_PLUGIN_CTRL_START)
		plugin->running = TRUE;
	else if (code == UGET_PLUGIN_CTRL_STOP)
		plugin->running = FALSE;
	return TRUE;
}

static const char*  fake_schemes[] = {"http", NULL};

static const UgetPluginInfo  fake_info =
{
	.name    = "fake",
	.size    = sizeof (FakePlugin),
	.init    = (UgInitFunc) fake_init,
	.final   = (UgFinalFunc) fake_final,
	.accept  = (UgetPluginSyncFunc) fake_accept,
	.sync    = (UgetPluginSyncFunc) fake_sync,
	.ctrl    = (UgetPluginCtrlFunc) fake_ctrl,
	.schemes = fake_schemes,
};

void test_queue (void)
{
	UgetApp*   app;
	UgetNode*  cnode;
	UgetNode*  dnode;

	app = ug_malloc0 (sizeof (UgetApp));
	uget_app_init (app);
	uget_app_set_default_plugin (app, &fake_info);
	uget_app_use_uri_hash (app);
	add_category (app, "A", 1);
	add_category (app, "B", 0);
	cnode = app->real.children;
	dnode = cnode->children;

	// pause and resume before next uget_app_grow()
	assert (uget_app_grow (app, FALSE) == 1);
	uget_app_pause_download (app, dnode);
	uget_app_queue_download (app, dnode);
	uget_app_grow (app, FALSE);
	assert (uget_app_grow (app, FALSE) == 1);
	assert (app->task.n_links == 1);

	// recycle and delete, URI must be forgotten
	assert (uget_uri_hash_find (app->uri_hash, "http://localhost/A/0"));
	uget_app_recycle_download (app, dnode);
	assert (uget_uri_hash_find (app->uri_hash, "http://localhost/A/0"));
	uget_app_recycle_download (app, dnode);
	assert (uget_uri_hash_find (app->uri_hash, "http://localhost/A/0") == FALSE);

	// add download without category
	uget_app_add_download_uri (app, "http://localhost/x", NULL, FALSE);
	assert (cnode->n_children == 1);
	dnode = cnode->children;

	// MEGA links need the MEGA plug-in, but files of its web site don't
	assert (uget_app_match_plugin (app, "http://mega.nz/file/a#b", NULL) == NULL);
	assert (uget_app_match_plugin (app, "http://www.mega.nz/#!a!b", NULL) == NULL);
	assert (uget_app_match_plugin (app, "http://mega.nz/linux/a.deb", NULL) == &fake_info);
	assert (uget_app_match_plugin (app, "http://omega.nz/file/a", NULL) == &fake_info);

	// delete category right after pausing its download
	assert (uget_app_grow (app, FALSE) == 1);
	uget_app_pause_download (app, dnode);
	uget_app_delete_category (app, cnode);
	assert (app->task.n_links == 0);
	uget_app_grow (app, FALSE);

	free_app (app);
}

// position of downloads after moving them to other category
void test_move_to (void)
{
	UgetApp*       app;
	UgetNode*      cnode;
	UgetNode*      dnode;
	UgetNode*      moved;
	UgetRelation*  relation;

	app = ug_malloc0 (sizeof (UgetApp));
	uget_app_init (app);
	add_category (app, "A", 1);
	add_category (app, "B", 3);
	moved = app->real.children->children;
	cnode = app->real.children->next;

	// queuing, finished, recycled
	dnode = cnode->children->next;
	uget_app_recycle_download (app, dnode->next);
	uget_node_remove (cnode, dnode);
	uget_node_clear_fake (dnode);
	relation = ug_info_realloc (dnode->info, UgetRelationInfo);
	relation->group = UGET_GROUP_FINISHED;
	uget_node_insert (cnode, cnode->children->next, dnode);

	uget_app_move_download_to (app, moved, cnode);
	assert (cnode->n_children == 4);
	assert (cnode->children->next == moved);
	assert (moved->next == dnode);

	free_app (app);
}

void test_compare (void)
{
	UgetNode*      node1;
	UgetNode*      node2;
	UgetProgress*  progress1;
	UgetProgress*  progress2;

	node1 = uget_node_new (NULL);
	node2 = uget_node_new (NULL);
	progress1 = ug_info_realloc (node1->info, UgetProgressInfo);
	progress2 = ug_info_realloc (node2->info, UgetProgressInfo);
	progress1->total = (int64_t) 3 << 30;
	progress2->total = (int64_t) 1 << 20;
	progress1->ratio = 0.5;
	progress2->ratio = 0.2;
	assert (uget_node_compare_size (node1, node2) > 0);
	assert (uget_node_compare_size (node2, node1) < 0);
	assert (uget_node_compare_ratio (node1, node2) > 0);
	uget_node_free (node1);
	uget_node_free (node2);
}

void test_sequence_count (void)
{
	UgetSequence  useq;

	uget_sequence_init (&useq);
	uget_sequence_add (&useq, 1, 10, 2);
	uget_sequence_add (&useq, 'a', 'c', 0);
	assert (uget_sequence_count (&useq, "http://localhost/*-*") == 30);
	uget_sequence_clear (&useq);
	uget_sequence_add (&useq, 0, 49999, 1);
	uget_sequence_add (&useq, 0, 49999, 1);
	assert (uget_sequence_count (&useq, "http://localhost/*-*") == INT_MAX);
	uget_sequence_final (&useq);
}

// UgetCommon

static void parse_common(const char* text, UgetCommon* common)
{
	UgJson       json;
	UgJsonError  code;

	ug_json_init(&json);
	ug_json_begin_parse(&json);
	ug_json_push(&json, ug_json_parse_entry, common, (void*)common->info->entry);
	ug_json_push(&json, ug_json_parse_object, NULL, NULL);
	code = ug_json_parse(&json, text, -1);
	assert(code == UG_JSON_ERROR_NONE);
	code = ug_json_end_parse(&json);
	assert(code == UG_JSON_ERROR_NONE);
	ug_json_final(&json);
}

void test_common_validator(void)
{
	UgJson       json;
	UgBuffer     buffer;
	UgetCommon*  common;
	UgetCommon*  common2;

	common = ug_data_new(UgetCommonInfo);
	common->validator = ug_strdup("\"5f-a/b\"");

	ug_json_init(&json);
	ug_buffer_init(&buffer, 4096);
	ug_json_begin_write(&json, UG_JSON_FORMAT_INDENT, &buffer);
	ug_json_write_object_head(&json);
	ug_json_write_entry(&json, common, common->info->entry);
	ug_json_write_object_tail(&json);
	ug_json_end_write(&json);
	ug_buffer_write_char(&buffer, '\0');
	ug_json_final(&json);

	common2 = ug_data_new(UgetCommonInfo);
	parse_common(buffer.beg, common2);
	assert(strcmp(common2->validator, common->validator) == 0);
	ug_data_free(common2);

	// data without validator
	common2 = ug_data_new(UgetCommonInfo);
	parse_common("{\"uri\": \"http://127.0.0.1/\"}", common2);
	assert(common2->validator == NULL);
	ug_data_free(common2);

	ug_buffer_clear(&buffer, TRUE);
	ug_data_free(common);
}

// ----------------------------------------------------------------------------
// main

static void check_args (const char* arg1, const char* arg2, const char* expected)
{
	char*   argv[] = {(char*) arg1, (char*) arg2, NULL};
	char**  args;
	char*   text;

	args = uget_option_convert_args (arg2 ? 2 : 1, argv);
	text = g_strjoinv ("|", args);
	assert (strcmp (text, expected) == 0);
	g_free (text);
	g_strfreev (args);
}

static void test_convert_args (void)
{
	char*  path;
	char*  expected;

	path = g_canonicalize_filename ("links.txt", NULL);
	assert (g_path_is_absolute (path));
	expected = g_strconcat ("--input-file=", path, NULL);
	check_args ("--input-file=links.txt", NULL, expected);
	check_args ("--input-file", "links.txt", expected);
	check_args ("-i=links.txt", NULL, expected);
	check_args ("-i", "links.txt", expected);
	check_args ("-i", path, expected);
	g_free (expected);
	expected = g_strconcat ("--folder=", path, "|http://a/b=c", NULL);
	check_args ("--folder=links.txt", "http://a/b=c", expected);
	g_free (expected);
	g_free (path);

	// other values are not changed
	check_args ("--filename", "a=b.zip", "--filename=a=b.zip");
	check_args ("--password=--x=", "http://a/", "--password=--x=|http://a/");
	check_args ("--folder=", NULL, "--folder=");
	// options without value don't use the next argument
	check_args ("--quiet", "http://a/", "--quiet|http://a/");
	check_args ("--unknown", "http://a/", "--unknown|http://a/");
	check_args ("-i", NULL, "-i");
	check_args ("--folder", "--quiet", "--folder|--quiet");
	check_args ("-", "--", "-|--");
}

static void check_update (const char* text, const char* version, const char* message)
{
	char*  result;
	char*  result_message;

	result = uget_update_parse (text, -1, &result_message);
	assert (g_strcmp0 (result, version) == 0);
	assert (g_strcmp0 (result_message, message) == 0);
	g_free (result);
	g_free (result_message);
}

static void test_update (void)
{
	const char*  full = "{\"version\": \"2.3.1\", \"message\": \"text \\u00fc\"}";
	char*  text;
	char*  message;
	char*  version;
	int    length;

	check_update ("{\"version\": \"2.3.1\"}", "2.3.1", NULL);
	check_update ("{\n\t\"version\": \"2.3.1\",\r\n\t\"message\": \" New \xC3\xBC\\tde\\nsign \"\n}\n",
			"2.3.1", "New \xC3\xBC de sign");
	check_update (full, "2.3.1", "text \xC3\xBC");
	check_update ("{\"version\": \"2.3.1\", \"message\": \"\"}", "2.3.1", NULL);
	check_update ("{\"version\": \"2.3.1\", \"message\": null}", "2.3.1", NULL);
	// later versions may add names and change types
	check_update ("{\"windows\": {\"version\": \"9.0\", \"list\": [{\"version\": \"9\"}]},"
			"\"version\": \"2.3.1\", \"format\": 2, \"urls\": [\"version\", \"9\"],"
			"\"message\": {\"de\": \"Text\", \"message\": \"no\"}}", "2.3.1", NULL);
	// invalid files, web pages and other text
	check_update ("<!DOCTYPE html>\n<html></html>", NULL, NULL);
	check_update ("2.3.1\nmessage", NULL, NULL);
	check_update ("[\"2.3.1\"]", NULL, NULL);
	check_update ("\"2.3.1\"", NULL, NULL);
	check_update ("{}", NULL, NULL);
	check_update ("", NULL, NULL);
	check_update ("{\"version\": 2.3}", NULL, NULL);
	check_update ("{\"version\": \"2.3.1-rc1\", \"message\": \"x\"}", NULL, NULL);
	check_update ("{\"version\": \"2..3\"}", NULL, NULL);
	check_update ("{\"version\": \".3\"}", NULL, NULL);
	check_update ("{\"version\": \"2.\"}", NULL, NULL);
	check_update ("{version: 2.3.1}", NULL, NULL);
	// parts of a file
	for (length = 0;  length < (int) strlen (full);  length++) {
		version = uget_update_parse (full, length, &message);
		assert (version == NULL && message == NULL);
	}

	text = g_strnfill (500, 'a');
	version = g_strconcat ("{\"version\":\"3\",\"message\":\"", text, "\"}", NULL);
	g_free (text);
	text = uget_update_parse (version, -1, &message);
	assert (strcmp (text, "3") == 0 && strlen (message) == 200);
	g_free (version);
	g_free (message);
	g_free (text);

	assert (uget_update_compare ("2.3.0", "2.3.0") == 0);
	assert (uget_update_compare ("2.3.1", "2.3.0") > 0);
	assert (uget_update_compare ("2.3.10", "2.3.9") > 0);
	assert (uget_update_compare ("2.3.2", "2.3.10") < 0);
	assert (uget_update_compare ("2.4.0", "2.3.10") > 0);
	assert (uget_update_compare ("2.10", "2.9.5") > 0);
	assert (uget_update_compare ("2.3.0", "2.3") == 0);
	assert (uget_update_compare ("2.3.1", "2.3") > 0);
	assert (uget_update_compare ("2.2.3", "2.3.0") < 0);
}

static void test_torrent_uri (void)
{
	assert (uget_app_is_torrent_uri ("magnet:?xt=urn:btih:abc"));
	assert (uget_app_is_torrent_uri ("Magnet:?xt=urn:btih:abc"));
	assert (uget_app_is_torrent_uri ("/home/user/a b.torrent"));
	assert (uget_app_is_torrent_uri ("C:\\files\\a.TORRENT"));
	assert (uget_app_is_torrent_uri ("file:///home/user/a.meta4"));
	assert (uget_app_is_torrent_uri ("a.metalink"));
	// the file is downloaded like other files
	assert (uget_app_is_torrent_uri ("https://example.com/a.torrent") == FALSE);
	assert (uget_app_is_torrent_uri ("https://example.com/a.zip") == FALSE);
	assert (uget_app_is_torrent_uri ("/home/user/a.zip") == FALSE);
	assert (uget_app_is_torrent_uri ("") == FALSE);
	assert (uget_app_is_torrent_uri (NULL) == FALSE);
}

static void test_find_program (void)
{
	char*  program;
	char*  folder;

	assert (uget_find_program (NULL, "uget-no-such-program") == NULL);
	assert (uget_find_program ("/uget/no/such/folder/aria2c", "aria2c") == NULL);
	program = uget_find_program ("", "ninja");
	if (program) {
		assert (g_path_is_absolute (program));
		folder = g_path_get_dirname (program);
		g_free (program);
		program = uget_find_program (folder, "ninja");
		assert (program && g_path_is_absolute (program));
		g_free (folder);
	}
	g_free (program);
}

int main (void)
{
	test_torrent_uri ();
	test_find_program ();
	test_update ();
	test_convert_args ();

//	test_uget_node ();
//	test_fake_path ();

//	test_uget_a2cf ();
//	test_uget_curl ();
	test_name_from_uri ();
//	test_seq ();
	test_files();
	test_save_categories ();
	test_queue ();
	test_move_to ();
	test_compare ();
	test_sequence_count ();
	test_common_validator();

	return 0;
}

