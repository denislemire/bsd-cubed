--- src/xdp-app-info.c.orig
+++ src/xdp-app-info.c
@@ -28,6 +28,7 @@
 #include <errno.h>
 #include <fcntl.h>
 #include <stdint.h>
+#include <sys/user.h>
 #include <stdio.h>
 #include <string.h>

@@ -573,67 +574,31 @@
 }

 static char *
-verify_proc_self_fd (XdpAppInfo  *app_info,
-                     const char  *proc_path,
-                     GError     **error)
+get_fd_path (XdpAppInfo  *app_info,
+             int          fd,
+             GError     **error)
 {
-  char path_buffer[PATH_MAX + 1];
-  ssize_t symlink_size;
-  int saved_errno;
-
-  symlink_size = readlink (proc_path, path_buffer, PATH_MAX);
-  if (symlink_size < 0)
+  struct kinfo_file kf = { .kf_structsize = sizeof (kf) };
+
+  if (fcntl (fd, F_KINFO, &kf) == -1)
     {
-      saved_errno = errno;
+      int saved_errno = errno;
+
       g_set_error (error, G_IO_ERROR, g_io_error_from_errno (saved_errno),
-                   "readlink %s: %s", proc_path, g_strerror (saved_errno));
+                   "fcntl F_KINFO: %s", g_strerror (saved_errno));
       return NULL;
     }
-
-  path_buffer[symlink_size] = 0;

-  /* All normal paths start with /, but some weird things
-   * don't, such as socket:[27345] or anon_inode:[eventfd].
-   * We don't support any of these.
-   */
-  if (path_buffer[0] != '/')
+  if (kf.kf_type != KF_TYPE_VNODE || kf.kf_path[0] != '/' ||
+      memchr (kf.kf_path, '\0', sizeof (kf.kf_path)) == NULL)
     {
       g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_FILENAME,
-                   "Not a regular file or directory: %s", path_buffer);
+                   "File descriptor has no absolute vnode path");
       return NULL;
     }

-  /* File descriptors to actually deleted files have " (deleted)"
-   * appended to them. This also happens to some fake fd types
-   * like shmem which are "/<name> (deleted)". All such
-   * files are considered invalid. Unfortunately this also
-   * matches files with filenames that actually end in " (deleted)",
-   * but there is not much to do about this.
-   */
-  if (g_str_has_suffix (path_buffer, " (deleted)"))
-    {
-      const char *mountpoint = xdp_get_documents_mountpoint ();
-
-      if (mountpoint != NULL && g_str_has_prefix (path_buffer, mountpoint))
-        {
-          /* Unfortunately our workaround for dcache purging triggers
-           * o_path file descriptors on the fuse filesystem being
-           * marked as deleted, so we have to allow these here and
-           * rewrite them. This is safe, becase we will stat the file
-           * and compare to make sure we end up on the right file.
-           */
-          path_buffer[symlink_size - strlen (" (deleted)")] = 0;
-        }
-      else
-        {
-          g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_FILENAME,
-                       "Cannot share deleted file: %s", path_buffer);
-          return NULL;
-        }
-    }
-
-  /* remap from sandbox to host if needed */
-  return xdp_app_info_remap_path (app_info, path_buffer);
+  /* The caller verifies device and inode after any sandbox remapping. */
+  return xdp_app_info_remap_path (app_info, kf.kf_path);
 }

 static gboolean
@@ -677,7 +642,6 @@
                               GError      **error)
 {
   XdpAppInfoPrivate *priv = xdp_app_info_get_instance_private (app_info);
-  g_autofree char *proc_path = NULL;
   int fd_flags;
   struct stat st_buf_store;
   gboolean writable = FALSE;
@@ -741,11 +705,7 @@
         }
     }

-  proc_path = g_strdup_printf ("/proc/self/fd/%d", fd);
-
-  /* Must be able to read valid path from /proc/self/fd */
-  /* This is an absolute and (at least at open time) symlink-expanded path */
-  path = verify_proc_self_fd (app_info, proc_path, error);
+  path = get_fd_path (app_info, fd, error);
   if (path == NULL)
     return NULL;

@@ -787,15 +747,16 @@

       /* Must be able to access the path via the sandbox supplied O_PATH fd,
          which applies the sandbox side mount options (like readonly). */
-      if (access (proc_path, read_access_mode) != 0)
+      if (faccessat (fd, "", read_access_mode, AT_EMPTY_PATH) != 0)
         {
           g_set_error (error, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED,
-                       "\"%s\" not available for read access via \"%s\"",
-                       path, proc_path);
+                       "\"%s\" not available for read access via descriptor",
+                       path);
           return NULL;
         }

-      if (xdp_app_info_is_host (app_info) || access (proc_path, W_OK) == 0)
+      if (xdp_app_info_is_host (app_info) ||
+          faccessat (fd, "", W_OK, AT_EMPTY_PATH) == 0)
         writable = TRUE;
     }
   else /* Regular file with no O_PATH */
@@ -808,7 +769,11 @@
       /* Don't allow WRONLY (or weird) open modes */
       if (accmode != O_RDONLY &&
           accmode != O_RDWR)
-        return NULL;
+        {
+          g_set_error (error, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED,
+                       "File descriptor is not open for reading");
+          return NULL;
+        }

       if (xdp_app_info_is_host (app_info) || accmode == O_RDWR)
         writable = TRUE;
