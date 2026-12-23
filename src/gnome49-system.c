/* SPDX-License-Identifier: BSD-2-Clause
 * Copyright (c) 2026 Denis Lemire
 * Original native ConsoleKit client implementing the GsmSystem interface.
 * No systemd or upstream GNOME implementation is copied into this file.
 */
#include "gnome49-system.h"
#include <gio/gunixfdlist.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#ifdef BSD3_NATIVE_TRUSTED
#define CK "org.freedesktop.login1"
#define ROOT "/org/freedesktop/login1"
#define MANAGER_PATH ROOT
#define SESSION_PREFIX ROOT "/session/"
#define SESSION_LOOKUP "GetSessionByPID"
#define SESSION_WATCH "org.freedesktop.DBus.Properties", "PropertiesChanged"
#define OWNER_UID 829
#else
#define MANAGER_PATH ROOT "/Manager"
#define SESSION_PREFIX ROOT "/Session"
#define SESSION_LOOKUP "GetSessionForUnixProcess"
#define SESSION_WATCH SESSION, "ActiveChanged"
#define OWNER_UID 0
#define CK "org.freedesktop.ConsoleKit"
#define ROOT "/org/freedesktop/ConsoleKit"
#endif
#define SESSION CK ".Session"
#define MANAGER CK ".Manager"
typedef struct {
#ifdef BSD3_GSM_SYSTEM_CLASS
	GsmSystem parent;
#else
	GObject parent;
#endif
	GDBusConnection *bus;
	char *owner, *path;
	guint active_watch, owner_watch, removed_watch;
	gulong closed_watch;
	gboolean active, valid;
#ifdef BSD3_GSM_SYSTEM_CLASS
	guint shutdown_watch, sleep_watch, retry_source;
	gboolean preparing;
#ifdef BSD3_NATIVE_TRUSTED
	gboolean awaiting_power;
#endif
	GsmInhibitorFlag saved_flags;
#endif
	int inhibitor;
	GsmInhibitorFlag held_flags;
} GsmBsd3System;
#ifdef BSD3_GSM_SYSTEM_CLASS
typedef GsmSystemClass GsmBsd3SystemClass;
G_DEFINE_TYPE(GsmBsd3System, gsm_bsd3_system, GSM_TYPE_SYSTEM)
#else
typedef GObjectClass GsmBsd3SystemClass;
static void iface_init(GsmSystemInterface *);
G_DEFINE_TYPE_WITH_CODE(GsmBsd3System, gsm_bsd3_system, G_TYPE_OBJECT,
    G_IMPLEMENT_INTERFACE(GSM_TYPE_SYSTEM, iface_init))
#endif

static void
set_active(GsmBsd3System *s, gboolean active)
{
	if (s->active == active)
		return;
	s->active = active;
#ifdef BSD3_GSM_SYSTEM_CLASS
	g_object_set(s, "active", active, NULL);
#else
	g_object_notify(G_OBJECT(s), "active");
#endif
}

static GVariant *
request(GsmBsd3System *s, const char *path, const char *iface,
    const char *method, GVariant *args, const GVariantType *type,
    GError **error)
{
	return g_dbus_connection_call_sync(s->bus, s->owner, path, iface,
	    method, args, type, G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL,
	    error);
}
#ifdef BSD3_NATIVE_TRUSTED
/* All reads use the same pinned daemon owner, including the UID check. */
static GVariant *
session_value(GsmBsd3System *s, const char *name, const GVariantType *type,
    GError **error)
{
	g_autoptr(GVariant) result = request(s, s->path,
	    "org.freedesktop.DBus.Properties", "Get",
	    g_variant_new("(ss)", SESSION, name), G_VARIANT_TYPE("(v)"), error);
	GVariant *value;
	if (!result)
		return NULL;
	g_variant_get(result, "(v)", &value);
	if (!g_variant_is_of_type(value, type)) {
		g_variant_unref(value);
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		    "Invalid login1 session property");
		return NULL;
	}
	GVariant *tuple = g_variant_new_tuple(&value, 1);
	g_variant_unref(value);
	return g_variant_ref_sink(tuple);
}
#define READ_SESSION(s, method, name, type, error) \
	session_value(s, name, G_VARIANT_TYPE(type), error)
