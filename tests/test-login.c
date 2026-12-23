/* SPDX-License-Identifier: BSD-2-Clause */
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <gio/gio.h>
#include <gio/gunixfdlist.h>
#include "bsd3/sd-login.h"
#include "ck-owner.h"
#include "supervisor.h"
#include "bsd3/greeter-session.h"
#include "power-auth.h"
#define CK "org.freedesktop.ConsoleKit"
#define MANAGER "/org/freedesktop/ConsoleKit/Manager"
static GDBusConnection *bus;
static gboolean peer_pid_available = TRUE;

static GVariant *
call(const char *dest, const char *path, const char *iface,
    const char *method, GVariant *args, const char *type)
{
	GError *error = NULL;
	GVariant *r = g_dbus_connection_call_sync(bus, dest, path, iface, method,
	    args, G_VARIANT_TYPE(type), 0, 3000, NULL, &error);
	g_assert_no_error(error);
	g_assert_nonnull(r);
	return (r);
}

static void
mode(const char *value)
{
	GVariant *r = call(CK, MANAGER, "org.bsd3.Test", "SetMode",
	    g_variant_new("(s)", value), "()");
	g_variant_unref(r);
}

static void
test_supervision(void)
{
	GVariant *reply;
	const char *owner;
	pid_t child;

	reply = call("org.freedesktop.DBus", "/org/freedesktop/DBus",
	    "org.freedesktop.DBus", "GetNameOwner", g_variant_new("(s)", CK),
	    "(s)");
	g_variant_get(reply, "(&s)", &owner);
	g_assert_true(bsd3_ck_owner_matches(bus, owner));
	g_assert_false(bsd3_ck_owner_matches(bus,
	    g_dbus_connection_get_unique_name(bus)));
	g_variant_unref(reply);

	child = fork();
	g_assert_cmpint(child, >=, 0);
	if (child == 0) {
		sleep(3);
		_exit(0);
	}
	g_assert_cmpint(bsd3_drain_children(0), ==, -1);
	g_assert_cmpint(errno, ==, ETIMEDOUT);
	g_assert_cmpint(kill(child, SIGTERM), ==, 0);
	g_assert_cmpint(bsd3_drain_children(2), ==, 0);
}

static void
test_discovery(void)
{
	char *id = NULL, *type = NULL, *seat = NULL;
	uid_t uid = 0;
	GVariant *r;
	guint32 pid;
	g_assert_cmpint(sd_pid_get_session(0, &id), ==, 0);
	g_assert_cmpstr(id, ==, "Session1");
	free(id);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetLastPid", NULL, "(u)");
	g_variant_get(r, "(u)", &pid);
	g_assert_cmpuint(pid, ==, (guint32)getpid());
	g_variant_unref(r);
	g_assert_cmpint(sd_session_get_type("Session2", &type), ==, 0);
	g_assert_cmpstr(type, ==, "wayland"); free(type);
	g_assert_cmpint(sd_session_get_uid("Session1", &uid), ==, 0);
	g_assert_cmpuint(uid, ==, 1000);
	g_assert_cmpint(sd_session_get_seat("Session2", &seat), ==, 0);
	g_assert_cmpstr(seat, ==, "seat0"); free(seat);
	g_assert_cmpint(sd_session_is_active("Session2"), ==, 0);
	g_assert_cmpint(sd_session_is_active("Session3"), ==, 1);
	char *service = NULL, *tty = NULL;
	unsigned vt = 0;
	g_assert_cmpint(sd_session_get_service("Session2", &service), ==, 0);
	g_assert_cmpstr(service, ==, "gdm-password"); free(service);
	g_assert_cmpint(sd_session_get_tty("Session2", &tty), ==, 0);
	g_assert_cmpstr(tty, ==, "ttyv9"); free(tty);
	g_assert_cmpint(sd_session_get_vt("Session2", &vt), ==, 0);
	g_assert_cmpuint(vt, ==, 10);
	g_assert_cmpint(sd_session_is_remote("Session2"), ==, 0);
	g_assert_cmpint(sd_session_is_remote("Session1"), ==, 1);
	service = tty = NULL;
	g_assert_cmpint(sd_session_get_service("Session1", &service), ==, -ENXIO);
	g_assert_cmpint(sd_session_get_tty("Session1", &tty), ==, -ENXIO);
	g_assert_cmpint(sd_session_get_vt("Session1", &vt), ==, -ENXIO);
	g_assert_null(service); g_assert_null(tty); g_assert_cmpuint(vt, ==, 10);
	char *active = NULL;
	g_assert_cmpint(bsd3_seat_get_active_session("seat0", &active), ==, 0);
	g_assert_cmpstr(active, ==, "Session2");
	free(active);
	active = NULL;
	g_assert_cmpint(bsd3_seat_can_graphical("seat0"), ==, 1);
	g_assert_cmpint(bsd3_seat_can_graphical("missing-seat"), ==, -ENXIO);
	mode("duplicate-seat");
	g_assert_cmpint(bsd3_seat_can_graphical("seat0"), ==, -EPROTO);
	mode("empty");
	g_assert_cmpint(bsd3_seat_get_active_session("seat0", &active), ==, -ENODATA);
	g_assert_null(active);
	mode("normal");
	GError *error = NULL;
	g_assert_true(bsd3_activate_display_session(bus, "seat0", "Session2", NULL, &error));
	g_assert_no_error(error);
	g_assert_false(bsd3_activate_display_session(bus, "seat1", "Session2", NULL, &error));
	g_assert_error(error, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED);
	g_clear_error(&error);
	g_assert_true(bsd3_unlock_display_session(bus, "Session2", &error));
	mode("denied");
	g_assert_false(bsd3_unlock_display_session(bus, "Session2", &error));
	g_assert_nonnull(error);
	g_clear_error(&error);
	mode("normal");
}

static void
test_enumeration(void)
{
	char **list = NULL;
	g_assert_cmpint(sd_get_sessions(&list), ==, 5);
	g_assert_cmpuint(g_strv_length(list), ==, 5); g_strfreev(list);
	g_assert_cmpint(sd_uid_get_sessions(1000, 1, &list), ==, 3);
	g_assert_cmpuint(g_strv_length(list), ==, 3); g_strfreev(list);
	g_assert_cmpint(sd_uid_get_sessions(1000, 0, &list), ==, 4);
	g_assert_cmpuint(g_strv_length(list), ==, 4); g_strfreev(list);
	g_assert_cmpint(sd_uid_get_sessions(1000, -1, &list), ==, 5);
	g_assert_cmpuint(g_strv_length(list), ==, 5); g_strfreev(list);
	g_assert_cmpint(sd_uid_get_sessions(1000, 1, NULL), ==, 3);
	g_assert_cmpint(sd_uid_get_sessions(9999, 0, &list), ==, 0);
	g_assert_nonnull(list); g_assert_null(list[0]); g_strfreev(list);
}

static void
test_display(void)
{
	char *id = NULL;
	g_assert_cmpint(sd_uid_get_display(1000, &id), ==, 0);
	/* Oldest graphical user session wins over newer active session/TTY/greeter. */
	g_assert_cmpstr(id, ==, "Session2"); free(id);
	id = NULL;
	g_assert_cmpint(sd_uid_get_display(9999, &id), ==, -ENODATA);
	g_assert_null(id);
	mode("bad-time");
	g_assert_cmpint(sd_uid_get_display(1000, &id), ==, -EPROTO);
	g_assert_null(id);
	mode("normal");
}

static void
test_errors(void)
{
	char *out = NULL;
	char **list = NULL;
	g_assert_cmpint(sd_pid_get_session(-1, &out), ==, -EINVAL);
	g_assert_cmpint(sd_pid_get_session(0, NULL), ==, -EINVAL);
	g_assert_cmpint(sd_session_get_type("../../root", &out), ==, -EINVAL);
	g_assert_cmpint(sd_session_get_type("Session1/Other", &out), ==, -EINVAL);
	g_assert_cmpint(sd_session_get_type("Session", &out), ==, -EINVAL);
	g_assert_cmpint(sd_uid_get_sessions((uid_t)-1, 0, NULL), ==, -EINVAL);
	g_assert_cmpint(sd_pid_get_session(99999999, &out), ==, -ENODATA);
	g_assert_null(out);
	mode("denied");
	g_assert_cmpint(sd_session_get_type("Session1", &out), ==, -EACCES);
	g_assert_null(out);
	mode("bad-path");
	g_assert_cmpint(sd_get_sessions(&list), ==, -EPROTO);
	g_assert_null(list);
	mode("empty");
	g_assert_cmpint(sd_get_sessions(&list), ==, 0);
	g_assert_null(list[0]); g_strfreev(list);
	mode("normal");
}

static void
test_daemon(void)
{
	if (!peer_pid_available) {
		g_test_skip("Host D-Bus cannot report peer PIDs; requires native FreeBSD CI");
		return;
	}
	const char *path;
	GVariant *r, *value;
	GError *error = NULL;
	guint32 pid;
	r = call("org.freedesktop.login1", "/org/freedesktop/login1",
	    "org.freedesktop.login1.Manager", "GetSessionByPID",
	    g_variant_new("(u)", 0U), "(o)");
	g_variant_get(r, "(&o)", &path);
	g_assert_cmpstr(path, ==, "/org/freedesktop/login1/session/Session1");
	g_variant_unref(r);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetLastPid", NULL, "(u)");
	g_variant_get(r, "(u)", &pid);
	g_assert_cmpuint(pid, ==, (guint32)getpid()); g_variant_unref(r);
	r = call("org.freedesktop.login1", "/org/freedesktop/login1/session/Session2",
	    "org.freedesktop.DBus.Properties", "Get",
	    g_variant_new("(ss)", "org.freedesktop.login1.Session", "Type"), "(v)");
	g_variant_get(r, "(v)", &value);
	g_assert_cmpstr(g_variant_get_string(value, NULL), ==, "wayland");
	g_variant_unref(value); g_variant_unref(r);
	r = call("org.freedesktop.login1", "/org/freedesktop/login1",
	    "org.freedesktop.login1.Manager", "ListSessions", NULL, "(a(susso))");
	value = g_variant_get_child_value(r, 0);
	g_assert_cmpuint(g_variant_n_children(value), ==, 5);
	g_variant_unref(value); g_variant_unref(r);
	r = g_dbus_connection_call_sync(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1/session/Session1", "org.freedesktop.login1.Session",
	    "SetBrightness", g_variant_new("(ssu)", "backlight", "test", 1U), NULL, 0, 3000, NULL, &error);
	g_assert_null(r);
	g_assert_error(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD);
	g_clear_error(&error);
}

