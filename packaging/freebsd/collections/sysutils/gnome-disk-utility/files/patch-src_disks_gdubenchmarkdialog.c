--- src/disks/gdubenchmarkdialog.c.orig
+++ src/disks/gdubenchmarkdialog.c
@@ -14,8 +14,7 @@
 #include <gio/gunixoutputstream.h>
 
 #include <glib-unix.h>
-#include <sys/ioctl.h>
-#include <linux/fs.h>
+#include "gdublocksize.h"
 
 #include <math.h>
 
@@ -1197,7 +1196,7 @@
    * changed and udisks may not have noticed. TODO: maybe have a
    * Block.GetSize() method instead...
    */
-  if (ioctl (fd, BLKGETSIZE64, &disk_size) != 0)
+  if (gdu_get_block_size (fd, &disk_size) != 0)
     {
       g_set_error (&error,
                    G_IO_ERROR,