#else
#define READ_SESSION(s, method, name, type, error) \
	request(s, (s)->path, SESSION, method, NULL, G_VARIANT_TYPE("(" type ")"), error)
#endif
static void
close_inhibitor(GsmBsd3System *s)
{
	if (s->inhibitor >= 0)
		close(s->inhibitor);
	s->inhibitor = -1;
	s->held_flags = 0;
}
static void
invalidate(GsmBsd3System *s)
{
	s->valid = FALSE;
	close_inhibitor(s);
	set_active(s, FALSE);
}
static void
bus_closed(GDBusConnection *bus, gboolean remote, GError *error, gpointer data)
{
	(void)bus;
	(void)remote;
	(void)error;
	invalidate(data);
}
static gboolean
refresh_active(GsmBsd3System *s, GError **error)
{
	g_autoptr(GError) failure = NULL;
	GVariant *reply = READ_SESSION(s, "IsActive", "Active", "b", &failure);
	gboolean active;
	if (!reply) {
#ifdef BSD3_GSM_SYSTEM_CLASS
		/* A timeout during VT recovery is not a session removal.
		 * Deny actions until the pinned session confirms activity. */
		if (g_error_matches(failure, G_IO_ERROR, G_IO_ERROR_TIMED_OUT) ||
		    g_error_matches(failure, G_DBUS_ERROR, G_DBUS_ERROR_NO_REPLY) ||
		    g_error_matches(failure, G_DBUS_ERROR, G_DBUS_ERROR_TIMED_OUT) ||
		    g_error_matches(failure, G_DBUS_ERROR, G_DBUS_ERROR_TIMEOUT))
			set_active(s, FALSE);
		else
#endif
			invalidate(s);
		g_propagate_error(error, g_steal_pointer(&failure));
		return FALSE;
	}
	g_variant_get(reply, "(b)", &active);
	g_variant_unref(reply);
	set_active(s, active);
	return TRUE;
}
#ifdef BSD3_GSM_SYSTEM_CLASS
static gboolean
retry_activity(gpointer data)
{
	GsmBsd3System *s = data;
	s->retry_source = 0;
	if (s->valid)
		refresh_active(s, NULL);
	return G_SOURCE_REMOVE;
}

static void
schedule_refresh(GsmBsd3System *s)
{
	if (!s->retry_source)
		s->retry_source = g_timeout_add(1000, retry_activity, s);
}
#endif