static GDBusConnection *
client_connection(void)
{
	GError *error = NULL;
	char *address = g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SYSTEM, NULL, &error);
	GDBusConnection *client;
	g_assert_no_error(error);
	client = g_dbus_connection_new_for_address_sync(address,
	    G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
	    G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION, NULL, NULL, &error);
	g_free(address);
	g_assert_no_error(error);
	g_dbus_connection_set_exit_on_close(client, FALSE);
	return (client);
}

static void
control(GDBusConnection *client, const char *id, const char *method,
    gboolean force, const char *expected_error)
{
	GError *error = NULL;
	char *path = g_strconcat("/org/freedesktop/login1/session/", id, NULL);
	GVariant *r = g_dbus_connection_call_sync(client, "org.freedesktop.login1",
	    path, "org.freedesktop.login1.Session", method,
	    strcmp(method, "TakeControl") == 0 ? g_variant_new("(b)", force) : NULL,
	    G_VARIANT_TYPE("()"), 0, 3000, NULL, &error);
	g_free(path);
	if (expected_error == NULL) {
		g_assert_no_error(error);
		g_assert_nonnull(r);
		g_variant_unref(r);
	} else {
		char *remote;
		g_assert_null(r);
		g_assert_nonnull(error);
		remote = g_dbus_error_get_remote_error(error);
		g_assert_cmpstr(remote, ==, expected_error);
		g_free(remote);
		g_error_free(error);
	}
}

static void
list_done(GObject *source, GAsyncResult *result, gpointer data)
{
	GError *error = NULL;
	GVariant *reply;

	reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source),
	    result, &error);
	g_assert_no_error(error);
	g_assert_nonnull(reply);
	g_variant_unref(reply);
	g_main_loop_quit(data);
}

static void
test_slow_discovery(void)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);

	gboolean held = FALSE;
	GVariant *reply;
	int i;

	mode("hold-list");
	g_dbus_connection_call(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1", "org.freedesktop.login1.Manager",
	    "ListSessions", NULL, G_VARIANT_TYPE("(a(susso))"), 0, 5000,
	    NULL, list_done, loop);
	for (i = 0; i < 100 && !held; i++) {
		g_usleep(10000);
		reply = call(CK, MANAGER, "org.bsd3.Test", "ListHeld", NULL,
		    "(b)");
		g_variant_get(reply, "(b)", &held);
		g_variant_unref(reply);
	}
	g_assert_true(held);
	/* The same connection must receive a reply before we release the list. */
	control(bus, "Session6", "TakeControl", TRUE,
	    "org.freedesktop.DBus.Error.NotSupported");
	mode("normal");
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

static void
wait_no_controllers(void)
{
	unsigned int i;
	guint32 takes, releases, active = 1;
	for (i = 0; i < 100; i++) {
		GVariant *r = call(CK, MANAGER, "org.bsd3.Test", "GetCounters", NULL, "(uuu)");
		g_variant_get(r, "(uuu)", &takes, &releases, &active);
		g_variant_unref(r);
		if (active == 0)
			return;
		g_usleep(20000);
	}
	g_assert_cmpuint(active, ==, 0);
}

static void
test_control_ownership(void)
{
	if (!peer_pid_available) {
		g_test_skip("Host D-Bus cannot report peer PIDs; requires native FreeBSD CI");
		return;
	}
	GDBusConnection *first = client_connection(), *second = client_connection();
	GVariant *r;
	guint32 takes, releases, active;
	mode("control");
	control(first, "Session6", "TakeControl", TRUE,
	    "org.freedesktop.DBus.Error.NotSupported");
	control(first, "Session7", "TakeControl", FALSE,
	    "org.freedesktop.DBus.Error.AccessDenied");
	mode("uid-mismatch");
	control(first, "Session8", "TakeControl", FALSE,
	    "org.freedesktop.DBus.Error.AccessDenied");
	mode("control");
	control(first, "Session6", "TakeControl", FALSE, NULL);
	control(first, "Session6", "TakeControl", FALSE, NULL);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetCounters", NULL, "(uuu)");
	g_variant_get(r, "(uuu)", &takes, &releases, &active);
	g_assert_cmpuint(takes, ==, 1);
	g_assert_cmpuint(active, ==, 1);
	g_variant_unref(r);
	control(second, "Session6", "TakeControl", FALSE,
	    "org.freedesktop.login1.SessionBusy");
	control(second, "Session6", "ReleaseControl", FALSE,
	    "org.freedesktop.DBus.Error.AccessDenied");
	control(first, "Session7", "ReleaseControl", FALSE,
	    "org.freedesktop.DBus.Error.AccessDenied");
	control(first, "Session6", "ReleaseControl", FALSE, NULL);
	control(first, "Session6", "ReleaseControl", FALSE,
	    "org.freedesktop.DBus.Error.AccessDenied");
	control(second, "Session6", "TakeControl", FALSE, NULL);
	g_dbus_connection_close_sync(second, NULL, NULL);
	g_object_unref(second);
	wait_no_controllers();
	control(first, "Session6", "TakeControl", FALSE, NULL);
	control(first, "Session6", "ReleaseControl", FALSE, NULL);
	g_dbus_connection_close_sync(first, NULL, NULL);
	g_object_unref(first);
	mode("normal");
}

static void
test_control_failures(void)
{
	if (!peer_pid_available) {
		g_test_skip("Host D-Bus cannot report peer PIDs; requires native FreeBSD CI");
		return;
	}
	GDBusConnection *client = client_connection();
	mode("unsupported");
	control(client, "Session6", "TakeControl", FALSE,
	    "org.freedesktop.DBus.Error.NotSupported");
	mode("take-fail");
	control(client, "Session6", "TakeControl", FALSE,
	    "org.freedesktop.DBus.Error.Failed");
	wait_no_controllers();
	mode("control");
	control(client, "Session6", "TakeControl", FALSE, NULL);
	mode("release-fail");
	control(client, "Session6", "ReleaseControl", FALSE,
	    "org.freedesktop.DBus.Error.Failed");
	wait_no_controllers();
	mode("control");
	control(client, "Session6", "TakeControl", FALSE, NULL);
	mode("restart");
	control(client, "Session6", "ReleaseControl", FALSE,
	    "org.freedesktop.DBus.Error.AccessDenied");
	wait_no_controllers();
	mode("control");
	control(client, "Session6", "TakeControl", FALSE, NULL);
	control(client, "Session6", "ReleaseControl", FALSE, NULL);
	g_dbus_connection_close_sync(client, NULL, NULL);
	g_object_unref(client);
	mode("normal");
}

static void
test_missing_credentials(void)
{
	GDBusConnection *client;
	if (peer_pid_available) {
		g_test_skip("Host provides peer process IDs");
		return;
	}
	client = client_connection();
	mode("control");
	control(client, "Session6", "TakeControl", FALSE,
	    "org.freedesktop.DBus.Error.AccessDenied");
	wait_no_controllers();
	g_dbus_connection_close_sync(client, NULL, NULL);
	g_object_unref(client);
	mode("normal");
}

static GVariant *
device_request(GDBusConnection *client, const char *method, guint32 major,
    guint32 minor, GUnixFDList **fds, const char *expected_error)
{
	GError *error = NULL;
	GVariant *reply = g_dbus_connection_call_with_unix_fd_list_sync(client,
	    "org.freedesktop.login1", "/org/freedesktop/login1/session/Session6",
	    "org.freedesktop.login1.Session", method, g_variant_new("(uu)", major, minor),
	    G_VARIANT_TYPE(strcmp(method, "TakeDevice") == 0 ? "(hb)" : "()"),
	    0, 3000, NULL, fds, NULL, &error);
	if (expected_error != NULL) {
		char *remote;
		g_assert_null(reply);
		g_assert_nonnull(error);
		remote = g_dbus_error_get_remote_error(error);
		g_assert_cmpstr(remote, ==, expected_error);
		g_free(remote);
		g_error_free(error);
		return (NULL);
	}
	g_assert_no_error(error);
	g_assert_nonnull(reply);
	return (reply);
}

static void
consume_descriptor(GVariant *reply, GUnixFDList *fds, char expected, gboolean paused)
{
	GError *error = NULL;
	gint handle, fd;
	gboolean actual_paused;
	char marker = 0;
	g_assert_nonnull(fds);
	g_assert_cmpint(g_unix_fd_list_get_length(fds), ==, 1);
	g_variant_get(reply, "(hb)", &handle, &actual_paused);
	g_assert_cmpint(actual_paused, ==, paused);
	g_assert_cmpint(handle, ==, 0);
	fd = g_unix_fd_list_get(fds, handle, &error);
	g_assert_no_error(error);
	g_assert_cmpint(read(fd, &marker, 1), ==, 1);
	g_assert_cmpint(marker, ==, expected);
	close(fd);
	g_variant_unref(reply);
	g_object_unref(fds);
}

static void
take_pipe(GDBusConnection *client, guint32 minor, gboolean paused)
{
	GUnixFDList *fds = NULL;
	GVariant *reply = device_request(client, "TakeDevice", 0, minor, &fds, NULL);
	consume_descriptor(reply, fds, 'T', paused);
}

static void
plain_device(GDBusConnection *client, const char *method, guint32 minor, const char *error)
{
	GUnixFDList *fds = NULL;
	GVariant *reply = device_request(client, method, 0, minor, &fds, error);
	g_assert_null(fds);
	if (reply != NULL)
		g_variant_unref(reply);
}

struct signal_capture {
	GAsyncQueue *queue;
	char *owner;
	GDBusConnection *client;
	guint filter;
};

