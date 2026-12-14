# Consumer source and changes retain GPL-3.0-or-later licensing.
--- src/ephy-main.c.orig
+++ src/ephy-main.c
@@ -210,3 +210,7 @@
   ephy_debug_set_fatal_criticals ();
+
+  /* Register GCancellable::cancelled on the main thread before
+   * starting asynchronous GIO work. */
+  g_object_unref (g_cancellable_new ());

   /* If we're given -remote arguments, translate them */