static void
changed(GDBusConnection *bus, const char *sender, const char *path,
    const char *iface, const char *signal, GVariant *args, gpointer data)
{
	GsmBsd3System *s = data;
	const char *name, *old_owner, *new_owner, *removed;
	GError *error = NULL;
	(void)bus;
	(void)sender;
	(void)path;
	(void)iface;
	if (!strcmp(signal, "NameOwnerChanged")) {
		g_variant_get(args, "(&s&s&s)", &name, &old_owner, &new_owner);
		(void)name;
		(void)old_owner;
		if (strcmp(new_owner, s->owner))
			invalidate(s);
	} else if (!strcmp(signal, "SessionRemoved")) {
		if (!g_variant_is_of_type(args, G_VARIANT_TYPE("(so)")))
			return;
		g_variant_get(args, "(&s&o)", &name, &removed);
		if (!strcmp(removed, s->path))
			invalidate(s);
	} else if (s->valid) {
#ifdef BSD3_GSM_SYSTEM_CLASS
		if (!strcmp(signal, "PrepareForSleep")) {
			gboolean sleeping;
			if (!g_variant_is_of_type(args, G_VARIANT_TYPE("(b)")))
				return;
			g_variant_get(args, "(b)", &sleeping);
			if (sleeping)
				return;
			/* The seat may reactivate after the resume notification. */
			schedule_refresh(s);
		}
#endif
		/* Re-read current state rather than applying a queued older snapshot. */
		if (!refresh_active(s, &error)) {
#ifdef BSD3_GSM_SYSTEM_CLASS
			if (s->valid)
				schedule_refresh(s);
#endif
			g_warning("Session active-state refresh failed: %s",
			    error->message);
			g_error_free(error);
		}
	}
}
#ifndef BSD3_GSM_SYSTEM_CLASS
static void
get_property(GObject *object, guint property, GValue *value, GParamSpec *spec)
{
	GsmBsd3System *s = (GsmBsd3System *)object;
	if (property == 1)
		g_value_set_boolean(value,
		    s->valid && !g_dbus_connection_is_closed(s->bus) &&
		        s->active);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, property, spec);
}
static void
set_property(
    GObject *object, guint property, const GValue *value, GParamSpec *spec)
{
	/* Ignore the upstream construct default TRUE: only native state is active. */
	(void)value;
	if (property != 1)
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, property, spec);
}
#endif
static void
finalize(GObject *object)
{
	GsmBsd3System *s = (GsmBsd3System *)object;
#ifdef BSD3_GSM_SYSTEM_CLASS
	if (s->retry_source)
		g_source_remove(s->retry_source);
	if (s->sleep_watch)
		g_dbus_connection_signal_unsubscribe(s->bus, s->sleep_watch);
	if (s->shutdown_watch)
		g_dbus_connection_signal_unsubscribe(s->bus, s->shutdown_watch);
#endif
	if (s->active_watch)
		g_dbus_connection_signal_unsubscribe(s->bus, s->active_watch);
	if (s->removed_watch)
		g_dbus_connection_signal_unsubscribe(s->bus, s->removed_watch);
	if (s->owner_watch)
		g_dbus_connection_signal_unsubscribe(s->bus, s->owner_watch);
	if (s->closed_watch)
		g_signal_handler_disconnect(s->bus, s->closed_watch);
	close_inhibitor(s);
	g_clear_object(&s->bus);
	g_free(s->owner);
	g_free(s->path);
	G_OBJECT_CLASS(gsm_bsd3_system_parent_class)->finalize(object);
}
static void
gsm_bsd3_system_init(GsmBsd3System *s)
{
	s->inhibitor = -1;
#ifdef BSD3_GSM_SYSTEM_CLASS
	g_object_set(s, "active", FALSE, NULL);
#endif
}
static gboolean
connected(GsmBsd3System *s, GError **error)
{
	/* A closed notification may still be queued on the main context. */
	if (g_dbus_connection_is_closed(s->bus))
		invalidate(s);
	if (s->valid)
		return TRUE;
	g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
	    "Native session registration is unavailable");
	return FALSE;
}
gboolean
gsm_bsd3_system_idle_checked(GsmSystem *system, gboolean idle, GError **error)
{
	GsmBsd3System *s = (GsmBsd3System *)system;
	GVariant *reply;
	if (!connected(s, error))
		return FALSE;
	reply = request(s, s->path, SESSION, "SetIdleHint",
	    g_variant_new("(b)", idle), G_VARIANT_TYPE("()"), error);
	if (!reply)
		return FALSE;
	g_variant_unref(reply);
	return TRUE;
}
static gboolean
set_inhibitor(
    GsmSystem *system, GsmInhibitorFlag flags, const char *mode, GError **error)
{
	GsmBsd3System *s = (GsmBsd3System *)system;
	GString *what;
	GUnixFDList *fds = NULL;
	GVariant *reply;
	struct stat st;
	int fd = -1, handle;
	flags &= GSM_INHIBITOR_FLAG_LOGOUT | GSM_INHIBITOR_FLAG_SUSPEND |
	    GSM_INHIBITOR_FLAG_IDLE;
	if (!connected(s, error))
		return FALSE;
	if (!flags) {
		close_inhibitor(s);
		return TRUE;
	}
	if (flags == s->held_flags && strcmp(mode, "block") == 0)
		return TRUE;
	/* ConsoleKit documents one inhibitor per application. Replacement is a
     * release/reacquire operation, not an atomic upgrade; expose failures. */
	close_inhibitor(s);
	what = g_string_new(NULL);
	if (flags & GSM_INHIBITOR_FLAG_LOGOUT)
		g_string_append(what, "shutdown:");
	if (flags & GSM_INHIBITOR_FLAG_SUSPEND)
		g_string_append(what, "sleep:");
	if (flags & GSM_INHIBITOR_FLAG_IDLE)
		g_string_append(what, "idle:");
	g_string_truncate(what, what->len - 1);
	reply = g_dbus_connection_call_with_unix_fd_list_sync(s->bus, s->owner,
	    MANAGER_PATH, MANAGER, "Inhibit",
	    g_variant_new("(ssss)", what->str, "GNOME session",
	        "Desktop session inhibitors", mode),
	    G_VARIANT_TYPE("(h)"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL,
	    &fds, NULL, error);
	g_string_free(what, TRUE);
	if (!reply)
		return FALSE;
	g_variant_get(reply, "(h)", &handle);
	if (!fds || g_unix_fd_list_get_length(fds) != 1 || handle != 0) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		    "Invalid ConsoleKit inhibitor descriptor bundle");
	} else {
		fd = g_unix_fd_list_get(fds, handle, error);
		if (fd >= 0 &&
		    (fstat(fd, &st) < 0 || !S_ISFIFO(st.st_mode) ||
		        fcntl(fd, F_SETFD, FD_CLOEXEC) < 0)) {
			close(fd);
			fd = -1;
			g_set_error_literal(error, G_IO_ERROR,
			    G_IO_ERROR_INVALID_DATA,
			    "ConsoleKit inhibitor is not a usable pipe");
		}
	}
	g_variant_unref(reply);
	g_clear_object(&fds);
	if (fd < 0)
		return FALSE;
	close_inhibitor(s);
	s->inhibitor = fd;
	s->held_flags = flags;
	return TRUE;
}
gboolean
gsm_bsd3_system_inhibit_checked(
    GsmSystem *system, GsmInhibitorFlag flags, GError **error)
{
#ifdef BSD3_GSM_SYSTEM_CLASS
	GsmBsd3System *s = (GsmBsd3System *)system;
	if (s->preparing) {
		s->saved_flags = flags;
		return TRUE;
	}
#endif
	return set_inhibitor(system, flags, "block", error);
}
static gboolean
unavailable(GsmSystem *s)
{
	(void)s;
	return FALSE;
}
static void
deny(GsmSystem *s)
{
#ifdef BSD3_GSM_SYSTEM_CLASS
	(void)s;
	g_warning("Native privileged operation is not supported");
#else
	GError *error =
	    g_error_new_literal(G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
	        "Native privileged operation is not supported");
	g_signal_emit_by_name(s, "request-completed", error);
	g_error_free(error);
#endif
}
static void
firmware(GsmSystem *s, gboolean enabled)
{
	(void)enabled;
	deny(s);
}
#ifndef BSD3_GSM_SYSTEM_CLASS
static void
prepare(GsmSystem *s, gboolean restart)
{
	(void)restart;
	g_signal_emit_by_name(s, "shutdown-prepared", FALSE);
}
#endif
static void
idle(GsmSystem *s, gboolean value)
{
	GError *error = NULL;
	if (!gsm_bsd3_system_idle_checked(s, value, &error)) {
		g_warning("Native idle update failed: %s", error->message);
		g_error_free(error);
	}
}
static void
inhibit(GsmSystem *s, GsmInhibitorFlag flags)
{
	GError *error = NULL;
	if (!gsm_bsd3_system_inhibit_checked(s, flags, &error)) {
		g_warning("Native inhibitor update failed: %s", error->message);
		g_error_free(error);
	}
}
#ifdef BSD3_GSM_SYSTEM_CLASS
static gboolean
power_session_active(GsmBsd3System *s)
{
	if (!connected(s, NULL))
		return FALSE;
	if (!refresh_active(s, NULL) && s->valid)
		schedule_refresh(s);
	return s->valid && s->active;
}

