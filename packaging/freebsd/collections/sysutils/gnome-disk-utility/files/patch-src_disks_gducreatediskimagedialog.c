--- src/disks/gducreatediskimagedialog.c.orig
+++ src/disks/gducreatediskimagedialog.c
@@ -17,8 +17,7 @@
 #include <gio/gfiledescriptorbased.h>
 
 #include <glib-unix.h>
-#include <sys/ioctl.h>
-#include <linux/fs.h>
+#include "gdublocksize.h"
 
 #include <canberra-gtk.h>
 
@@ -724,7 +723,7 @@
    * changed and udisks may not have noticed. TODO: maybe have a
    * Block.GetSize() method instead...
    */
-  if (ioctl (fd, BLKGETSIZE64, &block_device_size) != 0)
+  if (gdu_get_block_size (fd, &block_device_size) != 0)
     {
       error = g_error_new (G_IO_ERROR, g_io_error_from_errno (errno),
                            "%s", strerror (errno));
@@ -752,10 +751,16 @@
       g_mutex_unlock (&data->copy_lock);
       g_idle_add (on_update_job, dialog_data_ref (data));
 
+#if defined(__FreeBSD__)
+      rc = posix_fallocate (output_fd, 0, (off_t) block_device_size);
+      if (rc != 0)
+        errno = rc;
+#else
       rc = fallocate (output_fd,
                       0, /* mode */
                       (off_t) 0,
                       (off_t) block_device_size);
+#endif
 
       if (rc != 0)
         {
