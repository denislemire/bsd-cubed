/* SPDX-License-Identifier: BSD-2-Clause */
#include <string.h>

#include "discovery.h"
#include "seat-name.h"
#include "seats.h"
#define CK "org.freedesktop.ConsoleKit"
#define ROOT "/org/freedesktop/ConsoleKit"

/* Escape underscores and leading digits in D-Bus path components. */
static char *
bsd3_seat_component(const char *name)
{
	GString *encoded = g_string_new(NULL);
	const unsigned char *p;
	for (p = (const unsigned char *)name; *p != '\0'; p++) {
		if (g_ascii_isalpha(*p) ||
		    (p != (const unsigned char *)name && g_ascii_isdigit(*p)))
			g_string_append_c(encoded, *p);
		else
			g_string_append_printf(encoded, "_%02x", *p);
	}
	return (g_string_free(encoded, FALSE));
}

static void
destroy(gpointer data)
{
	struct bsd3_seat *seat = data;
	g_free(seat->name);
	g_free(seat->component);
	g_free(seat->path);
	g_free(seat->owner);
	g_free(seat);
}

static GVariant *
request(GDBusConnection *bus, const char *owner, const char *path,
    const char *iface, const char *method, GVariant *args, const char *type,
    GError **error)
{
	int timeout = bsd3_discovery_timeout();

	if (timeout == 0) {
		if (args != NULL)
			g_variant_unref(g_variant_ref_sink(args));
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT,
		    "Seat discovery timed out");
		return (NULL);
	}
	return (g_dbus_connection_call_sync(bus, owner, path, iface, method,
	    args, G_VARIANT_TYPE(type), 0, timeout, NULL, error));
}

static GPtrArray *
inventory(GDBusConnection *bus, const char *owner, GError **error)
{
	GVariant *reply, *paths;
	GPtrArray *seats = g_ptr_array_new_with_free_func(destroy);
	g_autoptr(GHashTable) seen = g_hash_table_new(g_str_hash, g_str_equal);
	g_autoptr(GHashTable) names = g_hash_table_new(g_str_hash, g_str_equal);
	struct bsd3_seat *seat;
	gsize i;

	reply = request(bus, owner, ROOT "/Manager", CK ".Manager", "GetSeats",
	    NULL, "(ao)", error);
	if (reply == NULL) {
		goto failed;
	}
	paths = g_variant_get_child_value(reply, 0);
	g_variant_unref(reply);
	if (g_variant_n_children(paths) > 256) {
		g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_LIMITS_EXCEEDED,
		    "Too many backend seats");
		g_variant_unref(paths);
		goto failed;
	}
	for (i = 0; i < g_variant_n_children(paths); i++) {
		const char *path;
		g_variant_get_child(paths, i, "&o", &path);
		if (g_hash_table_contains(seen, path))
			continue;
		if (!g_str_has_prefix(path, ROOT "/") ||
		    path[strlen(ROOT "/")] == '\0' ||
		    strchr(path + strlen(ROOT "/"), '/') != NULL) {
			g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_FAILED,
			    "Invalid backend seat path");
			g_variant_unref(paths);
			goto failed;
		}
		reply = request(bus, owner, path, CK ".Seat", "GetName", NULL,
		    "(s)", error);
		if (reply == NULL) {
			g_variant_unref(paths);
			goto failed;
		}
		seat = g_new0(struct bsd3_seat, 1);
		g_variant_get(reply, "(s)", &seat->name);
		g_variant_unref(reply);
		if (!bsd3_valid_seat_name(seat->name) ||
		    !g_hash_table_add(names, seat->name)) {
			destroy(seat);
			g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_FAILED,
			    "Invalid or ambiguous backend seat name");
			g_variant_unref(paths);
			goto failed;
		}
		seat->component = bsd3_seat_component(seat->name);
		seat->path = g_strdup(path);
		seat->owner = g_strdup(owner);
		g_ptr_array_add(seats, seat);
		g_hash_table_add(seen, seat->path);
	}
	g_variant_unref(paths);
	return (seats);
failed:
	g_ptr_array_unref(seats);
	return (NULL);
}

GPtrArray *
bsd3_seats_list(GDBusConnection *bus, GError **error)
{
	g_autofree char *owner = NULL;
	GVariant *reply;

	reply = request(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
	    "org.freedesktop.DBus", "NameHasOwner", g_variant_new("(s)", CK),
	    "(b)", error);
	if (reply == NULL)
		return (NULL);
	gboolean running;
	g_variant_get(reply, "(b)", &running);
	g_variant_unref(reply);
	if (!running) {
		reply = request(bus, "org.freedesktop.DBus",
		    "/org/freedesktop/DBus", "org.freedesktop.DBus",
		    "StartServiceByName", g_variant_new("(su)", CK, 0U), "(u)",
		    error);
		if (reply == NULL)
			return (NULL);
		g_variant_unref(reply);
	}
	reply = request(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
	    "org.freedesktop.DBus", "GetNameOwner", g_variant_new("(s)", CK),
	    "(s)", error);
	if (reply == NULL)
		return (NULL);
	g_variant_get(reply, "(s)", &owner);
	g_variant_unref(reply);
	return (inventory(bus, owner, error));
}