static GsmActionAvailability
power_available(GsmSystem *system, const char *method)
{
	GsmBsd3System *s = (GsmBsd3System *)system;
	if (!power_session_active(s))
		return GSM_ACTION_UNAVAILABLE;
	g_autoptr(GVariant) reply = request(s, MANAGER_PATH, MANAGER, method,
	    NULL, G_VARIANT_TYPE("(s)"), NULL);
	if (!reply)
		return GSM_ACTION_UNAVAILABLE;
	const char *answer;
	g_variant_get(reply, "(&s)", &answer);
	if (strcmp(answer, "yes") == 0)
		return GSM_ACTION_AVAILABLE;
	if (strcmp(answer, "challenge") == 0)
		return GSM_ACTION_CHALLANGE;
	return GSM_ACTION_UNAVAILABLE;
}

static GsmActionAvailability
can_suspend(GsmSystem *system)
{
	return power_available(system, "CanSuspend");
}

static void
suspend_finished(GObject *source, GAsyncResult *result, gpointer data)
{
	g_autoptr(GError) error = NULL;
	g_autoptr(GVariant) reply = g_dbus_connection_call_finish(
	    G_DBUS_CONNECTION(source), result, &error);
	(void)data;
	if (!reply)
		g_warning("ConsoleKit suspend failed: %s", error->message);
}