static GDBusMessage *
capture_signal(GDBusConnection *bus_connection, GDBusMessage *message,
    gboolean incoming, gpointer data)
{
	struct signal_capture *capture = data;
	(void)bus_connection;
	if (incoming && g_dbus_message_get_message_type(message) == G_DBUS_MESSAGE_TYPE_SIGNAL &&
	    g_strcmp0(g_dbus_message_get_sender(message), capture->owner) == 0 &&
	    (g_strcmp0(g_dbus_message_get_interface(message), "org.freedesktop.login1.Session") == 0 ||
	    g_strcmp0(g_dbus_message_get_interface(message), "org.freedesktop.DBus.Properties") == 0))
		g_async_queue_push(capture->queue, g_object_ref(message));
	return (message);
}

static void
free_capture(gpointer data)
{
	struct signal_capture *capture = data;
	g_async_queue_unref(capture->queue);
	g_free(capture->owner);
	g_free(capture);
}

static struct signal_capture *
start_capture(GDBusConnection *client)
{
	struct signal_capture *capture = g_new0(struct signal_capture, 1);
	GVariant *reply = call("org.freedesktop.DBus", "/org/freedesktop/DBus",
	    "org.freedesktop.DBus", "GetNameOwner",
	    g_variant_new("(s)", "org.freedesktop.login1"), "(s)");
	g_variant_get(reply, "(s)", &capture->owner);
	g_variant_unref(reply);
	capture->queue = g_async_queue_new_full(g_object_unref);
	capture->client = client;
	capture->filter = g_dbus_connection_add_filter(client, capture_signal, capture, free_capture);
	return (capture);
}

static void
expect_pause_major(struct signal_capture *capture, guint32 expected_major, const char *kind)
{
	GDBusMessage *message = g_async_queue_timeout_pop(capture->queue, 3000000);
	guint32 major, minor;
	const char *actual;
	g_assert_nonnull(message);
	g_assert_cmpstr(g_dbus_message_get_member(message), ==, "PauseDevice");
	g_assert_null(g_dbus_message_get_unix_fd_list(message));
	g_variant_get(g_dbus_message_get_body(message), "(uu&s)", &major, &minor, &actual);
	g_assert_cmpuint(major, ==, expected_major);
	g_assert_cmpuint(minor, ==, 1);
	g_assert_cmpstr(actual, ==, kind);
	g_object_unref(message);
}

static void
expect_pause(struct signal_capture *capture, const char *kind)
{
	expect_pause_major(capture, 0, kind);
}

static void
expect_resume_major(struct signal_capture *capture, guint32 expected_major)
{
	GDBusMessage *message = g_async_queue_timeout_pop(capture->queue, 3000000);
	GUnixFDList *fds;
	GError *error = NULL;
	guint32 major, minor;
	gint handle, fd;
	char marker = 0;
	g_assert_nonnull(message);
	g_assert_cmpstr(g_dbus_message_get_member(message), ==, "ResumeDevice");
	g_variant_get(g_dbus_message_get_body(message), "(uuh)", &major, &minor, &handle);
	g_assert_cmpuint(major, ==, expected_major); g_assert_cmpuint(minor, ==, 1);
	fds = g_dbus_message_get_unix_fd_list(message);
	g_assert_nonnull(fds); g_assert_cmpint(g_unix_fd_list_get_length(fds), ==, 1);
	g_assert_cmpint(handle, ==, 0);
	fd = g_unix_fd_list_get(fds, handle, &error);
	g_assert_no_error(error);
	g_assert_cmpint(read(fd, &marker, 1), ==, 1);
	g_assert_cmpint(marker, ==, 'R');
	close(fd);
	g_object_unref(message);
}

static void
expect_resume(struct signal_capture *capture)
{
	expect_resume_major(capture, 0);
}

static void
emit_test(const char *name, GVariant *parameters)
{
	GVariant *reply = call(CK, MANAGER, "org.bsd3.Test", name, parameters, "()");
	g_variant_unref(reply);
}

static void
wait_no_devices(void)
{
	unsigned int i;
	guint32 count = 1, acks;
	for (i = 0; i < 100; i++) {
		GVariant *reply = call(CK, MANAGER, "org.bsd3.Test", "GetDeviceCounters", NULL, "(uu)");
		g_variant_get(reply, "(uu)", &count, &acks);
		g_variant_unref(reply);
		if (count == 0)
			return;
		g_usleep(20000);
	}
	g_assert_cmpuint(count, ==, 0);
}

static void
test_device_lifecycle(void)
{
	GDBusConnection *client, *other;
	struct signal_capture *capture, *observer;
	GUnixFDList *fds = NULL;
	if (!peer_pid_available) {
		g_test_skip("Peer PID credentials unavailable on this host"); return;
	}
	mode("control");
	client = client_connection(); other = client_connection();
	capture = start_capture(client); observer = start_capture(other);
	(void)device_request(client, "TakeDevice", 0, 1, &fds, "org.freedesktop.DBus.Error.AccessDenied");
	g_assert_null(fds);
	control(client, "Session6", "TakeControl", FALSE, NULL);
	take_pipe(client, 1, FALSE);
	(void)device_request(client, "TakeDevice", 0, 1, &fds, "org.freedesktop.DBus.Error.InvalidArgs");
	(void)device_request(other, "TakeDevice", 0, 1, &fds, "org.freedesktop.DBus.Error.AccessDenied");
	plain_device(other, "ReleaseDevice", 1, "org.freedesktop.DBus.Error.AccessDenied");
	plain_device(client, "PauseDeviceComplete", 1, "org.freedesktop.DBus.Error.InvalidArgs");
	emit_test("EmitPause", g_variant_new("(uus)", 0U, 1U, "pause"));
	expect_pause(capture, "pause");
	plain_device(client, "PauseDeviceComplete", 1, NULL);
	emit_test("EmitResume", g_variant_new("(uu)", 0U, 1U));
	expect_resume(capture);
	g_assert_null(g_async_queue_timeout_pop(observer->queue, 100000));
	plain_device(client, "ReleaseDevice", 1, NULL);
	plain_device(client, "ReleaseDevice", 1, "org.freedesktop.DBus.Error.InvalidArgs");
	mode("paused"); take_pipe(client, 1, TRUE);
	emit_test("EmitResume", g_variant_new("(uu)", 0U, 1U)); expect_resume(capture);
	emit_test("EmitPause", g_variant_new("(uus)", 0U, 1U, "force")); expect_pause(capture, "force");
	plain_device(client, "PauseDeviceComplete", 1, "org.freedesktop.DBus.Error.InvalidArgs");
	emit_test("EmitResume", g_variant_new("(uu)", 0U, 1U)); expect_resume(capture);
	emit_test("EmitPause", g_variant_new("(uus)", 0U, 1U, "gone")); expect_pause(capture, "gone");
	plain_device(client, "ReleaseDevice", 1, "org.freedesktop.DBus.Error.InvalidArgs");
	wait_no_devices();
	control(client, "Session6", "ReleaseControl", FALSE, NULL);
	g_dbus_connection_remove_filter(client, capture->filter);
	g_dbus_connection_remove_filter(other, observer->filter);
	g_dbus_connection_close_sync(client, NULL, NULL); g_object_unref(client);
	g_dbus_connection_close_sync(other, NULL, NULL); g_object_unref(other);
	mode("normal");
}

static void
test_device_failures(void)
{
	GDBusConnection *client;
	struct signal_capture *capture;
	GUnixFDList *fds = NULL;
	if (!peer_pid_available) {
		g_test_skip("Peer PID credentials unavailable on this host"); return;
	}
	client = client_connection(); mode("control");
	capture = start_capture(client);
	control(client, "Session6", "TakeControl", FALSE, NULL);
	mode("extra-fd");
	(void)device_request(client, "TakeDevice", 0, 1, &fds, "org.freedesktop.DBus.Error.Failed");
	g_assert_null(fds); wait_no_devices();
	mode("control"); take_pipe(client, 1, FALSE);
	mode("device-release-fail");
	plain_device(client, "ReleaseDevice", 1, "org.freedesktop.DBus.Error.Failed");
	wait_no_controllers(); wait_no_devices();
	mode("control"); control(client, "Session6", "TakeControl", FALSE, NULL);
	mode("paused"); take_pipe(client, 1, TRUE);
	mode("extra-resume-fd"); emit_test("EmitResume", g_variant_new("(uu)", 0U, 1U));
	wait_no_controllers(); wait_no_devices();
	g_assert_null(g_async_queue_timeout_pop(capture->queue, 100000));
	mode("control"); control(client, "Session6", "TakeControl", FALSE, NULL);
	take_pipe(client, 1, FALSE);
	g_dbus_connection_remove_filter(client, capture->filter);
	g_dbus_connection_close_sync(client, NULL, NULL); g_object_unref(client);
	wait_no_controllers(); wait_no_devices();
	mode("normal");
}

static void
take_and_release(GDBusConnection *client, guint32 dev_major, guint32 dev_minor)
{
	GUnixFDList *fds = NULL;
	GVariant *reply = device_request(client, "TakeDevice", dev_major, dev_minor,
	    &fds, NULL);
	consume_descriptor(reply, fds, 'T', FALSE);
	fds = NULL;
	reply = device_request(client, "ReleaseDevice", dev_major, dev_minor, &fds, NULL);
	g_assert_null(fds);
	g_variant_unref(reply);
}

