/* SPDX-License-Identifier: BSD-2-Clause
 * Copyright (c) 2026 Denis Lemire <denis@lemire.name>
 * Authenticated controller and device-descriptor protocol lifecycle.
 * Kernel device revocation/VT behavior requires separate integration validation.
 */
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <gio/gio.h>
#include <gio/gunixfdlist.h>
#include "bsd3/sd-login.h"
#include "control.h"
#include "ck-owner.h"
#include "hardening.h"
#include "seats.h"
#ifdef BSD3_SEATD
#include "seatd.h"
#endif

#define CK "org.freedesktop.ConsoleKit"
#define CK_SESSION CK ".Session"
#define LOGIN "org.freedesktop.login1"

enum device_state { DEVICE_ACTIVE, DEVICE_PAUSE_PENDING, DEVICE_PAUSED };

struct device {
	enum device_state state;
};

struct controller {
	gatomicrefcount refs;
	gboolean closing;
	GHashTable *devices;
	guint filter;
	guint signal_match;
	char *id;
	char *sender;
	char *path;
	char *backend_owner;
	GDBusConnection *backend;
	guint watch;
#ifdef BSD3_SEATD
	struct seatd_session *seat;
#endif
};
static GHashTable *controllers;
static GDBusConnection *front_bus;
static guint backend_watch, removed_watch;

static void
failure(GDBusMethodInvocation *call, const char *name, const char *message)
{
	g_dbus_method_invocation_return_dbus_error(call, name, message);
}

static struct controller *
controller_ref(struct controller *c)
{
	g_atomic_ref_count_inc(&c->refs);
	return (c);
}

static void
controller_unref(gpointer data)
{
	struct controller *c = data;
	if (!g_atomic_ref_count_dec(&c->refs))
		return;
	g_hash_table_unref(c->devices);
	g_free(c->id);
	g_free(c->sender);
	g_free(c->path);
	g_free(c->backend_owner);
	g_free(c);
}

static void
destroy_controller(gpointer data)
{
	struct controller *c = data;
	c->closing = TRUE;
#ifdef BSD3_SEATD
	seatd_stop(c->seat);
#endif
	if (c->watch != 0)
		g_bus_unwatch_name(c->watch);
	if (c->backend != NULL) {
		if (c->signal_match != 0)
			g_dbus_connection_signal_unsubscribe(
			    c->backend, c->signal_match);
		if (c->filter != 0)
			g_dbus_connection_remove_filter(c->backend, c->filter);
		/* Close only this controller's private ConsoleKit connection. */
		g_dbus_connection_close_sync(c->backend, NULL, NULL);
		g_clear_object(&c->backend);
	}
	controller_unref(c);
}

static void
client_vanished(GDBusConnection *bus, const char *name, gpointer data)
{
	struct controller *c = data;
	char *id = g_strdup(c->id);
	(void)bus;
	(void)name;
	g_hash_table_remove(controllers, id);
	g_free(id);
}

static void
backend_changed(GDBusConnection *bus, const char *sender, const char *path,
    const char *iface, const char *signal, GVariant *parameters, gpointer data)
{
	const char *name, *old_owner, *new_owner;
	(void)bus;
	(void)sender;
	(void)path;
	(void)iface;
	(void)signal;
	(void)data;
	g_variant_get(parameters, "(&s&s&s)", &name, &old_owner, &new_owner);
	(void)new_owner;
	if (strcmp(name, CK) == 0 && old_owner[0] != '\0')
		g_hash_table_remove_all(controllers);
}

static void
session_removed(GDBusConnection *bus, const char *sender, const char *path,
    const char *iface, const char *signal, GVariant *parameters, gpointer data)
{
	struct controller *c;
	const char *id, *removed;

	(void)bus;
	(void)path;
	(void)iface;
	(void)signal;
	(void)data;
	if (!g_variant_is_of_type(parameters, G_VARIANT_TYPE("(so)")))
		return;
	g_variant_get_child(parameters, 1, "&o", &removed);
	id = strrchr(removed, '/') + 1;
	c = g_hash_table_lookup(controllers, id);
	if (c != NULL && strcmp(c->backend_owner, sender) == 0 &&
	    strcmp(c->path, removed) == 0)
		g_hash_table_remove(controllers, id);
}

