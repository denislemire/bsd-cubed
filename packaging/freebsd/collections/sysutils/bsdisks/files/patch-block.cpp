--- block.cpp
+++ block.cpp
@@ -97,6 +97,9 @@ QString Block::driveName() const
 
 QDBusObjectPath Block::drive() const
 {
+    if(hasNoDrive)
+        return QDBusObjectPath("/");
+
     return QDBusObjectPath(UDisksDrives + driveName());
 }
 
