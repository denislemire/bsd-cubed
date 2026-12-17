--- document-portal/document-portal-fuse.c.orig
+++ document-portal/document-portal-fuse.c
@@ -3435,9 +3435,6 @@

   g_debug ("INIT");

-  /* atomic_o_trunc: We handle O_TRUNC in create() */
-  conn->want |= FUSE_CAP_ATOMIC_O_TRUNC;
-
   if (fuse_opts->use_splice)
     {
       /* splice_read: use splice() to read from fuse pipe */
@@ -3632,14 +3629,20 @@
 {
   struct statfs stfs;
   struct stat st;
+  int result;

   /* A FUSE mount whose daemon went away without unmounting it */
-  if (TEMP_FAILURE_RETRY (stat (path, &st)) == -1 &&
-      is_fuse_disconnected_errno (errno))
+  do
+    result = stat (path, &st);
+  while (result == -1 && errno == EINTR);
+  if (result == -1 && is_fuse_disconnected_errno (errno))
     return MOUNTPOINT_STATE_STALE;

   /* stat() might be served from the attribute cache, statfs() never is */
-  if (TEMP_FAILURE_RETRY (statfs (path, &stfs)) == -1)
+  do
+    result = statfs (path, &stfs);
+  while (result == -1 && errno == EINTR);
+  if (result == -1)
     {
       if (is_fuse_disconnected_errno (errno))
         return MOUNTPOINT_STATE_STALE;
@@ -3647,7 +3650,8 @@
       return MOUNTPOINT_STATE_UNMOUNTED;
     }

-  if (stfs.f_type == FUSE_SUPER_MAGIC)
+  if (strcmp (stfs.f_fstypename, "fusefs") == 0 ||
+      g_str_has_prefix (stfs.f_fstypename, "fusefs."))
     return MOUNTPOINT_STATE_LIVE;

   return MOUNTPOINT_STATE_UNMOUNTED;