void
bsd3_controls_start(GDBusConnection *bus)
{
	front_bus = g_object_ref(bus);
	controllers = g_hash_table_new_full(
	    g_str_hash, g_str_equal, NULL, destroy_controller);
	backend_watch = g_dbus_connection_signal_subscribe(bus,
	    "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged",
	    "/org/freedesktop/DBus", CK, G_DBUS_SIGNAL_FLAGS_NONE,
	    backend_changed, NULL, NULL);
	removed_watch =
	    g_dbus_connection_signal_subscribe(bus, CK, CK ".Manager",
	        "SessionRemoved", "/org/freedesktop/ConsoleKit/Manager", NULL,
	        G_DBUS_SIGNAL_FLAGS_NONE, session_removed, NULL, NULL);
}

void
bsd3_controls_stop(void)
{
	if (front_bus == NULL)
		return;
	g_dbus_connection_signal_unsubscribe(front_bus, backend_watch);
	g_dbus_connection_signal_unsubscribe(front_bus, removed_watch);
	g_clear_pointer(&controllers, g_hash_table_unref);
	g_clear_object(&front_bus);
}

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

static gboolean
peer_session(const char *sender, char **session_out)
{
	pid_t pid;
	uid_t uid, owner;
	bool pinned;
	int fd = -1;
	char *session = NULL;

	if (!bsd3_peer_credentials(front_bus, sender, &pid, &uid, &pinned, &fd))
		return (FALSE);
	if (pinned && !bsd3_process_fd_still(fd, pid))
		goto fail;
	/*
	 * A FreeBSD process descriptor stops this pid from being reused while
	 * it is open. A Linux pidfd stops resolving once that task is gone, so
	 * the checks on either side of this lookup reject a recycled pid.
	 * Without ProcessFD, the snapshot ProcessID can be reused first.
	 */
	if (sd_pid_get_session(pid, &session) < 0)
		goto fail;
	if (pinned && !bsd3_process_fd_still(fd, pid))
		goto fail;
	if (sd_session_get_uid(session, &owner) < 0 || owner != uid)
		goto fail;
	if (fd >= 0)
		close(fd);
	*session_out = session;
	return (TRUE);
fail:
	if (fd >= 0)
		close(fd);
	free(session);
	return (FALSE);
}

static char *
backend_owner(void)
{
	GError *error = NULL;
	char *owner = NULL;
	GVariant *reply = g_dbus_connection_call_sync(front_bus,
	    "org.freedesktop.DBus", "/org/freedesktop/DBus",
	    "org.freedesktop.DBus", "GetNameOwner", g_variant_new("(s)", CK),
	    G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NONE, 3000, NULL, &error);
	if (reply != NULL) {
		g_variant_get(reply, "(s)", &owner);
		g_variant_unref(reply);
	}
	g_clear_error(&error);
	return (owner);
}

static gboolean
authorized(const char *id, const char *sender)
{
	char *actual_session = NULL;
	gboolean matches;
	if (!peer_session(sender, &actual_session))
		return (FALSE);
	matches = strcmp(actual_session, id) == 0;
	free(actual_session);
	return (matches);
}

/* A controller can outlive its caller's membership. Check every new fd. */
static gboolean
controller_authorized(struct controller *c)
{
	return (authorized(c->id, c->sender) &&
	    bsd3_ck_owner_matches(front_bus, c->backend_owner));
}

static GVariant *
backend_call(struct controller *c, const char *method, GVariant *args,
    const char *type, GError **error)
{
	return (g_dbus_connection_call_sync(c->backend, c->backend_owner,
	    c->path, CK_SESSION, method, args, G_VARIANT_TYPE(type),
	    G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, error));
}

#ifdef BSD3_SEATD
static guint
active_local_vt(void *data)
{
	struct controller *c = data;
	g_autofree char *path = bsd3_switch_path(c->backend, c->backend_owner,
	    c->path, "seat0", NULL);
	g_autoptr(GVariant) vt = NULL;
	const char *checks[] = { "IsLocal", "IsActive" };
	guint number;

	if (!path)
		return (0);
	for (guint i = 0; i < G_N_ELEMENTS(checks); i++) {
		g_autoptr(GVariant) answer = backend_call(c, checks[i], NULL, "(b)", NULL);
		gboolean ok;
		if (!answer)
			return (0);
		g_variant_get(answer, "(b)", &ok);
		if (!ok)
			return (0);
	}
	vt = backend_call(c, "GetVTNr", NULL, "(u)", NULL);
	if (!vt || !controller_authorized(c))
		return (0);
	g_variant_get(vt, "(u)", &number);
	return (number);
}

