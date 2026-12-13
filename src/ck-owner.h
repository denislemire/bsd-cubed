/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_CK_OWNER_H
#define BSD3_CK_OWNER_H

#include <gio/gio.h>

/* A connection can relinquish the service name and stay on the bus. */
static inline gboolean
bsd3_ck_owner_matches(GDBusConnection *bus, const char *expected)
{
	g_autoptr(GVariant) reply = NULL;
	const char *owner;

	reply = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
	    "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetNameOwner",
	    g_variant_new("(s)", "org.freedesktop.ConsoleKit"),
	    G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL,
	    NULL);
	if (reply == NULL)
		return (FALSE);
	g_variant_get(reply, "(&s)", &owner);
	return (g_strcmp0(owner, expected) == 0);
}

#endif
