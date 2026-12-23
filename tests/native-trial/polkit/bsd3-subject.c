/* SPDX-License-Identifier: BSD-2-Clause */
#include <stdlib.h>
#include <string.h>
#include "bsd3-subject.h"

char *
bsd3_polkit_session(PolkitSubject *subject)
{
	if (POLKIT_IS_SYSTEM_BUS_NAME(subject)) {
		const char *name = polkit_system_bus_name_get_name(
		    POLKIT_SYSTEM_BUS_NAME(subject));
		if (!name || !g_dbus_is_unique_name(name))
			return (NULL);
		g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
		if (!bus)
			return (NULL);
		g_autoptr(GVariant) reply = g_dbus_connection_call_sync(bus,
		    "org.freedesktop.login1", "/org/freedesktop/login1",
		    "org.bsd3.DisplayRegistry", "SessionForBusName",
		    g_variant_new("(s)", name), G_VARIANT_TYPE("(su)"),
		    G_DBUS_CALL_FLAGS_NO_AUTO_START, 2000, NULL, NULL);
		if (!reply)
			return (NULL);
		const char *id;
		guint uid;
		g_variant_get(reply, "(&su)", &id, &uid);
		g_autoptr(PolkitUnixUser) user = polkit_system_bus_name_get_user_sync(
		    POLKIT_SYSTEM_BUS_NAME(subject), NULL, NULL);
		if (!user || !uid || polkit_unix_user_get_uid(user) != (gint)uid)
			return (NULL);
		return (g_strdup(id));
	}
	if (!POLKIT_IS_UNIX_PROCESS(subject))
		return (NULL);
	PolkitUnixProcess *process = POLKIT_UNIX_PROCESS(subject);
	pid_t pid = polkit_unix_process_get_pid(process);
	gint uid = polkit_unix_process_get_uid(process);
	g_autofree char *id = NULL, *klass = NULL;
	uid_t owner;
	if (pid <= 1 || uid <= 0 || !polkit_subject_exists_sync(subject, NULL, NULL) ||
	    sd_pid_get_session(pid, &id) != 0 || sd_session_get_uid(id, &owner) != 0 ||
	    owner != (uid_t)uid || sd_session_get_class(id, &klass) != 0 ||
	    strcmp(klass, "user") || !polkit_subject_exists_sync(subject, NULL, NULL))
		return (NULL);
	return (g_steal_pointer(&id));
}