static void
seat_lost(void *data)
{
	struct controller *c = data;
	g_hash_table_remove(controllers, c->id);
}
#else
static guint64
device_key(guint32 major, guint32 minor)
{
	return (((guint64)major << 32) | minor);
}

#endif

struct queued_signal {
	struct controller *controller;
	GDBusMessage *message;
};

static void
free_queued_signal(gpointer data)
{
	struct queued_signal *queued = data;
	g_object_unref(queued->message);
	controller_unref(queued->controller);
	g_free(queued);
}

static gboolean
relay_signal(gpointer data)
{
	struct queued_signal *queued = data;
	struct controller *c = queued->controller;
	GDBusMessage *message = queued->message;
	GVariant *body = g_dbus_message_get_body(message);
	GUnixFDList *fds = g_dbus_message_get_unix_fd_list(message);
	const char *member = g_dbus_message_get_member(message);
	char *path;
#ifndef BSD3_SEATD
	GDBusMessage *forward;
	guint32 major, minor;
	guint64 key;
	struct device *device;
	gint handle;
#endif
	if (c->closing || g_hash_table_lookup(controllers, c->id) != c)
		return (G_SOURCE_REMOVE);
	path = g_strconcat("/org/freedesktop/login1/session/", c->id, NULL);
	if (body == NULL)
		goto invalid;
	if (strcmp(member, "ActiveChanged") == 0) {
		GVariantBuilder changed;
		gboolean active;
		if (!g_variant_is_of_type(body, G_VARIANT_TYPE("(b)")) ||
		    (fds != NULL && g_unix_fd_list_get_length(fds) != 0))
			goto invalid;
		g_variant_get(body, "(b)", &active);
		g_variant_builder_init(&changed, G_VARIANT_TYPE("a{sv}"));
		g_variant_builder_add(
		    &changed, "{sv}", "Active", g_variant_new_boolean(active));
		g_dbus_connection_emit_signal(front_bus, NULL, path,
		    "org.freedesktop.DBus.Properties", "PropertiesChanged",
		    g_variant_new(
		        "(sa{sv}as)", LOGIN ".Session", &changed, NULL),
		    NULL);
#ifdef BSD3_SEATD
		/* Refuse to retain a live lease on disagreement about activity. */
		if (!active && seatd_enabled(c->seat)) {
			g_printerr("seatd trial: inactive session with enabled seat\n");
			goto invalid;
		}
#endif
		g_free(path);
		return (G_SOURCE_REMOVE);
	}
#ifdef BSD3_SEATD
	/* ConsoleKit supplies activity only. Never relay its device signals. */
	goto invalid;
#else
	if (strcmp(member, "PauseDevice") == 0) {
		const char *kind;
		if (!g_variant_is_of_type(body, G_VARIANT_TYPE("(uus)")) ||
		    (fds != NULL && g_unix_fd_list_get_length(fds) != 0))
			goto invalid;
		g_variant_get(body, "(uu&s)", &major, &minor, &kind);
		if (strcmp(kind, "pause") != 0 && strcmp(kind, "force") != 0 &&
		    strcmp(kind, "gone") != 0)
			goto invalid;
		key = device_key(major, minor);
		device = g_hash_table_lookup(c->devices, &key);
		if (device == NULL)
			goto done;
		if (strcmp(kind, "pause") == 0) {
			if (device->state != DEVICE_ACTIVE)
				goto invalid;
			device->state = DEVICE_PAUSE_PENDING;
		} else
			device->state = DEVICE_PAUSED;
		if (strcmp(kind, "gone") == 0)
			g_hash_table_remove(c->devices, &key);
	} else {
		if (!g_variant_is_of_type(body, G_VARIANT_TYPE("(uuh)")) ||
		    fds == NULL || g_unix_fd_list_get_length(fds) != 1)
			goto invalid;
		g_variant_get(body, "(uuh)", &major, &minor, &handle);
		if (handle != 0)
			goto invalid;
		key = device_key(major, minor);
		device = g_hash_table_lookup(c->devices, &key);
		if (device == NULL)
			goto done;
		if (device->state != DEVICE_PAUSED || !controller_authorized(c))
			goto invalid;
		device->state = DEVICE_ACTIVE;
	}
	/* Resume descriptors are unicast only to the authenticated controller.
	 * Copy the ancillary list with the body, never just the integer handle. */
	forward = g_dbus_message_new_signal(path, LOGIN ".Session", member);
	g_dbus_message_set_destination(forward, c->sender);
	g_dbus_message_set_body(forward, body);
	if (fds != NULL)
		g_dbus_message_set_unix_fd_list(forward, fds);
	if (!g_dbus_connection_send_message(front_bus, forward,
	        G_DBUS_SEND_MESSAGE_FLAGS_NONE, NULL, NULL)) {
		g_object_unref(forward);
		goto invalid;
	}
	g_object_unref(forward);
done:
	g_free(path);
	return (G_SOURCE_REMOVE);
#endif
invalid:
	g_free(path);
	/* A malformed descriptor bundle or ordering error cannot preserve a safe
	 * ownership state. Closing this controller lets the backend revoke it. */
	g_hash_table_remove(controllers, c->id);
	return (G_SOURCE_REMOVE);
}

