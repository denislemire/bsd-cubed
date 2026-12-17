--- src/disks/gdublocksize.h.orig
+++ src/disks/gdublocksize.h
@@ -0,0 +1,34 @@
+#ifndef GDU_BLOCK_SIZE_H
+#define GDU_BLOCK_SIZE_H
+
+#include <errno.h>
+#include <glib.h>
+#include <sys/ioctl.h>
+
+#if defined(__FreeBSD__)
+#include <sys/disk.h>
+#else
+#include <linux/fs.h>
+#endif
+
+static inline int
+gdu_get_block_size (int fd, guint64 *size)
+{
+#if defined(__FreeBSD__)
+  off_t media_size;
+
+  if (ioctl (fd, DIOCGMEDIASIZE, &media_size) == -1)
+    return -1;
+  if (media_size < 0)
+    {
+      errno = EIO;
+      return -1;
+    }
+  *size = (guint64) media_size;
+  return 0;
+#else
+  return ioctl (fd, BLKGETSIZE64, size);
+#endif
+}
+
+#endif