static void
test_device_allowlist(void)
{
	GDBusConnection *client;
	GUnixFDList *fds = NULL;
	GVariant *reply;
	guint32 count, acknowledgements;
	const char *denied = "org.freedesktop.DBus.Error.AccessDenied";
	if (!peer_pid_available) {
		g_test_skip("Peer PID credentials unavailable on this host");
		return;
	}
	mode("control");
	client = client_connection();
	control(client, "Session6", "TakeControl", FALSE, NULL);
	/* mem, uinput, devname(3)'s synthetic fallback, disks, VTs, sysmouse. */
	(void)device_request(client, "TakeDevice", 1, 1, &fds, denied);
	(void)device_request(client, "TakeDevice", 2, 5, &fds, denied);
	(void)device_request(client, "TakeDevice", 3, 1, &fds, denied);
	(void)device_request(client, "TakeDevice", 4, 1, &fds, denied);
	(void)device_request(client, "TakeDevice", 4, 2, &fds, denied);
	(void)device_request(client, "TakeDevice", 4, 3, &fds, denied);
	(void)device_request(client, "TakeDevice", 9, 9, &fds, denied);
	g_assert_null(fds);
	reply = call(CK, MANAGER, "org.bsd3.Test", "GetDeviceCounters", NULL, "(uu)");
	g_variant_get(reply, "(uu)", &count, &acknowledgements);
	g_variant_unref(reply);
	g_assert_cmpuint(count, ==, 0);
	take_and_release(client, 2, 1);
	take_and_release(client, 2, 2);
	take_and_release(client, 2, 3);
	take_and_release(client, 2, 4);
	take_and_release(client, 2, 6);
	take_and_release(client, 2, 7);
	control(client, "Session6", "ReleaseControl", FALSE, NULL);
	g_dbus_connection_close_sync(client, NULL, NULL);
	g_object_unref(client);
	wait_no_controllers();
	wait_no_devices();
	mode("normal");
}

static void
test_device_membership(void)
{
	GDBusConnection *client;
	GUnixFDList *fds = NULL;

	if (!peer_pid_available) {
		g_test_skip("Peer PID credentials unavailable on this host");
		return;
	}
	client = client_connection();
	mode("control");
	control(client, "Session6", "TakeControl", FALSE, NULL);
	take_pipe(client, 1, FALSE);
	mode("normal");
	(void)device_request(client, "TakeDevice", 0, 2, &fds,
	    "org.freedesktop.DBus.Error.AccessDenied");
	g_assert_null(fds);
	plain_device(client, "ReleaseDevice", 1, NULL);
	control(client, "Session6", "ReleaseControl", FALSE, NULL);
	wait_no_devices();

	mode("paused");
	control(client, "Session6", "TakeControl", FALSE, NULL);
	take_pipe(client, 1, TRUE);
	mode("no-session");
	emit_test("EmitResume", g_variant_new("(uu)", 0U, 1U));
	wait_no_controllers();
	wait_no_devices();

	mode("control");
	control(client, "Session6", "TakeControl", FALSE, NULL);
	take_pipe(client, 1, FALSE);
	emit_test("EmitPause", g_variant_new("(uus)", 0U, 1U, "pause"));
	emit_test("EmitPause", g_variant_new("(uus)", 0U, 1U, "pause"));
	wait_no_controllers();
	wait_no_devices();

	control(client, "Session6", "TakeControl", FALSE, NULL);
	take_pipe(client, 1, FALSE);
	emit_test("EmitSystemRemoved", NULL);
	wait_no_controllers();
	wait_no_devices();
	g_dbus_connection_close_sync(client, NULL, NULL);
	g_object_unref(client);
	mode("normal");
}

static void
test_device_limit(void)
{
	GDBusConnection *client;
	GUnixFDList *fds = NULL;
	guint32 i;
	if (!peer_pid_available) {
		g_test_skip("Peer PID credentials unavailable on this host"); return;
	}
	mode("control"); client = client_connection();
	control(client, "Session6", "TakeControl", FALSE, NULL);
	for (i = 1; i <= 256; i++)
		take_pipe(client, i, FALSE);
	(void)device_request(client, "TakeDevice", 0, 257, &fds, "org.freedesktop.DBus.Error.LimitsExceeded");
	g_assert_null(fds);
	g_dbus_connection_close_sync(client, NULL, NULL); g_object_unref(client);
	wait_no_controllers(); wait_no_devices();
	mode("normal");
}

static void
ignore_signal(GDBusConnection *connection, const char *sender, const char *path,
    const char *iface, const char *member, GVariant *parameters, gpointer data)
{
	(void)connection; (void)sender; (void)path; (void)iface;
	(void)member; (void)parameters; (void)data;
}

static void
expect_active(struct signal_capture *capture, gboolean expected)
{
	GDBusMessage *message = g_async_queue_timeout_pop(capture->queue, 3000000);
	GVariant *changes, *invalidated;
	const char *iface;
	gboolean active;
	g_assert_nonnull(message);
	g_assert_cmpstr(g_dbus_message_get_member(message), ==, "PropertiesChanged");
	g_variant_get(g_dbus_message_get_body(message), "(&s@a{sv}@as)", &iface, &changes, &invalidated);
	g_assert_cmpstr(iface, ==, "org.freedesktop.login1.Session");
	g_assert_true(g_variant_lookup(changes, "Active", "b", &active));
	g_assert_cmpint(active, ==, expected);
	g_assert_cmpuint(g_variant_n_children(invalidated), ==, 0);
	g_variant_unref(changes); g_variant_unref(invalidated); g_object_unref(message);
}

static void
test_device_active(void)
{
	GDBusConnection *client;
	struct signal_capture *capture;
	GVariant *barrier;
	GError *error = NULL;
	guint subscription;
	if (!peer_pid_available) {
		g_test_skip("Peer PID credentials unavailable on this host"); return;
	}
	mode("control"); client = client_connection(); capture = start_capture(client);
	control(client, "Session6", "TakeControl", FALSE, NULL);
	subscription = g_dbus_connection_signal_subscribe(client, NULL,
	    "org.freedesktop.DBus.Properties", "PropertiesChanged",
	    "/org/freedesktop/login1/session/Session6", NULL, G_DBUS_SIGNAL_FLAGS_NONE,
	    ignore_signal, NULL, NULL);
	/* Establish that the bus has processed AddMatch before the fixture emits. */
	barrier = g_dbus_connection_call_sync(client, "org.freedesktop.DBus",
	    "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetId", NULL,
	    G_VARIANT_TYPE("(s)"), 0, 3000, NULL, &error);
	g_assert_no_error(error); g_variant_unref(barrier);
	emit_test("EmitActive", g_variant_new("(b)", FALSE)); expect_active(capture, FALSE);
	emit_test("EmitActive", g_variant_new("(b)", TRUE)); expect_active(capture, TRUE);
	control(client, "Session6", "ReleaseControl", FALSE, NULL);
	g_dbus_connection_signal_unsubscribe(client, subscription);
	g_dbus_connection_remove_filter(client, capture->filter);
	g_dbus_connection_close_sync(client, NULL, NULL); g_object_unref(client);
	mode("normal");
}

static void
test_seat_names(void)
{
	char *seat = NULL;
	mode("normal");
	g_assert_cmpint(sd_session_get_seat("Session1", &seat), ==, 0);
	g_assert_cmpstr(seat, ==, "seat0"); free(seat); seat = NULL;
	mode("legacy-seat");
	g_assert_cmpint(sd_session_get_seat("Session1", &seat), ==, 0);
	g_assert_cmpstr(seat, ==, "seat0"); free(seat); seat = NULL;
	mode("custom-seat-name");
	g_assert_cmpint(sd_session_get_seat("Session1", &seat), ==, 0);
	g_assert_cmpstr(seat, ==, "seat-lab"); free(seat); seat = NULL;
	mode("no-seat");
	g_assert_cmpint(sd_session_get_seat("Session1", &seat), ==, -ENODATA);
	g_assert_null(seat);
	mode("empty-seat-name");
	g_assert_cmpint(sd_session_get_seat("Session1", &seat), ==, -ENODATA);
	g_assert_null(seat);
	mode("bad-seat-path");
	g_assert_cmpint(sd_session_get_seat("Session1", &seat), ==, -EPROTO);
	g_assert_null(seat);
	mode("unsafe-seat-name");
	g_assert_cmpint(sd_session_get_seat("Session1", &seat), ==, -EPROTO);
	g_assert_null(seat);
	mode("seat-name-error");
	g_assert_cmpint(sd_session_get_seat("Session1", &seat), ==, -EACCES);
	g_assert_null(seat);
	mode("normal");
}

static void
expect_owner_status(const char *pid, int expected)
{
	char *args[] = { "./bsddd", "--check-owner", (char *)pid, NULL };
	char *output = NULL, *errors = NULL;
	GError *error = NULL;
	int status;
	g_assert_true(g_spawn_sync(NULL, args, NULL, 0, NULL, NULL,
	    &output, &errors, &status, &error));
	g_assert_no_error(error);
	g_assert_true(WIFEXITED(status));
	g_assert_cmpint(WEXITSTATUS(status), ==, expected);
	g_free(output);
	g_free(errors);
}

static void
test_owner_arguments(void)
{
	const char *bad[] = { "", "0", "-1", "+1", "1x", " 1", "4294967295",
	    "18446744073709551616", NULL };
	for (int i = 0; bad[i] != NULL; i++)
		expect_owner_status(bad[i], 64);
}

static void
test_owner_readiness(void)
{
	GVariant *reply;
	guint32 pid;
	char *text;
	if (!peer_pid_available) {
		g_test_skip("Host cannot provide the owner process ID");
		return;
	}
	reply = call("org.freedesktop.DBus", "/org/freedesktop/DBus",
	    "org.freedesktop.DBus", "GetConnectionUnixProcessID",
	    g_variant_new("(s)", "org.freedesktop.login1"), "(u)");
	g_variant_get(reply, "(u)", &pid);
	g_variant_unref(reply);
	text = g_strdup_printf("%u", pid);
	expect_owner_status(text, 0);
	g_free(text);
	/* The test client is alive but does not own the service's bus name. */
	text = g_strdup_printf("%u", (guint32)getpid());
	expect_owner_status(text, 1);
	g_free(text);
}

