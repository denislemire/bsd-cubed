--- src/window.js.orig
+++ src/window.js
@@ -161,7 +161,7 @@
     if (this._webview.is_online) this._url_bar.grab_focus();
   };
 
-  newTab = (uri = "file:///app/share/doc/gtk4/index.html") => {
+  newTab = (uri = "file://@DOCROOT@/glib-2.0/index.html") => {
     this._webview = new WebView({
       uri: uri,
       sidebar: this._sidebar,
