--- build-aux/build-index.js.orig
+++ build-aux/build-index.js
@@ -70,13 +70,15 @@
 await loadDocs();
 
 async function loadDocs() {
-  await scanLibraries(Gio.File.new_for_path("/app/share/doc"));
+  const docroot = Gio.File.new_for_path("@DOCROOT@");
+  await Promise.all(["glib-2.0", "gobject-2.0", "gio-2.0"].map((name) => loadLibrary(docroot.get_child(name))));
   sort_index(DOC_INDEX);
 
-  const [pkgdatadir] = ARGV;
+  const [install_dir] = ARGV;
+  const pkgdatadir = (GLib.getenv("DESTDIR") ?? "") + install_dir;
   GLib.mkdir_with_parents(pkgdatadir, 0o755);
 
-  const start_index = DOC_INDEX.findIndex((doc) => doc.name === "Gtk-4.0");
+  const start_index = DOC_INDEX.findIndex((doc) => doc.name === "GLib-2.0");
 
   await Gio.File.new_for_path(pkgdatadir)
     .get_child("doc-index.json")
