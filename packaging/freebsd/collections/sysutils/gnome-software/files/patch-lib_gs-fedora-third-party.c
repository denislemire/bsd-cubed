--- lib/gs-fedora-third-party.c.orig
+++ lib/gs-fedora-third-party.c
@@ -5,6 +5,8 @@
  *
  * SPDX-License-Identifier: GPL-2.0-or-later
  */
+
+#include <sys/wait.h>
 
 #include <glib.h>
 #include <gio/gio.h>
