--- src/disks.c.orig
+++ src/disks.c
@@ -179,7 +179,6 @@
   glibtop_fsusage usage;
   uint64_t bused, bfree, bavail, btotal;
   int percentage;
-  g_autoptr (GFile) device = g_file_new_for_path (entry->devname);
   g_autoptr (GFile) directory = g_file_new_for_path (entry->mountdir);
   GsmDisk *existing_disk = NULL;
 
@@ -200,7 +199,7 @@
    */
   existing_disk = g_hash_table_lookup (self->known_directories, directory);
   if (existing_disk) {
-    gsm_disk_set_device (existing_disk, device);
+    gsm_disk_set_device (existing_disk, entry->devname);
     g_object_set (existing_disk,
                   "type", entry->type,
                   "total", btotal,
@@ -210,7 +209,7 @@
                   "percentage", percentage,
                   NULL);
   } else {
-    g_autoptr (GsmDisk) disk = gsm_disk_new (device,
+    g_autoptr (GsmDisk) disk = gsm_disk_new (entry->devname,
                                              directory,
                                              entry->type,
                                              btotal,
