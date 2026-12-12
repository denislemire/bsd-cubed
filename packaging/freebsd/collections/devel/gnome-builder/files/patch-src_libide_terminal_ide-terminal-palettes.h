--- src/libide/terminal/ide-terminal-palettes.h.orig
+++ src/libide/terminal/ide-terminal-palettes.h
@@ -28,7 +28,10 @@
                                         ((c) >= 'a' && (c) <= 'f') ? ((c)-'a'+10) : \
                                         ((c) >= '0' && (c) <= '9') ? ((c)-'0') : \
                                         -1))
-#define _GDK_RGBA_SELECT_COLOR(_str, index3, index6) (sizeof(_str) <= 4 ? _GDK_RGBA_DECODE ((_str)[index3]) : _GDK_RGBA_DECODE ((_str)[index6]))
+#define _GDK_RGBA_COLOR_INDEX(_str, _index) (((_index) < sizeof(_str)) ? (_index) : 0)
+#define _GDK_RGBA_SELECT_COLOR(_str, index3, index6) \
+  (sizeof(_str) <= 5 ? _GDK_RGBA_DECODE ((_str)[_GDK_RGBA_COLOR_INDEX (_str, index3)]) \
+                     : _GDK_RGBA_DECODE ((_str)[_GDK_RGBA_COLOR_INDEX (_str, index6)]))
 #define GDK_RGBA(str) ((GdkRGBA) {\
     ((_GDK_RGBA_SELECT_COLOR(str, 0, 0) << 4) | _GDK_RGBA_SELECT_COLOR(str, 0, 1)) / 255., \
     ((_GDK_RGBA_SELECT_COLOR(str, 1, 2) << 4) | _GDK_RGBA_SELECT_COLOR(str, 1, 3)) / 255., \