static GDBusMessage *
filter_signal(GDBusConnection *bus, GDBusMessage *message, gboolean incoming,
    gpointer data)
{
	struct controller *c = data;
	const char *member = g_dbus_message_get_member(message);
	struct queued_signal *queued;
	GSource *source;
	(void)bus;
	if (!incoming ||
	    g_dbus_message_get_message_type(message) !=
	        G_DBUS_MESSAGE_TYPE_SIGNAL ||
	    g_strcmp0(g_dbus_message_get_sender(message), c->backend_owner) !=
	        0 ||
	    g_strcmp0(g_dbus_message_get_path(message), c->path) != 0 ||
	    g_strcmp0(g_dbus_message_get_interface(message), CK_SESSION) != 0 ||
	    (g_strcmp0(member, "PauseDevice") != 0 &&
	        g_strcmp0(member, "ResumeDevice") != 0 &&
	        g_strcmp0(member, "ActiveChanged") != 0))
		return (message);
	/* Filters run in GDBus's worker thread. State and map mutations must run
	 * on the daemon main loop; queued work holds both controller and message. */
	queued = g_new0(struct queued_signal, 1);
	queued->controller = controller_ref(c);
	queued->message = g_object_ref(message);
	source = g_idle_source_new();
	g_source_set_priority(source, G_PRIORITY_DEFAULT);
	g_source_set_callback(source, relay_signal, queued, free_queued_signal);
	g_source_attach(source, NULL);
	g_source_unref(source);
	return (message);
}

static void
matched_signal(GDBusConnection *bus, const char *sender, const char *path,
    const char *iface, const char *member, GVariant *parameters, gpointer data)
{
	/* The subscription installs the match rule. The message filter retains
	 * SCM_RIGHTS data, which a normal GVariant-only signal callback cannot. */
	(void)bus;
	(void)sender;
	(void)path;
	(void)iface;
	(void)member;
	(void)parameters;
	(void)data;
}