static void
suspend_session(GsmSystem *system)
{
	GsmBsd3System *s = (GsmBsd3System *)system;
	if (s->preparing || can_suspend(system) == GSM_ACTION_UNAVAILABLE)
		return;
	g_dbus_connection_call(s->bus, s->owner, MANAGER_PATH, MANAGER,
	    "Suspend", g_variant_new("(b)", TRUE), G_VARIANT_TYPE("()"),
	    G_DBUS_CALL_FLAGS_NO_AUTO_START, G_MAXINT, NULL, suspend_finished, NULL);
}

static GsmActionAvailability
can_restart(GsmSystem *system)
{
	return power_available(system, "CanReboot");
}

static GsmActionAvailability
can_shutdown(GsmSystem *system)
{
	return power_available(system, "CanPowerOff");
}

static void
complete_shutdown(GsmSystem *system)
{
	GsmBsd3System *s = (GsmBsd3System *)system;
	if (s->shutdown_watch) {
		g_dbus_connection_signal_unsubscribe(s->bus, s->shutdown_watch);
		s->shutdown_watch = 0;
	}
	close_inhibitor(s);
#ifdef BSD3_NATIVE_TRUSTED
	/* gsm_manager_quit exits immediately after this callback. Keep our
	 * bus name alive until bsddd rechecks the caller and acknowledges
	 * the transition. The asynchronous call has a bounded timeout. */
	if (!s->preparing)
		return;
	s->preparing = FALSE;
	while (s->awaiting_power)
		g_main_context_iteration(NULL, TRUE);
#else
	s->preparing = FALSE;
#endif
}

static void
prepare_failed(GsmBsd3System *s)
{
	complete_shutdown((GsmSystem *)s);
	inhibit((GsmSystem *)s, s->saved_flags);
	g_signal_emit_by_name(s, "shutdown-prepared", FALSE);
}

static void
shutdown_signal(GDBusConnection *bus, const char *sender, const char *path,
    const char *iface, const char *signal, GVariant *args, gpointer data)
{
	GsmBsd3System *s = data;
	gboolean starting;
	(void)bus;
	(void)sender;
	(void)path;
	(void)iface;
	(void)signal;
	if (!s->preparing || !g_variant_is_of_type(args, G_VARIANT_TYPE("(b)")))
		return;
	g_variant_get(args, "(b)", &starting);
	if (starting) {
		g_dbus_connection_signal_unsubscribe(s->bus, s->shutdown_watch);
		s->shutdown_watch = 0;
		g_signal_emit_by_name(s, "shutdown-prepared", TRUE);
	}
}

static void
power_requested(GObject *source, GAsyncResult *result, gpointer data)
{
	GsmBsd3System *s = data;
	g_autoptr(GError) error = NULL;
	g_autoptr(GVariant) reply = g_dbus_connection_call_finish(
	    G_DBUS_CONNECTION(source), result, &error);
#ifdef BSD3_NATIVE_TRUSTED
	s->awaiting_power = FALSE;
	if (!reply && !s->shutdown_watch)
		g_warning("Native shutdown failed: %s", error->message);
#endif
	if (!reply && s->shutdown_watch) {
		g_warning(
		    "ConsoleKit power request failed: %s", error->message);
		prepare_failed(s);
	}
	g_object_unref(s);
}

