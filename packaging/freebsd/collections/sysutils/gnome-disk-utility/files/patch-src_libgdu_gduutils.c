--- src/libgdu/gduutils.c.orig
+++ src/libgdu/gduutils.c
@@ -13,10 +13,6 @@
 
 #include "gduutils.h"
 
-/* For __GNUC_PREREQ usage below */
-#ifdef __GNUC__
-# include <features.h>
-#endif
 
 #if defined(HAVE_LOGIND)
 #include <systemd/sd-login.h>
@@ -894,4 +890,16 @@
 {
   g_free (data->missing_util);
   g_free (data);
+}
+
+/* bsdisks may expose block devices without a UDisks Manager.
+ * In that case leave the capability caches empty. */
+static const gchar *const *
+get_supported_filesystems (UDisksClient *client)
+{
+  static const gchar *const empty[] = { NULL };
+  UDisksManager *manager = udisks_client_get_manager (client);
+  const gchar *const *filesystems = manager ? udisks_manager_get_supported_filesystems (manager) : NULL;
+
+  return filesystems ? filesystems : empty;
 }
@@ -917,7 +925,7 @@
   if (cache == NULL)
     {
       cache = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, (GDestroyNotify) util_cache_entry_free);
-      supported_fs = udisks_manager_get_supported_filesystems (udisks_client_get_manager (client));
+      supported_fs = get_supported_filesystems (client);
       for (gsize i = 0; supported_fs[i] != NULL; i++)
         {
           GVariant *out_available;
@@ -967,7 +975,7 @@
   if (cache == NULL)
     {
       cache = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, (GDestroyNotify) util_cache_entry_free);
-      supported_fs = udisks_manager_get_supported_filesystems (udisks_client_get_manager (client));
+      supported_fs = get_supported_filesystems (client);
       for (gsize i = 0; supported_fs[i] != NULL; i++)
         {
           GVariant *out_available;
@@ -1012,7 +1020,7 @@
   if (cache == NULL)
   {
     cache = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, (GDestroyNotify) util_cache_entry_free);
-    supported_fs = udisks_manager_get_supported_filesystems (udisks_client_get_manager (client));
+    supported_fs = get_supported_filesystems (client);
     for (gsize i = 0; supported_fs[i] != NULL; i++)
     {
       GVariant *out_available;
@@ -1069,7 +1077,7 @@
   if (cache == NULL)
     {
       cache = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, (GDestroyNotify) util_cache_entry_free);
-      supported_fs = udisks_manager_get_supported_filesystems (udisks_client_get_manager (client));
+      supported_fs = get_supported_filesystems (client);
       for (gsize i = 0; supported_fs[i] != NULL; i++)
         {
           GVariant *out_available;