#ifndef BSD3_SEATD
static void
device_call(struct controller *c, const char *method, GVariant *args,
    GDBusMethodInvocation *invocation)
{
	guint32 major, minor;
	guint64 key;
	struct device *device;
	GVariant *reply = NULL;
	GError *error = NULL;
	g_variant_get(args, "(uu)", &major, &minor);
	key = device_key(major, minor);
	device = g_hash_table_lookup(c->devices, &key);
	if (strcmp(method, "TakeDevice") == 0) {
		GUnixFDList *fds = NULL;
		gboolean paused;
		gint handle;
		guint64 *stored_key;
		if (device != NULL) {
			failure(invocation,
			    "org.freedesktop.DBus.Error.InvalidArgs",
			    "Device already taken");
			return;
		}
		if (g_hash_table_size(c->devices) >= 256) {
			failure(invocation,
			    "org.freedesktop.DBus.Error.LimitsExceeded",
			    "Device limit reached");
			return;
		}
		if (!controller_authorized(c)) {
			failure(invocation,
			    "org.freedesktop.DBus.Error.AccessDenied",
			    "Controller membership could not be verified");
			return;
		}
		/* Root ConsoleKit would open any cdev. Allow only DRM and evdev. */
		if (!bsd3_cdev_allowed(major, minor)) {
			failure(invocation,
			    "org.freedesktop.DBus.Error.AccessDenied",
			    "Only DRM and evdev devices may be taken");
			return;
		}
		reply =
		    g_dbus_connection_call_with_unix_fd_list_sync(c->backend,
		        c->backend_owner, c->path, CK_SESSION, method, args,
		        G_VARIANT_TYPE("(hb)"), G_DBUS_CALL_FLAGS_NO_AUTO_START,
		        3000, NULL, &fds, NULL, &error);
		if (reply == NULL) {
			/* A timeout may have granted a lease without returning it. Close
			 * the controller rather than retain untracked backend authority. */
			if (g_error_matches(
			        error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT) ||
			    g_error_matches(
			        error, G_IO_ERROR, G_IO_ERROR_CLOSED) ||
			    g_error_matches(
			        error, G_DBUS_ERROR, G_DBUS_ERROR_NO_REPLY) ||
			    g_error_matches(error, G_DBUS_ERROR,
			        G_DBUS_ERROR_DISCONNECTED) ||
			    g_error_matches(error, G_DBUS_ERROR,
			        G_DBUS_ERROR_NAME_HAS_NO_OWNER) ||
			    g_error_matches(error, G_DBUS_ERROR,
			        G_DBUS_ERROR_SERVICE_UNKNOWN))
				g_hash_table_remove(controllers, c->id);
			failure(invocation, "org.freedesktop.DBus.Error.Failed",
			    error->message);
			g_clear_object(&fds);
			g_error_free(error);
			return;
		}
		g_variant_get(reply, "(hb)", &handle, &paused);
		if (fds == NULL || g_unix_fd_list_get_length(fds) != 1 ||
		    handle != 0) {
			GVariant *released = backend_call(
			    c, "ReleaseDevice", args, "()", &error);
			if (released == NULL) {
				g_clear_error(&error);
				g_hash_table_remove(controllers, c->id);
			} else
				g_variant_unref(released);
			failure(invocation, "org.freedesktop.DBus.Error.Failed",
			    "Invalid backend descriptor bundle");
			g_clear_object(&fds);
			g_variant_unref(reply);
			return;
		}
		/* Membership may have changed while the backend opened the fd. */
		if (!controller_authorized(c)) {
			g_object_unref(fds);
			g_variant_unref(reply);
			g_hash_table_remove(controllers, c->id);
			failure(invocation,
			    "org.freedesktop.DBus.Error.AccessDenied",
			    "Controller lost membership during device acquisition");
			return;
		}
		stored_key = g_new(guint64, 1);
		*stored_key = key;
		device = g_new0(struct device, 1);
		device->state = paused ? DEVICE_PAUSED : DEVICE_ACTIVE;
		g_hash_table_insert(c->devices, stored_key, device);
		g_dbus_method_invocation_return_value_with_unix_fd_list(
		    invocation, reply, fds);
		g_variant_unref(reply);
		g_object_unref(fds);
		return;
	}
	if (device == NULL ||
	    (strcmp(method, "PauseDeviceComplete") == 0 &&
	        device->state != DEVICE_PAUSE_PENDING)) {
		failure(invocation, "org.freedesktop.DBus.Error.InvalidArgs",
		    "No matching device or pending pause");
		return;
	}
	reply = backend_call(c, method, args, "()", &error);
	if (reply == NULL) {
		g_hash_table_remove(controllers, c->id);
		failure(invocation, "org.freedesktop.DBus.Error.Failed",
		    error->message);
		g_error_free(error);
		return;
	}
	g_variant_unref(reply);
	if (strcmp(method, "ReleaseDevice") == 0)
		g_hash_table_remove(c->devices, &key);
	else
		device->state = DEVICE_PAUSED;
	g_dbus_method_invocation_return_value(invocation, NULL);
}