static void
prepare(GsmSystem *system, gboolean restart)
{
	GsmBsd3System *s = (GsmBsd3System *)system;
	g_autoptr(GError) error = NULL;
	if (!power_session_active(s) || s->preparing
#ifdef BSD3_NATIVE_TRUSTED
	    || s->awaiting_power
#endif
	) {
		g_signal_emit_by_name(s, "shutdown-prepared", FALSE);
		return;
	}
	s->saved_flags = s->held_flags;
	s->preparing = TRUE;
	if (!set_inhibitor(
	        system, GSM_INHIBITOR_FLAG_LOGOUT, "delay", &error)) {
		g_warning(
		    "ConsoleKit shutdown inhibitor failed: %s", error->message);
		prepare_failed(s);
		return;
	}
	s->shutdown_watch = g_dbus_connection_signal_subscribe(s->bus, s->owner,
	    MANAGER, "PrepareForShutdown", MANAGER_PATH, NULL, 0,
	    shutdown_signal, s, NULL);
#ifdef BSD3_NATIVE_TRUSTED
	s->awaiting_power = TRUE;
	const int timeout = 12000;
#else
	const int timeout = G_MAXINT;
#endif
	g_dbus_connection_call(s->bus, s->owner, MANAGER_PATH, MANAGER,
	    restart ? "Reboot" : "PowerOff", g_variant_new("(b)", TRUE),
	    G_VARIANT_TYPE("()"), G_DBUS_CALL_FLAGS_NO_AUTO_START, timeout,
	    NULL, power_requested, g_object_ref(s));
}

static void
gsm_bsd3_system_class_init(GsmBsd3SystemClass *class)
{
	G_OBJECT_CLASS(class)->finalize = finalize;
	class->can_switch_user = unavailable;
	class->can_shutdown = can_shutdown;
	class->can_restart = can_restart;
	class->can_restart_to_firmware_setup = unavailable;
	class->can_suspend = can_suspend;
	class->suspend = suspend_session;
	class->set_restart_to_firmware_setup = firmware;
	class->prepare_shutdown = prepare;
	class->complete_shutdown = complete_shutdown;
	class->set_session_idle = idle;
	class->set_inhibitors = inhibit;
}
#else
static void
gsm_bsd3_system_class_init(GsmBsd3SystemClass *class)
{
	class->get_property = get_property;
	class->set_property = set_property;
	class->finalize = finalize;
	g_object_class_override_property(class, 1, "active");
}

static void
iface_init(GsmSystemInterface *iface)
{
	iface->can_switch_user = unavailable;
	iface->can_stop = unavailable;
	iface->can_restart = unavailable;
	iface->can_restart_to_firmware_setup = unavailable;
	iface->can_suspend = unavailable;
	iface->can_hibernate = unavailable;
	iface->attempt_stop = deny;
	iface->attempt_restart = deny;
	iface->suspend = deny;
	iface->hibernate = deny;
	iface->set_restart_to_firmware_setup = firmware;
	iface->prepare_shutdown = prepare;
	iface->complete_shutdown = deny;
	iface->set_session_idle = idle;
	iface->set_inhibitors = inhibit;
}
#endif
GsmSystem *
gsm_bsd3_system_new_for_connection(
    GDBusConnection *bus, uid_t trusted_uid, GError **error)
{
	GsmBsd3System *s;
	GVariant *reply;
	guint32 uid;
	const char *text;
	gboolean allowed;
	if (getuid() == 0 || getuid() != geteuid()) {
		g_set_error_literal(error, G_IO_ERROR,
		    G_IO_ERROR_PERMISSION_DENIED,
		    "An ordinary session user is required");
		return NULL;
	}
	s = g_object_new(gsm_bsd3_system_get_type(), NULL);
	s->bus = g_object_ref(bus);
	s->closed_watch =
	    g_signal_connect(bus, "closed", G_CALLBACK(bus_closed), s);
	reply = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
	    "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetNameOwner",
	    g_variant_new("(s)", CK), G_VARIANT_TYPE("(s)"), 0, 3000, NULL,
	    error);
	if (!reply)
		goto fail;
	g_variant_get(reply, "(s)", &s->owner);
	g_variant_unref(reply);
	reply = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
	    "/org/freedesktop/DBus", "org.freedesktop.DBus",
	    "GetConnectionUnixUser", g_variant_new("(s)", s->owner),
	    G_VARIANT_TYPE("(u)"), 0, 3000, NULL, error);
	if (!reply)
		goto fail;
	g_variant_get(reply, "(u)", &uid);
	g_variant_unref(reply);
	if (uid != trusted_uid) {
		g_set_error_literal(error, G_IO_ERROR,
		    G_IO_ERROR_PERMISSION_DENIED,
		    "Session manager owner has an unexpected UID");
		goto fail;
	}
	reply = request(s, MANAGER_PATH, MANAGER, SESSION_LOOKUP,
	    g_variant_new("(u)", (guint32)getpid()), G_VARIANT_TYPE("(o)"),
	    error);
	if (!reply)
		goto fail;
	g_variant_get(reply, "(o)", &s->path);
	g_variant_unref(reply);
	if (!g_str_has_prefix(s->path, SESSION_PREFIX) ||
	    !s->path[strlen(SESSION_PREFIX)]) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		    "Invalid native session object path");
		goto fail;
	}