static void
test_session_seat(void)
{
	const char *modes[] = { "normal", "legacy-seat", "custom-seat-name",
	    "underscore-seat-name", "numeric-seat-name", "no-seat" };
	const char *names[] = { "seat0", "seat0", "seat-lab", "seat_lab", "1seat", "" };
	const char *paths[] = { "/org/freedesktop/login1/seat/seat0",
	    "/org/freedesktop/login1/seat/seat0", "/org/freedesktop/login1/seat/seat_2dlab",
	    "/org/freedesktop/login1/seat/seat_5flab", "/org/freedesktop/login1/seat/_31seat", "/" };
	for (guint i = 0; i < G_N_ELEMENTS(modes); i++) {
		GVariant *reply, *dict, *seat;
		const char *name, *path;
		mode(modes[i]);
		/* Mutter49 creates its launcher from the Session.GetAll Seat tuple. */
		reply = call("org.freedesktop.login1", "/org/freedesktop/login1/session/Session1",
		    "org.freedesktop.DBus.Properties", "GetAll",
		    g_variant_new("(s)", "org.freedesktop.login1.Session"), "(a{sv})");
		g_variant_get(reply, "(@a{sv})", &dict);
		seat = g_variant_lookup_value(dict, "Seat", G_VARIANT_TYPE("(so)"));
		g_assert_nonnull(seat);
		g_variant_get(seat, "(&s&o)", &name, &path);
		g_assert_cmpstr(name, ==, names[i]); g_assert_cmpstr(path, ==, paths[i]);
		if (*name) {
			GVariant *id = call("org.freedesktop.login1", path,
			    "org.freedesktop.DBus.Properties", "Get",
			    g_variant_new("(ss)", "org.freedesktop.login1.Seat", "Id"), "(v)");
			GVariant *value;
			g_variant_get(id, "(v)", &value);
			g_assert_cmpstr(g_variant_get_string(value, NULL), ==, name);
			g_variant_unref(value); g_variant_unref(id);
		}
		g_variant_unref(seat); g_variant_unref(dict); g_variant_unref(reply);
	}
	const char *invalid[] = { "bad-seat-path", "unsafe-seat-name", "bad-seat-list",
	    "seat-missing-inventory", "seat-query-error" };
	for (guint i = 0; i < G_N_ELEMENTS(invalid); i++) {
		GError *error = NULL;
		mode(invalid[i]);
		GVariant *reply = g_dbus_connection_call_sync(bus, "org.freedesktop.login1",
		    "/org/freedesktop/login1/session/Session1", "org.freedesktop.DBus.Properties",
		    "Get", g_variant_new("(ss)", "org.freedesktop.login1.Session", "Seat"),
		    G_VARIANT_TYPE("(v)"), 0, 5000, NULL, &error);
		g_assert_null(reply); g_assert_nonnull(error); g_clear_error(&error);
	}
	mode("normal");
}

static void
test_seat_inventory(void)
{
	mode("empty"); /* No sessions must not hide a real seat from SDDM. */
	GVariant *reply = call("org.freedesktop.login1", "/org/freedesktop/login1",
	    "org.freedesktop.login1.Manager", "ListSeats", NULL, "(a(so))");
	GVariant *seats = g_variant_get_child_value(reply, 0);
	g_assert_cmpuint(g_variant_n_children(seats), ==, 1);
	const char *name, *path;
	g_variant_get_child(seats, 0, "(&s&o)", &name, &path);
	g_assert_cmpstr(name, ==, "seat0");
	g_assert_cmpstr(path, ==, "/org/freedesktop/login1/seat/seat0");
	g_variant_unref(seats); g_variant_unref(reply);
	mode("custom-seat-name");
	reply = call("org.freedesktop.login1", "/org/freedesktop/login1",
	    "org.freedesktop.login1.Manager", "GetSeat", g_variant_new("(s)", "seat-lab"), "(o)");
	g_variant_get(reply, "(&o)", &path);
	g_assert_cmpstr(path, ==, "/org/freedesktop/login1/seat/seat_2dlab");
	g_variant_unref(reply);
	for (unsigned i = 0; i < 2; i++) {
		mode(i == 0 ? "normal" : "no-capabilities");
		const char *properties[] = { "CanTTY", "CanGraphical" };
		for (unsigned j = 0; j < G_N_ELEMENTS(properties); j++) {
			reply = call("org.freedesktop.login1", "/org/freedesktop/login1/seat/seat0",
			    "org.freedesktop.DBus.Properties", "Get",
			    g_variant_new("(ss)", "org.freedesktop.login1.Seat", properties[j]), "(v)");
			GVariant *value; g_variant_get(reply, "(v)", &value);
			g_assert_cmpint(g_variant_get_boolean(value), ==, i == 0);
			g_variant_unref(value); g_variant_unref(reply);
		}
	}
	mode("capability-error");
	GError *error = NULL;
	reply = g_dbus_connection_call_sync(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1/seat/seat0", "org.freedesktop.DBus.Properties", "Get",
	    g_variant_new("(ss)", "org.freedesktop.login1.Seat", "CanGraphical"),
	    G_VARIANT_TYPE("(v)"), 0, 5000, NULL, &error);
	g_assert_null(reply); g_assert_nonnull(error); g_clear_error(&error);
	mode("bad-seat-list");
	reply = g_dbus_connection_call_sync(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1", "org.freedesktop.login1.Manager", "ListSeats",
	    NULL, G_VARIANT_TYPE("(a(so))"), 0, 5000, NULL, &error);
	g_assert_null(reply); g_assert_nonnull(error); g_clear_error(&error);
	mode("normal");
}

static void
test_seat_objects(void)
{
	const char *modes[] = { "normal", "legacy-seat", "custom-seat-name",
	    "underscore-seat-name", "numeric-seat-name", "no-seat", NULL };
	const char *names[] = { "seat0", "seat0", "seat_2dlab", "seat_5flab", "_31seat", NULL };
	for (unsigned i = 0; modes[i] != NULL; i++) {
		GVariant *reply;
		GDBusNodeInfo *info;
		GError *error = NULL;
		const char *xml;
		mode(modes[i]);
		reply = call("org.freedesktop.login1", "/org/freedesktop/login1/seat",
		    "org.freedesktop.DBus.Introspectable", "Introspect", NULL, "(s)");
		g_variant_get(reply, "(&s)", &xml);
		info = g_dbus_node_info_new_for_xml(xml, &error);
		g_assert_no_error(error);
		if (names[i] == NULL)
			g_assert_true(info->nodes == NULL || info->nodes[0] == NULL);
		else {
			g_assert_nonnull(info->nodes);
			g_assert_nonnull(info->nodes[0]);
			g_assert_cmpstr(info->nodes[0]->path, ==, names[i]);
			g_assert_null(info->nodes[1]); /* De-duplicate seats shared by sessions. */
		}
		g_dbus_node_info_unref(info);
		g_variant_unref(reply);
	}
	mode("normal");
}

static void
switch_vt(GDBusConnection *client, const char *seat, guint32 vt, const char *expected)
{
	GError *error = NULL;
	char *path = g_strconcat("/org/freedesktop/login1/seat/", seat, NULL);
	GVariant *reply = g_dbus_connection_call_sync(client, "org.freedesktop.login1",
	    path, "org.freedesktop.login1.Seat", "SwitchTo", g_variant_new("(u)", vt),
	    G_VARIANT_TYPE("()"), 0, 3000, NULL, &error);
	g_free(path);
	if (expected == NULL) {
		g_assert_no_error(error);
		g_assert_nonnull(reply);
		g_variant_unref(reply);
	} else {
		char *remote;
		g_assert_null(reply);
		g_assert_nonnull(error);
		remote = g_dbus_error_get_remote_error(error);
		if (g_strcmp0(remote, expected) != 0)
			g_test_message("Seat switch error: %s", error->message);
		g_assert_cmpstr(remote, ==, expected);
		g_free(remote);
		g_error_free(error);
	}
}

static void
test_seat_switch(void)
{
	const char *denied = "org.freedesktop.DBus.Error.AccessDenied";
	GDBusConnection *first, *second;
	GVariant *reply;
	guint32 before, after, vt;

	if (!peer_pid_available) {
		g_test_skip("Host cannot authenticate controller PIDs");
		return;
	}
	first = client_connection();
	second = client_connection();
	mode("control");
	switch_vt(first, "seat0", 2, denied);
	control(first, "Session6", "TakeControl", FALSE, NULL);
	reply = call(CK, MANAGER, "org.bsd3.Test", "GetSwitchCounters", NULL, "(uu)");
	g_variant_get(reply, "(uu)", &before, &vt);
	g_variant_unref(reply);
	switch_vt(second, "seat0", 2, denied);
	switch_vt(first, "seat1", 2, denied);
	switch_vt(first, "seat0", 0, "org.freedesktop.DBus.Error.InvalidArgs");
	reply = call(CK, MANAGER, "org.bsd3.Test", "EmitActive", g_variant_new("(b)", FALSE), "()");
	g_variant_unref(reply);
	switch_vt(first, "seat0", 2, denied);
	reply = call(CK, MANAGER, "org.bsd3.Test", "EmitActive", g_variant_new("(b)", TRUE), "()");
	g_variant_unref(reply);
	mode("normal"); /* Original PID no longer belongs to controlled Session6. */
	switch_vt(first, "seat0", 2, denied);
	mode("no-seat");
	switch_vt(first, "seat0", 2, denied);
	mode("bad-seat-path");
	switch_vt(first, "seat0", 2, denied);
	mode("seat-missing-inventory");
	switch_vt(first, "seat0", 2, denied);
	mode("ambiguous-seat");
	switch_vt(first, "seat0", 2, denied);
	mode("control");
	reply = call(CK, MANAGER, "org.bsd3.Test", "GetSwitchCounters", NULL, "(uu)");
	g_variant_get(reply, "(uu)", &after, &vt);
	g_assert_cmpuint(after, ==, before); /* Every denial stayed at the boundary. */
	g_variant_unref(reply);
	switch_vt(first, "seat0", 2, NULL);
	mode("legacy-seat"); /* Seat1 object still has canonical name seat0. */
	switch_vt(first, "seat0", 3, NULL);
	mode("custom-seat-name");
	switch_vt(first, "seat0", 4, denied);
	switch_vt(first, "seat_2dlab", 4, NULL);
	mode("switch-fail");
	switch_vt(first, "seat0", 5, "org.freedesktop.DBus.Error.Failed");
	reply = call(CK, MANAGER, "org.bsd3.Test", "GetSwitchCounters", NULL, "(uu)");
	g_variant_get(reply, "(uu)", &after, &vt);
	g_assert_cmpuint(after, ==, before + 4);
	g_assert_cmpuint(vt, ==, 5);
	g_variant_unref(reply);
	mode("control");
	control(first, "Session6", "ReleaseControl", FALSE, NULL);
	switch_vt(first, "seat0", 2, denied);
	g_dbus_connection_close_sync(first, NULL, NULL);
	g_dbus_connection_close_sync(second, NULL, NULL);
	g_object_unref(first);
	g_object_unref(second);
	wait_no_controllers();
	mode("normal");
}

