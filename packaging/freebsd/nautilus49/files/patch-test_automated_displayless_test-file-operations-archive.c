# Wait for cancellation before reusing the archive and callback data.
# Consumer source and changes retain GPL-3.0-or-later licensing.
--- test/automated/displayless/test-file-operations-archive.c.orig
+++ test/automated/displayless/test-file-operations-archive.c
@@ -487,6 +487,9 @@
     GList *progress_infos;
     NautilusProgressInfo *info;
-    ArchiveCallbackData data = { NULL, FALSE, NULL };
+    ArchiveCallbackData data = ARCHIVE_CALLBACK_DATA_INIT (archive_file);
+    g_autoptr (GMainLoop) loop = g_main_loop_new (NULL, FALSE);

+    data.loop = loop;
+
     /*
      * Compression
@@ -513,12 +516,9 @@
     nautilus_progress_info_cancel (info);

-    ITER_CONTEXT_WHILE (data.success);
+    g_main_loop_run (loop);

     g_assert_false (data.success);
     g_assert_false (g_file_query_exists (archive_file, NULL));

-    data.files = &(GList){
-        .data = archive_file
-    };
     data.success = FALSE;
     nautilus_file_operations_compress (compressed_files,
@@ -532,5 +532,5 @@
                                        &data);

-    ITER_CONTEXT_WHILE (!data.success);
+    g_main_loop_run (loop);

     g_assert_true (data.success);
@@ -559,5 +559,5 @@
     nautilus_progress_info_cancel (info);

-    ITER_CONTEXT_WHILE (data.success);
+    g_main_loop_run (loop);

     g_assert_false (data.success);