#endif

static struct controller *
new_controller(
    const char *id, const char *sender, const char *owner, GError **error)
{
	struct controller *c = g_new0(struct controller, 1);
	char *address;
#ifndef BSD3_SEATD
	GVariant *reply;
	gboolean capable;
#endif
	g_atomic_ref_count_init(&c->refs);
	c->devices =
	    g_hash_table_new_full(g_int64_hash, g_int64_equal, g_free, g_free);
	c->id = g_strdup(id);
	c->sender = g_strdup(sender);
	c->backend_owner = g_strdup(owner);
	c->path = g_strconcat("/org/freedesktop/ConsoleKit/", id, NULL);
	address =
	    g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SYSTEM, NULL, error);
	if (address == NULL)
		goto fail;
	/* Never reuse GLib's shared bus connection: ConsoleKit tracks the unique
	 * sender as controller. Separate frontend clients need separate lifetimes. */
	c->backend = g_dbus_connection_new_for_address_sync(address,
	    G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
	        G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION,
	    NULL, NULL, error);
	g_free(address);
	if (c->backend == NULL)
		goto fail;
	g_dbus_connection_set_exit_on_close(c->backend, FALSE);
#ifndef BSD3_SEATD
	reply = backend_call(c, "CanControlSession", NULL, "(b)", error);
	if (reply == NULL)
		goto fail;
	g_variant_get(reply, "(b)", &capable);
	g_variant_unref(reply);
	if (!capable) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		    "ConsoleKit session controller is unavailable");
		goto fail;
	}
#endif
	c->filter = g_dbus_connection_add_filter(
	    c->backend, filter_signal, controller_ref(c), controller_unref);
	c->signal_match = g_dbus_connection_signal_subscribe(c->backend,
	    c->backend_owner, CK_SESSION, NULL, c->path, NULL,
	    G_DBUS_SIGNAL_FLAGS_NONE, matched_signal, NULL, NULL);
#ifdef BSD3_SEATD
	c->seat = seatd_start(front_bus, sender, id, active_local_vt, seat_lost,
	    c, error);
	if (!c->seat)
		goto fail;
#else
	reply = backend_call(
	    c, "TakeControl", g_variant_new("(b)", FALSE), "()", error);
	if (reply == NULL)
		goto fail;
	g_variant_unref(reply);
#endif
	return (c);
fail:
	destroy_controller(c);
	return (NULL);
}

