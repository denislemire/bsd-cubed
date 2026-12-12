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
