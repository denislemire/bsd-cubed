--- src/Shortcuts.js.orig
+++ src/Shortcuts.js
@@ -11,7 +11,7 @@
   application.set_accels_for_action("app.shortcuts", ["<Control>question"]);
 
   const accels = [
-    ["win.new-tab('file:///app/share/doc/gtk4/index.html')", ["<Control>T"]],
+    ["win.new-tab('file://@DOCROOT@/glib-2.0/index.html')", ["<Control>T"]],
     ["win.close-tab", ["<Control>W"]],
     ["win.navigation-forward", ["<Alt>Right"]],
     ["win.navigation-back", ["<Alt>Left"]],