static struct bsd3_power_facts
allowed_facts(void)
{
	struct bsd3_power_facts facts = {
		.credentials_ok = TRUE,
		.uid = 1000,
		.daemon_bus = FALSE,
		.session = 1,
		.owned = 1,
		.active = 1,
		.local = 1,
		.grouped = 1,
		.polkit = 1
	};
	return (facts);
}

static void
test_power_decision(void)
{
	struct bsd3_power_facts facts;

	facts = allowed_facts();
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_ALLOW);
	facts = allowed_facts();
	facts.uid = 0;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
	facts = allowed_facts();
	facts.uid = 0;
	facts.polkit = -1;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
	facts = allowed_facts();
	facts.daemon_bus = TRUE;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
	facts = allowed_facts();
	facts.credentials_ok = FALSE;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_UNAVAILABLE);
	g_assert_cmpint(bsd3_power_decide(NULL), ==, BSD3_POWER_UNAVAILABLE);
	facts = allowed_facts();
	facts.session = 0;
	facts.grouped = -1;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
	facts = allowed_facts();
	facts.session = -1;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_UNAVAILABLE);
	facts = allowed_facts();
	facts.owned = 0;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
	facts = allowed_facts();
	facts.active = 0;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
	facts = allowed_facts();
	facts.local = 0;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
	facts = allowed_facts();
	facts.local = -1;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_UNAVAILABLE);
	facts = allowed_facts();
	facts.grouped = 0;
	facts.polkit = -1;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
	facts = allowed_facts();
	facts.grouped = -1;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_UNAVAILABLE);
	facts = allowed_facts();
	facts.polkit = 0;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
	facts = allowed_facts();
	facts.polkit = -1;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_UNAVAILABLE);
	facts = allowed_facts();
	facts.polkit = 2;
	g_assert_cmpint(bsd3_power_decide(&facts), ==, BSD3_POWER_DENY);
}

static guint power_sleep_signals, power_shutdown_signals;

static void
on_power_sleep(GDBusConnection *connection, const char *sender, const char *path,
    const char *iface, const char *name, GVariant *args, gpointer data)
{
	(void)connection; (void)sender; (void)path; (void)iface; (void)data;
	guint *count = strcmp(name, "PrepareForSleep") == 0 ?
	    &power_sleep_signals : &power_shutdown_signals;
	gboolean entering;
	g_variant_get(args, "(b)", &entering);
	g_assert_cmpint(entering, ==, *count % 2 == 0);
	(*count)++;
}

static void
write_power_group(const char *name)
{
	const char *path = g_getenv("BSD3_POWER_GROUP_FILE");
	char *tmp, *text;
	g_assert_nonnull(path);
	tmp = g_strconcat(path, ".tmp", NULL);
	text = g_strdup_printf("power_group=\"%s\"\n", name);
	g_assert_true(g_file_set_contents(tmp, text, -1, NULL));
	g_assert_cmpint(rename(tmp, path), ==, 0);
	g_free(tmp);
	g_free(text);
}

static gboolean
power_group_name_ok(const char *name)
{
	size_t i, n;
	if (name == NULL)
		return (FALSE);
	n = strlen(name);
	if (n == 0 || n > 32)
		return (FALSE);
	for (i = 0; i < n; i++) {
		char c = name[i];
		if (!g_ascii_isalnum(c) && c != '_' && c != '-' && c != '.')
			return (FALSE);
	}
	return (TRUE);
}

/* A group the caller belongs to besides the primary gid. Membership has to
 * come from getgrouplist(), not from pw_gid alone. */
static char *
supplementary_group(gid_t primary)
{
	struct passwd *pw = getpwuid(getuid());
	gid_t groups[64];
	char *user;
	int used = 64, rc, i;

	g_assert_nonnull(pw);
	g_assert_nonnull(pw->pw_name);
	user = g_strdup(pw->pw_name);
	rc = getgrouplist(user, pw->pw_gid, groups, &used);
	g_assert_cmpint(rc, >=, 0);
	if (rc > 0)
		used = rc;
	g_free(user);
	for (i = 0; i < used; i++) {
		struct group *gr;
		char *name;
		if (groups[i] == primary)
			continue;
		gr = getgrgid(groups[i]);
		if (gr == NULL || !power_group_name_ok(gr->gr_name))
			continue;
		name = g_strdup(gr->gr_name);
		return (name);
	}
	return (NULL);
}

static char *
foreign_group(void)
{
	static const char *candidates[] = {
		"operator", "wheel", "nogroup", "nobody", "daemon", "bin", "sys", NULL
	};
	struct passwd *pw = getpwuid(getuid());
	gid_t groups[64], primary;
	char *user;
	int used = 64, rc, i;
	const char **candidate;

	g_assert_nonnull(pw);
	g_assert_nonnull(pw->pw_name);
	user = g_strdup(pw->pw_name);
	primary = pw->pw_gid;
	rc = getgrouplist(user, primary, groups, &used);
	g_assert_cmpint(rc, >=, 0);
	if (rc > 0)
		used = rc;
	for (candidate = candidates; *candidate != NULL; candidate++) {
		struct group *gr = getgrnam(*candidate);
		gboolean member = FALSE;
		if (gr == NULL)
			continue;
		for (i = 0; i < used; i++) {
			if (groups[i] == gr->gr_gid)
				member = TRUE;
		}
		if (!member) {
			char *name = g_strdup(gr->gr_name);
			g_free(user);
			return (name);
		}
	}
	g_free(user);
	return (NULL);
}

struct power_snap {
	guint queries, actions, inhibits, polkit, sleep;
};

static guint
inhibit_count(void)
{
	GVariant *r = call(CK, MANAGER, "org.bsd3.Test", "GetSystemCounters",
	    NULL, "(uuubbs)");
	guint idle, inhibits, closed;
	gboolean held, hint;
	const char *what;
	g_variant_get(r, "(uuubb&s)", &idle, &inhibits, &closed, &held, &hint, &what);
	(void)idle; (void)closed; (void)held; (void)hint; (void)what;
	g_variant_unref(r);
	return (inhibits);
}

static void
power_snap(struct power_snap *snap)
{
	GVariant *r = call(CK, MANAGER, "org.bsd3.Test", "GetPowerCounters",
	    NULL, "(uubs)");
	gboolean interactive;
	const char *last;
	guint flags;
	g_variant_get(r, "(uub&s)", &snap->queries, &snap->actions, &interactive, &last);
	(void)interactive; (void)last;
	g_variant_unref(r);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetPolkit", NULL, "(usssu)");
	g_variant_get(r, "(u&s&s&su)", &snap->polkit, &last, &last, &last, &flags);
	(void)last; (void)flags;
	g_variant_unref(r);
	snap->inhibits = inhibit_count();
	snap->sleep = power_sleep_signals;
}

static void
assert_backend_idle(const struct power_snap *before, gboolean polkit_idle)
{
	struct power_snap now;
	while (g_main_context_iteration(NULL, FALSE))
		continue;
	power_snap(&now);
	g_assert_cmpuint(now.queries, ==, before->queries);
	g_assert_cmpuint(now.actions, ==, before->actions);
	g_assert_cmpuint(now.inhibits, ==, before->inhibits);
	g_assert_cmpuint(now.sleep, ==, before->sleep);
	if (polkit_idle)
		g_assert_cmpuint(now.polkit, ==, before->polkit);
}

static void
expect_can(const char *method, const char *value, const char *fragment)
{
	GError *error = NULL;
	GVariant *r = g_dbus_connection_call_sync(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1", "org.freedesktop.login1.Manager", method,
	    NULL, value == NULL ? NULL : G_VARIANT_TYPE("(s)"), 0, 3000, NULL, &error);
	if (value != NULL) {
		const char *got;
		g_assert_no_error(error);
		g_assert_nonnull(r);
		g_variant_get(r, "(&s)", &got);
		g_assert_cmpstr(got, ==, value);
		g_variant_unref(r);
		return;
	}
	g_assert_null(r);
	g_assert_error(error, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED);
	g_assert_nonnull(strstr(error->message, fragment));
	g_clear_error(&error);
}

static void
expect_denied_action(const char *method, const char *fragment)
{
	GError *error = NULL;
	GVariant *args = strcmp(method, "Inhibit") == 0 ?
	    g_variant_new("(ssss)", "sleep", "test", "denied", "block") :
	    g_variant_new("(b)", TRUE);
	GVariant *r = g_dbus_connection_call_sync(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1", "org.freedesktop.login1.Manager", method,
	    args, NULL, 0, 3000, NULL, &error);
	g_assert_null(r);
	g_assert_error(error, G_DBUS_ERROR, G_DBUS_ERROR_ACCESS_DENIED);
	g_assert_nonnull(strstr(error->message, fragment));
	g_clear_error(&error);
}

static void
held_action_done(GObject *source, GAsyncResult *result, gpointer data)
{
	GError *error = NULL;
	GVariant *reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source),
	    result, &error);
	g_assert_no_error(error);
	g_assert_nonnull(reply);
	g_variant_unref(reply);
	*(gboolean *)data = TRUE;
}

