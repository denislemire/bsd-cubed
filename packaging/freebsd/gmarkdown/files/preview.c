/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 Denis Lemire */

#include <gio/gio.h>
#include <stdio.h>
#include <stdlib.h>

#include "gmarkdown.h"
#include "markdown.h"

#define PREVIEW_LIMIT (4 * 1024 * 1024)

int
main(int argc, char **argv)
{
	g_autoptr(GFile) file = NULL;
	g_autoptr(GFileInputStream) stream = NULL;
	g_autoptr(GError) error = NULL;
	g_autoptr(GMarkdownDocument) doc = NULL;
	g_autoptr(GBytes) css = NULL;
	g_autofree char *input = NULL;
	gsize len;

	if (argc != 3)
		return (EXIT_FAILURE);
	file = g_file_new_for_uri(argv[1]);
	stream = g_file_read(file, NULL, &error);
	input = g_malloc(PREVIEW_LIMIT + 1);
	if (stream == NULL || !g_input_stream_read_all(G_INPUT_STREAM(stream),
	    input, PREVIEW_LIMIT + 1, &len, NULL, &error)) {
		g_printerr("%s\n", error->message);
		return (EXIT_FAILURE);
	}
	if (len > PREVIEW_LIMIT) {
		g_printerr("Markdown preview limited to 4 MiB\n");
		return (EXIT_FAILURE);
	}

	gmarkdown_markdown_init();
	doc = gmarkdown_document_parse(input, len);
	css = g_resources_lookup_data(GMARKDOWN_RESOURCE_PATH "/gmarkdown.css",
	    G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
	if (css == NULL || doc == NULL)
		return (EXIT_FAILURE);

	/* Use the viewer's article and stylesheet without its active scripts. */
	printf("<!doctype html><html data-theme=\"%s\"><head>"
	    "<meta charset=\"utf-8\">"
	    "<meta http-equiv=\"Content-Security-Policy\" "
	    "content=\"default-src 'none'; style-src 'unsafe-inline'; "
	    "base-uri 'none'; form-action 'none'\">"
	    "<style>%.*s</style></head><body>"
	    "<article class=\"markdown-body\">%s</article></body></html>",
	    g_str_equal(argv[2], "dark") ? "dark" : "light",
	    (int)g_bytes_get_size(css), (const char *)g_bytes_get_data(css, NULL),
	    doc->body_html);
	return (fflush(stdout) == 0 && !ferror(stdout) ? EXIT_SUCCESS : EXIT_FAILURE);
}
