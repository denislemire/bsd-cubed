--- objectmanager.cpp
+++ objectmanager.cpp
@@ -28,6 +28,8 @@
 
 #include <ranges>
 
+#include <QUrl>
+
 #include "bsdisks.h"
 #include "adaptors.h"
 #include "objectmanager.h"
@@ -456,9 +458,10 @@ void ObjectManager::registerDrive(Drive* d)
 
 void ObjectManager::addZFSDataset(const ZFSInfo& zfsInfo)
 {
-    QString normalizedDatasetName = zfsInfo.dataSet()
-                                           .replace('/', '_')  // turn pool/foo into pool_foo
-                                           .replace('.', '_'); // D-Bus dislikes dots in paths
+    // Encode punctuation, including the escape marker itself, so distinct
+    // dataset names always produce distinct, valid D-Bus path components.
+    const QByteArray encoded = QUrl::toPercentEncoding(zfsInfo.dataSet(), {}, "-._~");
+    const QString normalizedDatasetName = QString::fromLatin1(encoded).replace('%', '_');
     Q_ASSERT(!m_blockObjects.contains(normalizedDatasetName));
 
     auto* b = new Block;
