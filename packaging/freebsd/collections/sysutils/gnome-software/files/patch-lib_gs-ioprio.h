--- lib/gs-ioprio.h.orig
+++ lib/gs-ioprio.h
@@ -25,7 +25,25 @@
 #include <gio/gio.h>
 #include <glib.h>
 
+#ifdef __FreeBSD__
+#include <pthread_np.h>
+#else
+#include <unistd.h>
+#endif
+
 G_BEGIN_DECLS
+
+static inline pid_t
+gs_get_current_thread_id (void)
+{
+#ifdef __FreeBSD__
+	return pthread_getthreadid_np ();
+#elif defined(__linux__)
+	return gettid ();
+#else
+	return getpid ();
+#endif
+}
 
 void gs_ioprio_set (gint priority);
 
