--- js/gdm/authServicesLegacy.js.orig
+++ js/gdm/authServicesLegacy.js
@@ -416,5 +416,6 @@
     _connectFingerprintManager() {
-        if (!this._reauthOnly)
+        if (!this._reauthOnly &&
+            !GLib.file_test('%%LOCALBASE%%/etc/pam.d/bsd3-gdm-fingerprint', GLib.FileTest.IS_REGULAR))
             return;
 
         this._fingerprintManager = FingerprintManager.getFingerprintManager();
@@ -438,3 +435,5 @@
         this._updateEnabledMechanisms();
-        this.emit('reset', {softReset: true, reuseEntryText: true});
+        // A soft reset without a user skips GDM's account chooser.
+        if (this._reauthOnly || this._userName)
+            this.emit('reset', {softReset: true, reuseEntryText: true});
     }