static void
test_power_authorization(void)
{
	struct power_snap before;
	struct group *primary_gr;
	char *primary, *foreign, *owner = NULL, *seen_subject = NULL;
	GVariant *r;
	GError *error = NULL;
	GUnixFDList *fds = NULL;
	const char *kind, *subject, *action, *result;
	guint calls, flags, watch, shutdown_watch;
	int handle, fd;
	gint64 end;

	if (!peer_pid_available) {
		g_test_skip("Host D-Bus cannot report peer credentials");
		return;
	}
	if (getuid() == 0) {
		mode("local");
		power_snap(&before);
		expect_can("CanSuspend", "no", NULL);
		expect_denied_action("Reboot", "Permission denied");
		assert_backend_idle(&before, TRUE);
		return;
	}
	primary_gr = getgrgid(getgid());
	g_assert_nonnull(primary_gr);
	g_assert_nonnull(primary_gr->gr_name);
	primary = g_strdup(primary_gr->gr_name);
	foreign = foreign_group();
	g_assert_nonnull(foreign);
	write_power_group(primary);
	power_sleep_signals = 0;
	watch = g_dbus_connection_signal_subscribe(bus, "org.freedesktop.login1",
	    "org.freedesktop.login1.Manager", "PrepareForSleep",
	    "/org/freedesktop/login1", NULL, G_DBUS_SIGNAL_FLAGS_NONE,
	    on_power_sleep, NULL, NULL);

	shutdown_watch = g_dbus_connection_signal_subscribe(bus, "org.freedesktop.login1",
	    "org.freedesktop.login1.Manager", "PrepareForShutdown",
	    "/org/freedesktop/login1", NULL, G_DBUS_SIGNAL_FLAGS_NONE,
	    on_power_sleep, NULL, NULL);

	mode("no-session");
	power_snap(&before);
	expect_can("CanSuspend", "no", NULL);
	expect_can("CanPowerOff", "no", NULL);
	expect_can("CanSuspendThenHibernate", "no", NULL);
	expect_denied_action("PowerOff", "Permission denied");
	expect_denied_action("Reboot", "Permission denied");
	expect_denied_action("Suspend", "Permission denied");
	expect_denied_action("Inhibit", "Permission denied");
	assert_backend_idle(&before, TRUE);

	mode("inactive");
	power_snap(&before);
	expect_can("CanSuspend", "no", NULL);
	expect_denied_action("Hibernate", "Permission denied");
	assert_backend_idle(&before, TRUE);

	mode("remote");
	power_snap(&before);
	expect_can("CanReboot", "no", NULL);
	expect_denied_action("HybridSleep", "Permission denied");
	assert_backend_idle(&before, TRUE);

	mode("uid-mismatch");
	power_snap(&before);
	expect_can("CanHibernate", "no", NULL);
	expect_denied_action("PowerOff", "Permission denied");
	assert_backend_idle(&before, TRUE);

	mode("power-na");
	write_power_group(foreign);
	power_snap(&before);
	expect_can("CanSuspend", "no", NULL);
	expect_can("CanSuspendThenHibernate", "no", NULL);
	expect_denied_action("PowerOff", "Permission denied");
	expect_denied_action("Inhibit", "Permission denied");
	assert_backend_idle(&before, TRUE);

	write_power_group(primary);
	mode("local");
	power_snap(&before);
	mode("polkit-down");
	expect_can("CanSuspend", NULL, "unavailable");
	expect_denied_action("PowerOff", "unavailable");
	expect_denied_action("Inhibit", "unavailable");
	assert_backend_idle(&before, TRUE);

	mode("polkit-error");
	power_snap(&before);
	expect_can("CanPowerOff", NULL, "unavailable");
	expect_denied_action("Reboot", "unavailable");
	assert_backend_idle(&before, FALSE);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetPolkit", NULL, "(usssu)");
	g_variant_get(r, "(u&s&s&su)", &calls, &kind, &subject, &action, &flags);
	g_assert_cmpuint(calls, ==, before.polkit + 2);
	g_assert_cmpstr(kind, ==, "system-bus-name");
	g_assert_cmpstr(subject, ==, g_dbus_connection_get_unique_name(bus));
	g_assert_cmpuint(flags, ==, 0);
	g_variant_unref(r);

	mode("polkit-challenge");
	power_snap(&before);
	expect_can("CanSuspend", "no", NULL);
	expect_denied_action("Suspend", "Permission denied");
	assert_backend_idle(&before, FALSE);

	mode("polkit-no");
	power_snap(&before);
	expect_can("CanHybridSleep", "no", NULL);
	expect_denied_action("HybridSleep", "Permission denied");
	assert_backend_idle(&before, FALSE);

	write_power_group("not a valid group");
	mode("local");
	power_snap(&before);
	expect_can("CanSuspend", NULL, "unavailable");
	expect_denied_action("PowerOff", "unavailable");
	assert_backend_idle(&before, TRUE);
	write_power_group(primary);

	mode("local");
	r = call(CK, MANAGER, "org.bsd3.Test", "GetPolkit", NULL, "(usssu)");
	g_variant_get(r, "(u&s&s&su)", &calls, &kind, &subject, &action, &flags);
	g_variant_unref(r);
	r = call("org.freedesktop.login1", "/org/freedesktop/login1",
	    "org.freedesktop.login1.Manager", "CanSuspend", NULL, "(s)");
	g_variant_get(r, "(&s)", &result);
	g_assert_cmpstr(result, ==, "yes");
	g_variant_unref(r);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetPolkit", NULL, "(usssu)");
	g_variant_get(r, "(u&s&s&su)", &calls, &kind, &subject, &action, &flags);
	g_assert_cmpstr(kind, ==, "system-bus-name");
	g_assert_cmpstr(subject, ==, g_dbus_connection_get_unique_name(bus));
	g_assert_cmpstr(action, ==, "org.freedesktop.login1.suspend");
	g_assert_cmpuint(flags, ==, 0);
	seen_subject = g_strdup(subject);
	g_variant_unref(r);
	r = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
	    "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetNameOwner",
	    g_variant_new("(s)", "org.freedesktop.login1"), G_VARIANT_TYPE("(s)"),
	    0, 3000, NULL, &error);
	g_assert_no_error(error);
	g_variant_get(r, "(s)", &owner);
	g_assert_cmpstr(seen_subject, !=, owner);
	g_variant_unref(r);
	g_free(owner);
	mode("power-na");
	expect_can("CanHibernate", "na", NULL);
	expect_can("CanSuspendThenHibernate", "na", NULL);
	mode("power-challenge");
	expect_can("CanSuspend", "no", NULL);
	mode("local");
	power_sleep_signals = 0;
	r = call("org.freedesktop.login1", "/org/freedesktop/login1",
	    "org.freedesktop.login1.Manager", "Suspend", g_variant_new("(b)", TRUE), "()");
	g_variant_unref(r);
	end = g_get_monotonic_time() + 3000000;
	while (power_sleep_signals < 2 && g_get_monotonic_time() < end) {
		while (g_main_context_iteration(NULL, FALSE))
			continue;
		g_usleep(1000);
	}
	g_assert_cmpuint(power_sleep_signals, ==, 2);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetPowerCounters", NULL, "(uubs)");
	{
		guint queries, actions;
		gboolean interactive;
		const char *last;
		g_variant_get(r, "(uub&s)", &queries, &actions, &interactive, &last);
		g_assert_cmpuint(actions, >=, 1);
		g_assert_true(interactive);
		g_assert_cmpstr(last, ==, "Suspend");
		g_variant_unref(r);
	}
	r = call("org.freedesktop.login1", "/org/freedesktop/login1",
	    "org.freedesktop.login1.Manager", "PowerOff", g_variant_new("(b)", FALSE), "()");
	g_variant_unref(r);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetPowerCounters", NULL, "(uubs)");
	{
		guint queries, actions;
		gboolean interactive;
		const char *last;
		g_variant_get(r, "(uub&s)", &queries, &actions, &interactive, &last);
		g_assert_false(interactive);
		g_assert_cmpstr(last, ==, "PowerOff");
		g_variant_unref(r);
	}
	end = g_get_monotonic_time() + 3000000;
	while (power_shutdown_signals < 2 && g_get_monotonic_time() < end) {
		while (g_main_context_iteration(NULL, FALSE))
			continue;
		g_usleep(1000);
	}
	g_assert_cmpuint(power_shutdown_signals, ==, 2);
	g_assert_cmpuint(power_sleep_signals, ==, 2);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetPolkit", NULL, "(usssu)");
	g_variant_get(r, "(u&s&s&su)", &calls, &kind, &subject, &action, &flags);
	g_assert_cmpstr(action, ==, "org.freedesktop.login1.power-off");
	g_assert_cmpstr(subject, ==, g_dbus_connection_get_unique_name(bus));
	g_assert_cmpuint(flags, ==, 0);
	g_variant_unref(r);
	r = g_dbus_connection_call_with_unix_fd_list_sync(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1", "org.freedesktop.login1.Manager", "Inhibit",
	    g_variant_new("(ssss)", "sleep", "gsd-power", "idle", "delay"),
	    G_VARIANT_TYPE("(h)"), 0, 3000, NULL, &fds, NULL, &error);
	g_assert_no_error(error);
	g_variant_get(r, "(h)", &handle);
	g_assert_nonnull(fds);
	fd = g_unix_fd_list_get(fds, handle, &error);
	g_assert_no_error(error);
	g_assert_cmpint(fd, >=, 0);
	close(fd);
	g_variant_unref(r);
	g_object_unref(fds);
	r = call(CK, MANAGER, "org.bsd3.Test", "GetPolkit", NULL, "(usssu)");
	g_variant_get(r, "(u&s&s&su)", &calls, &kind, &subject, &action, &flags);
	g_assert_cmpstr(action, ==, "org.freedesktop.login1.inhibit");
	g_variant_unref(r);

	char *extra = supplementary_group(getgid());
	if (extra != NULL) {
		struct power_snap extra_before, extra_now;
		g_assert_cmpstr(extra, !=, primary);
		write_power_group(extra);
		mode("local");
		power_snap(&extra_before);
		expect_can("CanReboot", "yes", NULL);
		power_snap(&extra_now);
		g_assert_cmpuint(extra_now.queries, ==, extra_before.queries + 1);
		g_assert_cmpuint(extra_now.actions, ==, extra_before.actions);
		g_assert_cmpuint(extra_now.polkit, ==, extra_before.polkit + 1);
		g_free(extra);
	}

	write_power_group(primary);
	mode("local");
	while (g_main_context_iteration(NULL, FALSE))
		continue;
	power_snap(&before);
	r = g_dbus_connection_call_sync(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1", "org.freedesktop.login1.Manager",
	    "CanTeleport", NULL, NULL, 0, 3000, NULL, &error);
	g_assert_null(r);
	g_assert_error(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD);
	g_clear_error(&error);
	r = g_dbus_connection_call_sync(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1", "org.freedesktop.login1.Manager",
	    "PowerCycle", g_variant_new("(b)", TRUE), NULL, 0, 3000, NULL, &error);
	g_assert_null(r);
	g_assert_error(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD);
	g_clear_error(&error);
	assert_backend_idle(&before, TRUE);

	/* ConsoleKit holds the action reply until a later capability query. */
	mode("power-held");
	power_snap(&before);
	gboolean done = FALSE;
	g_dbus_connection_call(bus, "org.freedesktop.login1", "/org/freedesktop/login1",
	    "org.freedesktop.login1.Manager", "Reboot", g_variant_new("(b)", FALSE),
	    G_VARIANT_TYPE("()"), 0, 3000, NULL, held_action_done, &done);
	struct power_snap now;
	end = g_get_monotonic_time() + 3000000;
	do {
		power_snap(&now);
		if (now.actions != before.actions)
			break;
		g_usleep(1000);
	} while (g_get_monotonic_time() < end);
	g_assert_cmpuint(now.actions, ==, before.actions + 1);
	expect_can("CanReboot", "yes", NULL);
	while (!done)
		g_main_context_iteration(NULL, TRUE);
	g_assert_cmpuint(power_sleep_signals, ==, 2);
	g_assert_cmpuint(power_shutdown_signals, ==, 2);

	mode("power-fail");
	r = g_dbus_connection_call_sync(bus, "org.freedesktop.login1",
	    "/org/freedesktop/login1", "org.freedesktop.login1.Manager", "Reboot",
	    g_variant_new("(b)", TRUE), NULL, 0, 3000, NULL, &error);
	g_assert_null(r);
	g_assert_nonnull(error);
	g_assert_cmpstr(strstr(error->message, "Permission denied") == NULL ? "backend" : "auth",
	    ==, "backend");
	g_clear_error(&error);

	write_power_group(primary);
	mode("normal");
	g_dbus_connection_signal_unsubscribe(bus, watch);
	g_dbus_connection_signal_unsubscribe(bus, shutdown_watch);
	g_free(seen_subject);
	g_free(primary);
	g_free(foreign);
}

