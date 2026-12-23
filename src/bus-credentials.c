/* SPDX-License-Identifier: BSD-2-Clause */
#include <unistd.h>
#include <string.h>
#include <gio/gunixfdlist.h>
#include "control.h"
#include "hardening.h"

/* One credential snapshot. ProcessFD is held open across the session lookup. */
gboolean
bsd3_peer_credentials(GDBusConnection *bus, const char *sender, pid_t *pid,
    uid_t *uid, bool *pinned, int *fd_out)
{
	GError *error = NULL;
	GUnixFDList *fds = NULL;
	GVariant *reply, *dict, *entry, *value;
	GVariantIter iter;
	const char *key;
	bool have_uid = false, have_pid = false, have_fd = false;
	uid_t got_uid = 0;
	pid_t got_pid = 0;
	gint32 handle = -1;
	int fd = -1;

	*fd_out = -1;
	reply = g_dbus_connection_call_with_unix_fd_list_sync(bus,
	    "org.freedesktop.DBus", "/org/freedesktop/DBus",
	    "org.freedesktop.DBus", "GetConnectionCredentials",
	    g_variant_new("(s)", sender), G_VARIANT_TYPE("(a{sv})"),
	    G_DBUS_CALL_FLAGS_NONE, 3000, NULL, &fds, NULL, &error);
	if (reply == NULL) {
		g_clear_error(&error);
		return (FALSE);
	}
	dict = g_variant_get_child_value(reply, 0);
	g_variant_iter_init(&iter, dict);
	while ((entry = g_variant_iter_next_value(&iter)) != NULL) {
		g_variant_get(entry, "{&sv}", &key, &value);
		if (!have_uid && strcmp(key, "UnixUserID") == 0 &&
		    g_variant_is_of_type(value, G_VARIANT_TYPE_UINT32)) {
			got_uid = g_variant_get_uint32(value);
			have_uid = true;
		} else if (!have_pid && strcmp(key, "ProcessID") == 0 &&
		    g_variant_is_of_type(value, G_VARIANT_TYPE_UINT32)) {
			guint32 raw = g_variant_get_uint32(value);
			if (raw > 0 && raw <= G_MAXINT32) {
				got_pid = (pid_t)raw;
				have_pid = true;
			}
		} else if (!have_fd && strcmp(key, "ProcessFD") == 0 &&
		    g_variant_is_of_type(value, G_VARIANT_TYPE_HANDLE)) {
			handle = g_variant_get_handle(value);
			have_fd = true;
		}
		g_variant_unref(value);
		g_variant_unref(entry);
	}
	g_variant_unref(dict);
	g_variant_unref(reply);
	if (have_fd) {
		if (fds == NULL || handle < 0 ||
		    (fd = g_unix_fd_list_get(fds, handle, &error)) < 0) {
			g_clear_error(&error);
			g_clear_object(&fds);
			return (FALSE);
		}
	}
	g_clear_object(&fds);
	if (!bsd3_peer_identity(have_uid, got_uid, have_pid, got_pid, have_fd,
	        fd, pid, pinned)) {
		if (fd >= 0)
			close(fd);
		return (FALSE);
	}
	*uid = got_uid;
	*fd_out = fd;
	return (TRUE);
}
