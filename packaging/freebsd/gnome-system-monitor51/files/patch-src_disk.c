--- src/disk.c.orig
+++ src/disk.c
@@ -15,7 +15,7 @@
   GObject parent_instance;
 
   GIcon *icon;
-  GFile *device;
+  char *device;
   GFile *directory;
   char *type;
   uint64_t total;
@@ -55,7 +55,7 @@
   GsmDisk *self = GSM_DISK (object);
 
   g_clear_object (&self->icon);
-  g_clear_object (&self->device);
+  g_clear_pointer (&self->device, g_free);
   g_clear_object (&self->directory);
   g_clear_pointer (&self->type, g_free);
   g_clear_pointer (&self->display_device, g_free);
@@ -78,7 +78,7 @@
       g_value_set_object (value, self->icon);
       break;
     case PROP_DEVICE:
-      g_value_set_object (value, self->device);
+      g_value_set_string (value, self->device);
       break;
     case PROP_DIRECTORY:
       g_value_set_object (value, self->directory);
@@ -140,7 +140,7 @@
 
   switch (property_id) {
     case PROP_DEVICE:
-      gsm_disk_set_device (self, g_value_get_object (value));
+      gsm_disk_set_device (self, g_value_get_string (value));
       break;
     case PROP_DIRECTORY:
       gsm_disk_set_directory (self, g_value_get_object (value));
@@ -186,8 +186,8 @@
                          G_TYPE_ICON,
                          G_PARAM_READABLE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
   properties[PROP_DEVICE] =
-    g_param_spec_object ("device", NULL, NULL,
-                         G_TYPE_FILE,
+    g_param_spec_string ("device", NULL, NULL,
+                         NULL,
                          G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);
   properties[PROP_DIRECTORY] =
     g_param_spec_object ("directory", NULL, NULL,
@@ -238,7 +238,7 @@
 
 
 GsmDisk *
-gsm_disk_new (GFile      *device,
+gsm_disk_new (const char *device,
               GFile      *directory,
               const char *type,
               uint64_t    total,
@@ -261,25 +261,19 @@
 
 
 void
-gsm_disk_set_device (GsmDisk *self, GFile *device)
-{
-  g_autofree char *path = NULL;
-
+gsm_disk_set_device (GsmDisk *self, const char *device)
+{
   g_return_if_fail (GSM_IS_DISK (self));
-  g_return_if_fail (device == NULL || G_IS_FILE (device));
 
-  if (self->device && device && g_file_equal (self->device, device)) {
+  if (!g_set_str (&self->device, device)) {
     return;
   }
 
-  if (!g_set_object (&self->device, device)) {
-    return;
+  g_clear_pointer (&self->display_device, g_free);
+  if (self->device) {
+    self->display_device = g_filename_display_name (self->device);
   }
 
-  path = g_file_get_path (device);
-  g_clear_pointer (&self->display_device, g_free);
-  self->display_device = g_filename_display_name (path);
-
   g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_DEVICE]);
   g_object_notify_by_pspec (G_OBJECT (self), properties[PROP_DISPLAY_DEVICE]);
 }
