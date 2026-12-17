--- lib/gs-ioprio.c.orig
+++ lib/gs-ioprio.c
@@ -261,8 +261,9 @@
 }
 
 void
-gs_set_thread_cpu_niceness (pid_t tid,
-                            int   niceness)
+gs_set_thread_cpu_niceness (GDBusConnection *system_bus_connection,
+                            pid_t            tid,
+                            int              niceness)
 {
 }
 
