--- src/manuals-bundle-dialog.c.orig
+++ src/manuals-bundle-dialog.c
@@ -152,6 +152,7 @@
                                                  NULL));
     }
 
+#if FOUNDRY_CHECK_VERSION(1, 1, 0)
   if (foundry_documentation_bundle_get_eol (bundle))
     {
       gtk_widget_add_css_class (GTK_WIDGET (row), "warning");
@@ -162,6 +163,7 @@
                                                "valign", GTK_ALIGN_CENTER,
                                                NULL));
     }
+#endif
 
   if (!foundry_documentation_bundle_get_installed (bundle))
     {