void
bsd3_control_call(const char *id, const char *method, GVariant *args,
    GDBusMethodInvocation *invocation)
{
	const char *sender = g_dbus_method_invocation_get_sender(invocation);
	struct controller *c = g_hash_table_lookup(controllers, id);
	GError *error = NULL;
#ifndef BSD3_SEATD
	GVariant *reply;
#endif
	if (strcmp(method, "TakeControl") == 0) {
		gboolean force;
		g_autofree char *owner = NULL;
		g_autofree char *after = NULL;
		g_variant_get(args, "(b)", &force);
		if (force) {
			failure(invocation,
			    "org.freedesktop.DBus.Error.NotSupported",
			    "Forced takeover is not implemented");
			return;
		}
		owner = backend_owner();
		if (owner == NULL || !authorized(id, sender)) {
			failure(invocation,
			    "org.freedesktop.DBus.Error.AccessDenied",
			    "Caller must own and belong to the requested session");
			return;
		}
		after = backend_owner();
		if (g_strcmp0(owner, after) != 0) {
			failure(invocation, "org.freedesktop.DBus.Error.Failed",
			    "Session backend changed during authorization");
			return;
		}
		if (c != NULL) {
			if (strcmp(c->sender, sender) == 0)
				g_dbus_method_invocation_return_value(
				    invocation, NULL);
			else
				failure(invocation, LOGIN ".SessionBusy",
				    "A different connection controls this session");
			return;
		}
		c = new_controller(id, sender, owner, &error);
		if (c == NULL) {
			const char *name = g_error_matches(error, G_IO_ERROR,
			                       G_IO_ERROR_NOT_SUPPORTED) ?
			    "org.freedesktop.DBus.Error.NotSupported" :
			    "org.freedesktop.DBus.Error.Failed";
			failure(invocation, name, error->message);
			g_error_free(error);
			return;
		}
		g_hash_table_insert(controllers, c->id, c);
		c->watch = g_bus_watch_name_on_connection(front_bus, sender,
		    G_BUS_NAME_WATCHER_FLAGS_NONE, NULL, client_vanished, c,
		    NULL);
		g_dbus_method_invocation_return_value(invocation, NULL);
		return;
	}
	if (strcmp(method, "ReleaseControl") != 0 &&
	    strcmp(method, "TakeDevice") != 0 &&
	    strcmp(method, "ReleaseDevice") != 0 &&
	    strcmp(method, "PauseDeviceComplete") != 0) {
		failure(invocation, "org.freedesktop.DBus.Error.UnknownMethod",
		    "Controller method is not implemented");
		return;
	}
	if (c == NULL || strcmp(c->sender, sender) != 0) {
		failure(invocation, "org.freedesktop.DBus.Error.AccessDenied",
		    "Only the controlling connection may perform this operation");
		return;
	}
	if (strcmp(method, "ReleaseControl") != 0) {
#ifdef BSD3_SEATD
		if (!seatd_device(c->seat, method, args, invocation))
			seat_lost(c);
#else
		device_call(c, method, args, invocation);
#endif
		return;
	}
#ifdef BSD3_SEATD
	seat_lost(c);
#else
	reply = backend_call(c, "ReleaseControl", NULL, "()", &error);
	/* Drop local ownership even if the backend fails; close releases the unique
	 * backend sender. A stale local controller must never survive a failure. */
	g_hash_table_remove(controllers, id);
	if (reply == NULL) {
		failure(invocation, "org.freedesktop.DBus.Error.Failed",
		    error->message);
		g_error_free(error);
		return;
	}
	g_variant_unref(reply);
#endif
	g_dbus_method_invocation_return_value(invocation, NULL);
}

void
bsd3_seat_call(
    const char *component, GVariant *args, GDBusMethodInvocation *invocation)
{
	const char *sender = g_dbus_method_invocation_get_sender(invocation);
	struct controller *c;
	guint32 vt;
	gboolean active;
	char *id = NULL;
	g_autofree char *seat_path = NULL;
	GVariant *reply = NULL;
	GError *error = NULL;
	g_autofree char *owner = NULL;

	g_variant_get(args, "(u)", &vt);
	if (vt == 0) {
		failure(invocation, "org.freedesktop.DBus.Error.InvalidArgs",
		    "VT numbers start at one");
		return;
	}
	if (!peer_session(sender, &id))
		goto denied;
	c = g_hash_table_lookup(controllers, id);
	if (c == NULL || c->closing || strcmp(c->sender, sender) != 0)
		goto denied;
	owner = backend_owner();
	if (g_strcmp0(owner, c->backend_owner) != 0)
		goto denied;
	seat_path = bsd3_switch_path(
	    c->backend, c->backend_owner, c->path, component, &error);
	if (seat_path == NULL)
		goto denied;
	reply = backend_call(c, "IsActive", NULL, "(b)", &error);
	if (reply == NULL)
		goto failed;
	g_variant_get(reply, "(b)", &active);
	g_clear_pointer(&reply, g_variant_unref);
	if (!active || !controller_authorized(c))
		goto denied;
#ifdef BSD3_SEATD
	if (strcmp(component, "seat0") || !seatd_switch(c->seat, vt))
		goto denied;
#else
	/* Backend/kernel supplies the platform's VT range. No Linux VT limit. */
	reply = g_dbus_connection_call_sync(c->backend, c->backend_owner,
	    seat_path, CK ".Seat", "SwitchTo", g_variant_new("(u)", vt),
	    G_VARIANT_TYPE("()"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL,
	    &error);
	if (reply == NULL)
		goto failed;
#endif
	g_dbus_method_invocation_return_value(invocation, NULL);
	goto done;
denied:
	failure(invocation, "org.freedesktop.DBus.Error.AccessDenied",
	    "VT switching requires the active controller on this seat");
	goto done;
failed:
	failure(
	    invocation, "org.freedesktop.DBus.Error.Failed", error->message);
done:
	g_clear_pointer(&reply, g_variant_unref);
	g_clear_error(&error);
	free(id);
}