/* Wait for asynchronous controller teardown without assuming callback order. */
static void
seatd_reacquire(GDBusConnection *client)
{
	for (int i = 0; i < 100; i++) {
		GError *error = NULL;
		GVariant *reply = g_dbus_connection_call_sync(client,
		    "org.freedesktop.login1", "/org/freedesktop/login1/session/Session6",
		    "org.freedesktop.login1.Session", "TakeControl", g_variant_new("(b)", FALSE),
		    G_VARIANT_TYPE("()"), 0, 3000, NULL, &error);
		if (reply) {
			g_variant_unref(reply);
			return;
		}
		g_autofree char *remote = g_dbus_error_get_remote_error(error);
		g_assert_cmpstr(remote, ==, "org.freedesktop.login1.SessionBusy");
		g_error_free(error);
		g_usleep(20000);
	}
	g_error("Controller was never released");
}

static void
test_seatd(void)
{
	const char *denied = "org.freedesktop.DBus.Error.AccessDenied";
	const char *failed = "org.freedesktop.DBus.Error.Failed";
	GDBusConnection *client = client_connection(), *other = client_connection();
	struct signal_capture *capture = start_capture(client);
	struct signal_capture *observer = start_capture(other);
	GUnixFDList *fds = NULL;
	GVariant *r;
	guint takes, releases, active;

	mode("control"); /* Session6 has no VT. */
	control(client, "Session6", "TakeControl", FALSE, failed);
	mode("wrong-vt");
	control(client, "Session6", "TakeControl", FALSE, failed);
	mode("seatd");
	emit_test("EmitActive", g_variant_new("(b)", FALSE));
	control(client, "Session6", "TakeControl", FALSE, failed);
	emit_test("EmitActive", g_variant_new("(b)", TRUE));
	control(client, "Session6", "TakeControl", FALSE, NULL);
	control(other, "Session6", "TakeControl", FALSE,
	    "org.freedesktop.login1.SessionBusy");
	r = call(CK, MANAGER, "org.bsd3.Test", "GetCounters", NULL, "(uuu)");
	g_variant_get(r, "(uuu)", &takes, &releases, &active);
	g_assert_cmpuint(takes, ==, 0);
	g_assert_cmpuint(active, ==, 0);
	g_variant_unref(r);
	(void)device_request(other, "TakeDevice", 0, 1, &fds, denied);
	(void)device_request(client, "TakeDevice", 1, 1, &fds, denied);
	take_pipe(client, 1, FALSE);
	switch_vt(other, "seat0", 2, denied);
	switch_vt(client, "seat0", 2, NULL);
	expect_pause(capture, "force");
	expect_resume(capture);
	g_assert_null(g_async_queue_timeout_pop(observer->queue, 100000));
	plain_device(client, "PauseDeviceComplete", 1,
	    "org.freedesktop.DBus.Error.InvalidArgs");
	plain_device(client, "ReleaseDevice", 1, NULL);
	/* DRM must preserve the open file description over repeated switches. */
	r = device_request(client, "TakeDevice", 2, 1, &fds, NULL);
	consume_descriptor(r, fds, 'T', FALSE);
	fds = NULL;
	for (int i = 0; i < 2; i++) {
		switch_vt(client, "seat0", 2, NULL);
		expect_pause_major(capture, 2, "force");
		expect_resume_major(capture, 2);
	}
	g_assert_null(g_async_queue_timeout_pop(observer->queue, 100000));
	r = device_request(client, "ReleaseDevice", 2, 1, &fds, NULL);
	g_variant_unref(r);
	/* Wrong device identity must also invalidate the controller. */
	(void)device_request(client, "TakeDevice", 0, 2, &fds, failed);
	g_assert_null(fds);
	control(client, "Session6", "ReleaseControl", FALSE, denied);
	control(other, "Session6", "TakeControl", FALSE, NULL);
	take_pipe(other, 1, FALSE);
	/* The original sender must still belong to the session on each open. */
	mode("no-session");
	(void)device_request(other, "TakeDevice", 0, 2, &fds, failed);
	control(other, "Session6", "ReleaseControl", FALSE, denied);
	mode("seatd");
	control(other, "Session6", "TakeControl", FALSE, NULL);
	take_pipe(other, 1, FALSE);
	/* Simulated loss of the seatd socket, then frontend connection death. */
	switch_vt(other, "seat0", 3, NULL);
	seatd_reacquire(client);
	take_pipe(client, 1, FALSE);
	g_dbus_connection_remove_filter(client, capture->filter);
	g_dbus_connection_close_sync(client, NULL, NULL);
	seatd_reacquire(other);
	take_pipe(other, 1, FALSE);
	control(other, "Session6", "ReleaseControl", FALSE, NULL);
	g_dbus_connection_remove_filter(other, observer->filter);
	g_dbus_connection_close_sync(other, NULL, NULL);
	g_object_unref(client);
	g_object_unref(other);
}

int
main(int argc, char **argv)
{
	GError *error = NULL;
	int rc;
	g_test_init(&argc, &argv, NULL);
	bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, &error);
	g_assert_no_error(error);
#ifdef __APPLE__
	/* macOS dbus-daemon lacks peer PID credentials. Skip only this exact
	 * platform limitation; the daemon itself must continue to fail closed. */
	{
		GVariant *r = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
		    "/org/freedesktop/DBus", "org.freedesktop.DBus",
		    "GetConnectionUnixProcessID", g_variant_new("(s)",
		    g_dbus_connection_get_unique_name(bus)), G_VARIANT_TYPE("(u)"),
		    0, 3000, NULL, &error);
		if (r == NULL) {
			g_assert_error(error, G_DBUS_ERROR, G_DBUS_ERROR_UNIX_PROCESS_ID_UNKNOWN);
			peer_pid_available = FALSE;
			g_clear_error(&error);
		} else
			g_variant_unref(r);
	}
#endif
	if (g_getenv("BSD3_TEST_SEATD"))
		g_test_add_func("/bsd3/seatd", test_seatd);
	g_test_add_func("/bsd3/readiness-arguments", test_owner_arguments);
	g_test_add_func("/bsd3/readiness-owner", test_owner_readiness);
	g_test_add_func("/bsd3/supervision", test_supervision);
	g_test_add_func("/bsd3/slow-discovery", test_slow_discovery);
	g_test_add_func("/bsd3/discovery", test_discovery);
	g_test_add_func("/bsd3/seat-names", test_seat_names);
	g_test_add_func("/bsd3/seat-objects", test_seat_objects);
	g_test_add_func("/bsd3/seat-inventory", test_seat_inventory);
	g_test_add_func("/bsd3/session-seat", test_session_seat);
	g_test_add_func("/bsd3/enumeration", test_enumeration);
	g_test_add_func("/bsd3/display", test_display);
	g_test_add_func("/bsd3/errors", test_errors);
	g_test_add_func("/bsd3/daemon", test_daemon);
	g_test_add_func("/bsd3/power-decision", test_power_decision);
	g_test_add_func("/bsd3/power-authorization", test_power_authorization);
	g_test_add_func("/bsd3/controller-ownership", test_control_ownership);
	g_test_add_func("/bsd3/controller-failures", test_control_failures);
	g_test_add_func("/bsd3/controller-missing-credentials", test_missing_credentials);
	g_test_add_func("/bsd3/device-lifecycle", test_device_lifecycle);
	g_test_add_func("/bsd3/device-allowlist", test_device_allowlist);
	g_test_add_func("/bsd3/device-failures", test_device_failures);
	g_test_add_func("/bsd3/device-membership", test_device_membership);
	g_test_add_func("/bsd3/device-limit", test_device_limit);
	g_test_add_func("/bsd3/device-active", test_device_active);
	g_test_add_func("/bsd3/seat-switch", test_seat_switch);
	rc = g_test_run();
	g_object_unref(bus);
	return (rc);
}