/* A seatless session returns NULL without an error. */
static struct bsd3_seat *
resolve(GDBusConnection *bus, const char *owner, const char *session,
    GError **error)
{
	g_autoptr(GVariant) reply = NULL;
	g_autoptr(GPtrArray) seats = NULL;
	struct bsd3_seat *seat;
	const char *path;
	guint i;

	reply = request(bus, owner, session, CK ".Session", "GetSeatId", NULL,
	    "(o)", error);
	if (reply == NULL)
		return (NULL);
	g_variant_get(reply, "(&o)", &path);
	if (strcmp(path, "/") == 0)
		return (NULL);
	seats = inventory(bus, owner, error);
	if (seats == NULL)
		return (NULL);
	for (i = 0; i < seats->len; i++) {
		seat = g_ptr_array_index(seats, i);
		if (strcmp(path, seat->path) == 0)
			return (g_ptr_array_steal_index(seats, i));
	}
	g_set_error_literal(error, G_DBUS_ERROR, G_DBUS_ERROR_FAILED,
	    "Session seat is absent from its backend owner's inventory");
	return (NULL);
}

char *
bsd3_switch_path(GDBusConnection *bus, const char *owner, const char *session,
    const char *component, GError **error)
{
	struct bsd3_seat *seat;
	char *path = NULL;

	seat = resolve(bus, owner, session, error);
	if (seat != NULL) {
		if (strcmp(component, seat->component) == 0)
			path = g_steal_pointer(&seat->path);
		destroy(seat);
	}
	return (path);
}

GVariant *
bsd3_session_seat(GDBusConnection *bus, const char *id, GError **error)
{
	g_autoptr(GVariant) reply = NULL;
	g_autofree char *session = NULL, *path = NULL;
	GError *local = NULL;
	struct bsd3_seat *seat;
	const char *owner;
	GVariant *result;

	reply = request(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
	    "org.freedesktop.DBus", "GetNameOwner", g_variant_new("(s)", CK),
	    "(s)", error);
	if (reply == NULL)
		return (NULL);
	g_variant_get(reply, "(&s)", &owner);
	session = g_strconcat(ROOT "/", id, NULL);
	seat = resolve(bus, owner, session, &local);
	if (local != NULL) {
		g_propagate_error(error, local);
		return (NULL);
	}
	if (seat == NULL)
		return (g_variant_new("(so)", "", "/"));
	path =
	    g_strconcat("/org/freedesktop/login1/seat/", seat->component, NULL);
	result = g_variant_new("(so)", seat->name, path);
	destroy(seat);
	return (result);
}

GVariant *
bsd3_seat_property(GDBusConnection *bus, const char *component,
    const char *name, GError **error)
{
	GPtrArray *seats = bsd3_seats_list(bus, error);
	GVariant *result = NULL;
	if (seats == NULL)
		return (NULL);
	for (guint i = 0; i < seats->len; i++) {
		struct bsd3_seat *seat = g_ptr_array_index(seats, i);
		if (strcmp(component, seat->component) != 0)
			continue;
		if (strcmp(name, "Id") == 0)
			result = g_variant_new_string(seat->name);
		else if (strcmp(name, "CanTTY") == 0) {
			GVariant *reply =
			    request(bus, seat->owner, seat->path, CK ".Seat",
			        "CanActivateSessions", NULL, "(b)", error);
			if (reply != NULL) {
				result = g_variant_get_child_value(reply, 0);
				g_variant_unref(reply);
			}
		} else if (strcmp(name, "CanGraphical") == 0) {
			GVariant *reply = request(bus, seat->owner, seat->path,
			    "org.freedesktop.DBus.Properties", "Get",
			    g_variant_new("(ss)", CK ".Seat", "CanGraphical"),
			    "(v)", error);
			if (reply != NULL) {
				GVariant *value;
				g_variant_get(reply, "(v)", &value);
				g_variant_unref(reply);
				if (g_variant_is_of_type(
				        value, G_VARIANT_TYPE_BOOLEAN))
					result = value;
				else {
					g_variant_unref(value);
					g_set_error(error, G_DBUS_ERROR,
					    G_DBUS_ERROR_FAILED,
					    "Invalid capability type");
				}
			}
		} else
			g_set_error(error, G_DBUS_ERROR,
			    G_DBUS_ERROR_UNKNOWN_PROPERTY,
			    "Unsupported seat property");
		g_ptr_array_unref(seats);
		return (result);
	}
	g_ptr_array_unref(seats);
	g_set_error(
	    error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_OBJECT, "Unknown seat");
	return (NULL);
}
