--- src/disks/gdurestorediskimagedialog.c.orig
+++ src/disks/gdurestorediskimagedialog.c
@@ -13,8 +13,7 @@
 #include <gio/gunixoutputstream.h>
 
 #include <glib-unix.h>
-#include <sys/ioctl.h>
-#include <linux/fs.h>
+#include "gdublocksize.h"
 
 #include <canberra-gtk.h>
 
@@ -723,7 +722,7 @@
    * changed and udisks may not have noticed. TODO: maybe have a
    * Block.GetSize() method instead...
    */
-  if (ioctl (fd, BLKGETSIZE64, &block_device_size) != 0)
+  if (gdu_get_block_size (fd, &block_device_size) != 0)
     {
       error = g_error_new (G_IO_ERROR, g_io_error_from_errno (errno),
                            "%s", strerror (errno));
