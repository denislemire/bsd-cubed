--- src/gs-application.c.orig
+++ src/gs-application.c
@@ -283,7 +283,7 @@
 
 	connection = gs_plugin_loader_get_system_bus_connection (self->plugin_loader);
 	if (connection != NULL)
-		gs_set_thread_cpu_niceness (connection, gettid (), should_be_low_priority ? 15 : original_niceness);
+		gs_set_thread_cpu_niceness (connection, gs_get_current_thread_id (), should_be_low_priority ? 15 : original_niceness);
 
 	gs_plugin_loader_set_cpu_priority (self->plugin_loader, should_be_low_priority ? G_PRIORITY_LOW : G_PRIORITY_DEFAULT);
 