#ifdef BSD3_NATIVE_TRUSTED
	reply = request(s, MANAGER_PATH, MANAGER, "ListSessions", NULL,
	    G_VARIANT_TYPE("(a(susso))"), error);
	if (!reply)
		goto fail;
	GVariantIter *rows;
	const char *path;
	guint32 candidate;
	uid = (guint32)-1;
	g_variant_get(reply, "(a(susso))", &rows);
	while (g_variant_iter_next(rows, "(&su&s&s&o)", NULL, &candidate,
	    NULL, NULL, &path))
		if (!strcmp(s->path, path))
			uid = candidate;
	g_variant_iter_free(rows);
	g_variant_unref(reply);
#else
	reply = request(s, s->path, SESSION, "GetUnixUser", NULL,
	    G_VARIANT_TYPE("(u)"), error);
	if (!reply)
		goto fail;
	g_variant_get(reply, "(u)", &uid);
	g_variant_unref(reply);
#endif
	if (uid != getuid()) {
		g_set_error_literal(error, G_IO_ERROR,
		    G_IO_ERROR_PERMISSION_DENIED,
		    "Native session belongs to a different user");
		goto fail;
	}
	reply = READ_SESSION(s, "GetSessionClass", "Class", "s", error);
	if (!reply)
		goto fail;
	g_variant_get(reply, "(&s)", &text);
	allowed = !strcmp(text, "user") || !strcmp(text, "greeter");
#ifdef BSD3_GSM_SYSTEM_CLASS
	if (allowed)
		g_object_set(s, "session-class",
		    !strcmp(text, "greeter") ? GSM_SESSION_CLASS_GREETER :
		                               GSM_SESSION_CLASS_USER,
		    NULL);
#endif
	g_variant_unref(reply);
	if (!allowed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		    "Native session is not a desktop or greeter session");
		goto fail;
	}
	reply = READ_SESSION(s, "GetSessionType", "Type", "s", error);
	if (!reply)
		goto fail;
	g_variant_get(reply, "(&s)", &text);
	allowed = !strcmp(text, "wayland");
	g_variant_unref(reply);
	if (!allowed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		    "Native session is not registered as Wayland");
		goto fail;
	}
#ifdef BSD3_GSM_SYSTEM_CLASS
	s->sleep_watch = g_dbus_connection_signal_subscribe(bus, s->owner,
	    MANAGER, "PrepareForSleep", MANAGER_PATH, NULL, 0, changed, s, NULL);
#endif
	s->active_watch = g_dbus_connection_signal_subscribe(bus, s->owner,
	    SESSION_WATCH, s->path, NULL, 0, changed, s, NULL);
	s->removed_watch =
	    g_dbus_connection_signal_subscribe(bus, s->owner, MANAGER,
	        "SessionRemoved", MANAGER_PATH, NULL, 0, changed, s, NULL);
	s->owner_watch = g_dbus_connection_signal_subscribe(bus,
	    "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged",
	    "/org/freedesktop/DBus", CK, 0, changed, s, NULL);
	s->valid = TRUE;
	if (!refresh_active(s, error))
		goto fail;
	reply = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus",
	    "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetNameOwner",
	    g_variant_new("(s)", CK), G_VARIANT_TYPE("(s)"), 0, 3000, NULL,
	    error);
	if (!reply)
		goto fail;
	g_variant_get(reply, "(&s)", &text);
	allowed = !strcmp(text, s->owner);
	g_variant_unref(reply);
	if (!allowed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
		    "Session manager owner changed during session binding");
		goto fail;
	}
	return GSM_SYSTEM(s);
fail:
	g_object_unref(s);
	return NULL;
}
GsmSystem *
gsm_bsd3_system_new(GError **error)
{
	GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, error);
	GsmSystem *result;
	if (!bus)
		return NULL;
	result = gsm_bsd3_system_new_for_connection(bus, OWNER_UID, error);
	g_object_unref(bus);
	return result;
}
