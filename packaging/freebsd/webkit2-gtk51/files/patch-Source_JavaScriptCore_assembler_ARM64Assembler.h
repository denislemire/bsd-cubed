--- Source/JavaScriptCore/assembler/ARM64Assembler.h.orig
+++ Source/JavaScriptCore/assembler/ARM64Assembler.h
@@ -4017,4 +4017,7 @@
         sys_icache_invalidate(code, size);
+#elif OS(FREEBSD)
+        auto* begin = static_cast<char*>(code);
+        __builtin___clear_cache(begin, begin + size);
 #elif OS(FUCHSIA)
         zx_cache_flush(code, size, ZX_CACHE_FLUSH_INSN);
 #elif OS(LINUX)
