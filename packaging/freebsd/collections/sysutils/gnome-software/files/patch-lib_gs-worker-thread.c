--- lib/gs-worker-thread.c.orig
+++ lib/gs-worker-thread.c
@@ -241,7 +241,7 @@
 
 	/* Store the thread ID. */
 	g_mutex_lock (&self->tid_mutex);
-	self->tid = gettid ();
+	self->tid = gs_get_current_thread_id ();
 	g_assert (self->tid != 0);
 	g_cond_broadcast (&self->tid_cond);
 	g_mutex_unlock (&self->tid_mutex);
