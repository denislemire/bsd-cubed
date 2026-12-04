--- src/disk.h.orig
+++ src/disk.h
@@ -13,7 +13,7 @@
 #define GSM_TYPE_DISK (gsm_disk_get_type ())
 G_DECLARE_FINAL_TYPE (GsmDisk, gsm_disk, GSM, DISK, GObject)
 
-GsmDisk    *gsm_disk_new               (GFile                *device,
+GsmDisk    *gsm_disk_new               (const char           *device,
                                         GFile                *directory,
                                         const char           *type,
                                         uint64_t              total,
@@ -22,7 +22,7 @@
                                         uint64_t              used,
                                         int                   percentage);
 void        gsm_disk_set_device        (GsmDisk              *self,
-                                        GFile                *device);
+                                        const char           *device);
 void        gsm_disk_set_directory     (GsmDisk              *self,
                                         GFile                *directory);
 void        gsm_disk_open_root         (GsmDisk              *self,
