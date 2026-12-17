--- src/disks/gdudvdsupport.c.orig
+++ src/disks/gdudvdsupport.c
@@ -11,7 +11,6 @@
 #include <gmodule.h>
 #include <glib-unix.h>
 #include <sys/ioctl.h>
-#include <linux/fs.h>
 
 #include <dvdread/dvd_reader.h>
 #include <dvdread/dvd_udf.h>
