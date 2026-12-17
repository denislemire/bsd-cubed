--- src/bin.js.orig
+++ src/bin.js
@@ -16,7 +16,7 @@
 setConsoleLogDomain(pkg.name);
 GLib.set_application_name("Biblioteca");
 
-if (!Xdp.Portal.running_under_flatpak()) {
+if (!@native_docs@ && !Xdp.Portal.running_under_flatpak()) {
   console.error(
     "Flatpak required\nBiblioteca is only meant to be run sandboxed in a specific target environment.\nBypassing this will exposes users to arbitrary code breakage.",
   );
