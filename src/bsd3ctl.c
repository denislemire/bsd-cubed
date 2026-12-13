/* SPDX-License-Identifier: BSD-2-Clause */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sysexits.h>

#include <gio/gio.h>

#define LOGIN "org.freedesktop.login1"
#define MANAGER LOGIN ".Manager"
#define CK "org.freedesktop.ConsoleKit"
#define DBUS "org.freedesktop.DBus"

static void
usage(FILE *out)
{
	fprintf(out, "usage: bsd3ctl status | sessions | seats | doctor\n");
}

/* Return an owned reply or report a failed query on stderr. */
static GVariant *
query(GDBusConnection *bus, const char *destination, const char *method,
    const char *arg, const char *type)
{
	g_autoptr(GError) error = NULL;
	GVariant *reply;

	reply = g_dbus_connection_call_sync(bus, destination,
	    arg != NULL ? "/org/freedesktop/DBus" : "/org/freedesktop/login1",
	    arg != NULL ? DBUS : MANAGER, method,
	    arg != NULL ? g_variant_new("(s)", arg) : NULL,
	    G_VARIANT_TYPE(type), G_DBUS_CALL_FLAGS_NO_AUTO_START, 4000, NULL,
	    &error);
	if (reply == NULL) {
		g_autofree char *message = g_strescape(error->message, NULL);

		fprintf(stderr, "bsd3ctl: %s %s: %s\n", method,
		    arg != NULL ? arg : LOGIN, message);
	}
	return (reply);
}

/* Pin manager calls to the original connection across the whole query. */
static char *
owner(GDBusConnection *bus, const char *name)
{
	g_autoptr(GVariant) reply = NULL;
	char *value;

	reply = query(bus, DBUS, "GetNameOwner", name, "(s)");
	if (reply == NULL)
		return (NULL);
	g_variant_get(reply, "(s)", &value);
	return (value);
}

static GVariant *
inventory(GDBusConnection *bus, const char *destination, gboolean seats)
{
	g_autoptr(GVariant) reply = NULL;

	reply = query(bus, destination, seats ? "ListSeats" : "ListSessions",
	    NULL, seats ? "(a(so))" : "(a(susso))");
	if (reply == NULL)
		return (NULL);
	return (g_variant_get_child_value(reply, 0));
}

static void
print_sessions(GVariant *sessions)
{
	GVariantIter iter;
	const char *id, *user, *seat, *path;
	guint32 uid;

	puts("SESSION\tUID\tUSER\tSEAT");
	g_variant_iter_init(&iter, sessions);
	while (g_variant_iter_next(
	    &iter, "(&su&s&s&o)", &id, &uid, &user, &seat, &path)) {
		g_autofree char *sid = g_strescape(id, NULL);
		g_autofree char *name = g_strescape(user, NULL);
		g_autofree char *location = g_strescape(seat, NULL);

		printf("%s\t%u\t%s\t%s\n", sid, uid, *name ? name : "-",
		    *location ? location : "-");
	}
}

static void
print_seats(GVariant *seats)
{
	GVariantIter iter;
	const char *name, *path;

	puts("SEAT\tOBJECT");
	g_variant_iter_init(&iter, seats);
	while (g_variant_iter_next(&iter, "(&s&o)", &name, &path)) {
		g_autofree char *label = g_strescape(name, NULL);

		printf("%s\t%s\n", label, path);
	}
}

int
main(int argc, char **argv)
{
	g_autoptr(GDBusConnection) bus = NULL;
	g_autoptr(GError) error = NULL;
	g_autoptr(GVariant) pid = NULL, sessions = NULL, seats = NULL;
	g_autofree char *login = NULL, *ck = NULL, *after = NULL;
	gboolean doctor, list_sessions, list_seats;
	guint32 process;

	if (argc != 2) {
		usage(stderr);
		return (EX_USAGE);
	}
	if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
		usage(stdout);
		return (0);
	}
	doctor = strcmp(argv[1], "doctor") == 0;
	list_sessions = strcmp(argv[1], "sessions") == 0;
	list_seats = strcmp(argv[1], "seats") == 0;
	if (!doctor && !list_sessions && !list_seats &&
	    strcmp(argv[1], "status") != 0) {
		usage(stderr);
		return (EX_USAGE);
	}
	bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, &error);
	if (bus == NULL) {
		fprintf(stderr, "bsd3ctl: system bus: %s\n", error->message);
		return (EXIT_FAILURE);
	}
	if (doctor) {
		puts("OK  System bus");
		ck = owner(bus, CK);
		if (ck != NULL)
			puts("OK  ConsoleKit owner");
		else
			fprintf(
			    stderr, "Check ConsoleKit and its D-Bus policy.\n");
	}
	login = owner(bus, LOGIN);
	if (login == NULL) {
		fprintf(stderr,
		    "Check service bsddd status and the login1 policy.\n");
		return (EXIT_FAILURE);
	}
	if (!list_sessions && !list_seats) {
		pid = query(
		    bus, DBUS, "GetConnectionUnixProcessID", login, "(u)");
		if (pid == NULL)
			return (EXIT_FAILURE);
		g_variant_get(pid, "(u)", &process);
		printf("%slogin1 owner: %s (PID %u)\n", doctor ? "OK  " : "",
		    login, process);
	}
	if (!list_seats)
		sessions = inventory(bus, login, FALSE);
	if (!list_sessions)
		seats = inventory(bus, login, TRUE);
	after = owner(bus, LOGIN);
	if (g_strcmp0(login, after) != 0) {
		fprintf(stderr, "bsd3ctl: login1 owner changed, retry\n");
		return (EXIT_FAILURE);
	}
	if (list_sessions && sessions != NULL)
		print_sessions(sessions);
	if (list_seats && seats != NULL)
		print_seats(seats);
	if (!list_sessions && !list_seats) {
		if (sessions != NULL)
			printf("%sSessions: %zu\n", doctor ? "OK  " : "",
			    g_variant_n_children(sessions));
		if (seats != NULL)
			printf("%sSeats: %zu\n", doctor ? "OK  " : "",
			    g_variant_n_children(seats));
	}
	if (doctor) {
		g_autofree char *current = owner(bus, CK);

		if (ck == NULL || g_strcmp0(ck, current) != 0) {
			fprintf(stderr,
			    "bsd3ctl: ConsoleKit unavailable or changed, retry\n");
			return (EXIT_FAILURE);
		}
	}
	if ((!list_seats && sessions == NULL) ||
	    (!list_sessions && seats == NULL))
		return (EXIT_FAILURE);
	return (0);
}
