/* SPDX-License-Identifier: BSD-2-Clause */
/* All registry mutation and discovery run on the daemon main context.
 * Only root display workers can enroll in the trusted build. */
#if !defined(BSD3_NATIVE_LAB) && !defined(BSD3_NATIVE_TRUSTED)
#error Select an enrollment protocol
#endif
#include <sys/types.h>
#include <sys/user.h>
#include <sys/event.h>
#include <sys/procctl.h>
#include <libutil.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "bsd3/sd-login.h"
#include "control.h"
#include "discovery.h"
#include "hardening.h"
#include "native-registry.h"
#ifdef BSD3_NATIVE_POWER
#include "native-power.h"
#include <grp.h>
#endif
#include "seatd.h"
#include "seats.h"

#define SESSION BSD3_LAB_ROOT "/session/"
#define SEAT BSD3_LAB_ROOT "/seat/seat0"
#define LOGIN "org.freedesktop.login1"
#define MAX_SESSIONS 32

struct native_session {
	char *id, *owner, *controller, *lock_owner;
	pid_t leader;
	int exit_queue;
	uid_t uid, worker_uid;
	gboolean greeter, active, locked, sleeping;
	int jail;
	guint vt;
	guint64 created;
	struct seatd_session *seat;
};

static GDBusConnection *bus;
static GHashTable *sessions;
static guint subscription, sweep, registration;
static guint64 serial;
static GDBusNodeInfo *registry;

static gboolean
reaper(pid_t pid)
{
	struct procctl_reaper_status status = { 0 };
	return (procctl(P_PID, pid, PROC_REAP_STATUS, &status) == 0 &&
	    (status.rs_flags & REAPER_STATUS_OWNED) &&
	    !(status.rs_flags & REAPER_STATUS_REALINIT));
}

/* FreeBSD exports ki_start relative to the current wall-clock boot time.
 * A clock step can change it for a live worker. Attach NOTE_EXIT to the
 * original process and latch loss even if the PID is later reused. */
static int
watch_worker(pid_t pid)
{
	struct kevent change;
	int queue = kqueuex(KQUEUE_CLOEXEC);
	if (queue < 0)
		return (-1);
	EV_SET(&change, pid, EVFILT_PROC, EV_ADD | EV_ONESHOT, NOTE_EXIT, 0, NULL);
	if (kevent(queue, &change, 1, NULL, 0, NULL) < 0) {
		close(queue);
		return (-1);
	}
	return (queue);
}

static gboolean
live(struct native_session *s)
{
	const struct timespec now = { 0, 0 };
	struct kevent event;
	int count;
	if (s->exit_queue < 0)
		return (FALSE);
	g_autofree struct kinfo_proc *k = kinfo_getproc(s->leader);
	gboolean valid = k && k->ki_stat != SZOMB && k->ki_uid == s->worker_uid &&
	    k->ki_ruid == s->worker_uid && k->ki_jid == s->jail && reaper(s->leader);
	do {
		count = kevent(s->exit_queue, NULL, 0, &event, 1, &now);
	} while (count < 0 && errno == EINTR);
	if (valid && count == 0)
		return (TRUE);
	g_printerr("Native registry: %s lost worker (%s)\n", s->id,
	    count > 0 ? "exit" : count < 0 ? "watch failed" : "identity changed");
	close(s->exit_queue);
	s->exit_queue = -1;
	return (FALSE);
}

/* A login can contain nested reapers and new POSIX sessions. Walk FreeBSD's
 * reaper chain, never environment cookies, tty names or a UID alone. */
static struct native_session *
member(pid_t pid)
{
	int jail = -1;
	uid_t uid = (uid_t)-1;
	for (int depth = 0; depth < 32 && pid > 1; depth++) {
		g_autofree struct kinfo_proc *k = kinfo_getproc(pid);
		GHashTableIter it;
		gpointer value;
		if (!k || k->ki_stat == SZOMB || k->ki_uid != k->ki_ruid ||
		    (depth && k->ki_jid != jail))
			return (NULL);
		jail = k->ki_jid;
		g_hash_table_iter_init(&it, sessions);
		while (g_hash_table_iter_next(&it, NULL, &value)) {
			struct native_session *s = value;
			if (s->leader == pid)
				return ((uid == s->uid || (!depth && s->worker_uid == s->uid)) &&
				    live(s) ? s : NULL);
		}
		if (depth && uid != k->ki_uid)
			return (NULL);
		uid = k->ki_uid;
		if (k->ki_reaper == pid)
			break;
		pid = k->ki_reaper;
	}
	return (NULL);
}

static gboolean
peer(const char *sender, pid_t *pid, int *fd, uid_t *uid)
{
	bool pinned;
	if (!bsd3_peer_credentials(bus, sender, pid, uid, &pinned, fd))
		return (FALSE);
	if (!pinned || bsd3_process_fd_still(*fd, *pid))
		return (TRUE);
	if (*fd >= 0)
		close(*fd);
	return (FALSE);
}

static struct native_session *
caller(const char *sender)
{
	pid_t pid;
	int fd;
	uid_t uid;
	if (!peer(sender, &pid, &fd, &uid))
		return (NULL);
	struct native_session *s = member(pid);
	if (fd >= 0) {
		if (!bsd3_process_fd_still(fd, pid))
			s = NULL;
		close(fd);
	}
	return (s && s->uid == uid ? s : NULL);
}

#ifdef BSD3_NATIVE_POWER
/* Only the active local user's operator processes may request power. */
char *
native_power_session(const char *sender, gboolean *locked)
{
	pid_t pid;
	uid_t uid;
	int fd;
	if (!peer(sender, &pid, &fd, &uid))
		return (NULL);
	struct native_session *s = member(pid);
	g_autofree struct kinfo_proc *k = kinfo_getproc(pid);
	struct group *group = getgrnam("operator");
	gboolean grouped = FALSE;
	if (group && k && k->ki_uid == uid && k->ki_ruid == uid) {
		for (int i = 0; i < k->ki_ngroups && i < KI_NGROUPS; i++)
			if (k->ki_groups[i] == group->gr_gid)
				grouped = TRUE;
	}
	if (fd >= 0) {
		if (!bsd3_process_fd_still(fd, pid))
			grouped = FALSE;
		close(fd);
	}
	if (!uid || !grouped || !s || s->greeter || uid != s->uid ||
	    s->vt != seatd_current_vt())
		return (NULL);
	*locked = s->locked && s->controller && caller(s->controller) == s;
	return (g_strdup(s->id));
}

#endif

#ifdef BSD3_NATIVE_TRUSTED
static gboolean
controller_process(struct native_session *s, const char *sender)
{
	pid_t a, b;
	uid_t uid;
	int fd;
	if (!s->controller || !peer(s->controller, &a, &fd, &uid))
		return (FALSE);
	if (fd >= 0)
		close(fd);
	if (uid != s->uid || !peer(sender, &b, &fd, &uid))
		return (FALSE);
	if (fd >= 0)
		close(fd);
	return (uid == s->uid && a == b);
}
#endif

static void
drop_control(void *data)
{
	struct native_session *s = data;
	s->locked = FALSE;
	g_clear_pointer(&s->lock_owner, g_free);
	seatd_stop(s->seat);
	s->seat = NULL;
	g_clear_pointer(&s->controller, g_free);
}

static void
destroy(gpointer data)
{
	struct native_session *s = data;
	drop_control(s);
	if (s->exit_queue >= 0)
		close(s->exit_queue);
	g_free(s->owner);
	g_free(s->id);
	g_free(s);
}

static void
remove_session(GHashTableIter *it, struct native_session *s)
{
	g_autofree char *path = g_strconcat(SESSION, s->id, NULL);
	g_dbus_connection_emit_signal(bus, NULL, BSD3_LAB_ROOT, LOGIN ".Manager",
	    "SessionRemoved", g_variant_new("(so)", s->id, path), NULL);
#ifdef BSD3_NATIVE_POWER
	native_power_forget(NULL, s->id);
#endif
	g_hash_table_iter_remove(it);
}

static gboolean
session_active(struct native_session *s, guint vt)
{
	return (!s->sleeping && vt == s->vt && (!s->seat || seatd_enabled(s->seat)));
}

static void
update_activity(struct native_session *s, guint vt)
{
	gboolean active = session_active(s, vt);
	if (active == s->active)
		return;
	s->active = active;
	g_autofree char *path = g_strconcat(SESSION, s->id, NULL);
	GVariantBuilder changed;
	g_variant_builder_init(&changed, G_VARIANT_TYPE_VARDICT);
	g_variant_builder_add(&changed, "{sv}", "Active", g_variant_new_boolean(s->active));
	g_variant_builder_add(&changed, "{sv}", "State",
	    g_variant_new_string(s->active ? "active" : "online"));
	g_dbus_connection_emit_signal(bus, NULL, path,
	    "org.freedesktop.DBus.Properties", "PropertiesChanged",
	    g_variant_new("(sa{sv}as)", LOGIN ".Session", &changed, NULL), NULL);
}

static gboolean
expire(gpointer data)
{
	GHashTableIter it;
	gpointer value;
	(void)data;
	g_hash_table_iter_init(&it, sessions);
	guint vt = seatd_current_vt();
	while (g_hash_table_iter_next(&it, NULL, &value)) {
		struct native_session *s = value;
		if (!live(s)) {
			remove_session(&it, s);
			continue;
		}
		update_activity(s, vt);
	}
	return (G_SOURCE_CONTINUE);
}

static void
vanished(GDBusConnection *connection, const char *sender, const char *path,
    const char *iface, const char *signal, GVariant *args, gpointer data)
{
	const char *name, *old, *next;
	GHashTableIter it;
	gpointer value;
	(void)connection;
	(void)sender;
	(void)path;
	(void)iface;
	(void)signal;
	(void)data;
	g_variant_get(args, "(&s&s&s)", &name, &old, &next);
	if (*name != ':' || !*old || *next)
		return;
#ifdef BSD3_NATIVE_POWER
	native_power_forget(name, NULL);
#endif
	g_hash_table_iter_init(&it, sessions);
	while (g_hash_table_iter_next(&it, NULL, &value)) {
		struct native_session *s = value;
		if (!strcmp(s->owner, name))
			remove_session(&it, s);
		else if (!g_strcmp0(s->controller, name))
			drop_control(s);
		else if (!g_strcmp0(s->lock_owner, name)) {
			s->locked = FALSE;
			g_clear_pointer(&s->lock_owner, g_free);
		}
	}
}

static void
reject(GDBusMethodInvocation *call, const char *reason)
{
	g_dbus_method_invocation_return_error_literal(call, G_DBUS_ERROR,
	    G_DBUS_ERROR_ACCESS_DENIED, reason);
}

#ifdef BSD3_NATIVE_TRUSTED
static gboolean
display_manager(const char *sender)
{
	pid_t pid;
	uid_t uid;
	int fd;
	if (!peer(sender, &pid, &fd, &uid))
		return (FALSE);
	if (fd >= 0)
		close(fd);
	if (uid != 0)
		return (FALSE);
	g_autoptr(GVariant) owner = g_dbus_connection_call_sync(bus,
	    "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
	    "GetNameOwner", g_variant_new("(s)", "org.gnome.DisplayManager"),
	    G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 1000, NULL, NULL);
	const char *name;
	if (!owner)
		return (FALSE);
	g_variant_get(owner, "(&s)", &name);
	return (!strcmp(sender, name));
}
#endif

static void
registry_call(GDBusConnection *connection, const char *sender,
    const char *path, const char *iface, const char *method, GVariant *args,
    GDBusMethodInvocation *call, gpointer data)
{
	g_autofree struct kinfo_proc *k = NULL;
	g_autofree char *object = NULL;
	struct native_session *s;
	GHashTableIter it;
	gpointer value;
	guint vt;
	pid_t pid;
	int fd;
	(void)connection;
	(void)path;
	(void)iface;
	(void)data;
#ifdef BSD3_NATIVE_TRUSTED
	/* Resolve the original bus subject, never the intermediary's login.
	 * This is discovery only. No control or authorization is delegated. */
	if (!strcmp(method, "SessionForBusName")) {
		const char *name;
		g_variant_get(args, "(&s)", &name);
		s = g_dbus_is_unique_name(name) ? caller(name) : NULL;
		if (!s || s->greeter) {
			reject(call, "Registered user connection required");
			return;
		}
		g_dbus_method_invocation_return_value(call,
		    g_variant_new("(su)", s->id, (guint)s->uid));
		return;
	}
	if (!strcmp(method, "ConfirmActive") || !strcmp(method, "UnlockActive")) {
		const char *id;
		g_variant_get(args, "(&s)", &id);
		s = g_hash_table_lookup(sessions, id);
		if (!display_manager(sender) || !s || !live(s) ||
		    !s->controller || caller(s->controller) != s ||
		    !session_active(s, seatd_current_vt())) {
			reject(call, "Active display and root GDM owner required");
			return;
		}
		if (!strcmp(method, "UnlockActive")) {
			object = g_strconcat(SESSION, s->id, NULL);
			if (s->greeter || !s->locked || !s->lock_owner ||
			    !controller_process(s, s->lock_owner) ||
			    seatd_current_vt() != s->vt ||
			    !g_dbus_connection_emit_signal(bus, s->lock_owner, object,
			    LOGIN ".Session", "Unlock", NULL, NULL)) {
				reject(call, "Locked foreground compositor required");
				return;
			}
			s->locked = FALSE;
			g_clear_pointer(&s->lock_owner, g_free);
		}
		g_dbus_method_invocation_return_value(call, NULL);
		return;
	}
#endif
	if (!strcmp(method, "Snapshot")) {
		GVariantBuilder rows;
		guint query, active = seatd_current_vt();
		g_variant_get(args, "(u)", &query);
		if (query > G_MAXINT32) {
			reject(call, "Invalid process ID");
			return;
		}
		struct native_session *own = member((pid_t)query);
		const char *id = "";
		g_variant_builder_init(&rows, G_VARIANT_TYPE("a(suubtb)"));
		g_hash_table_iter_init(&it, sessions);
		while (g_hash_table_iter_next(&it, NULL, &value)) {
			s = value;
			if (!live(s))
				continue;
			if (s == own)
				id = s->id;
			g_variant_builder_add(&rows, "(suubtb)", s->id, (guint)s->uid,
			    s->vt, session_active(s, active), s->created, s->greeter);
		}
		g_dbus_method_invocation_return_value(call,
		    g_variant_new("(sa(suubtb))", id, &rows));
		return;
	}
	uid_t worker, uid;
	gboolean greeter = FALSE;
#ifdef BSD3_NATIVE_TRUSTED
	g_variant_get(args, "(uub)", &uid, &vt, &greeter);
	const uid_t required = 0;
#else
	g_variant_get(args, "(u)", &vt);
	const uid_t required = getuid();
	uid = required;
#endif
	if (!uid || uid == (uid_t)-1 || vt == 0 || vt > MAX_SESSIONS ||
	    !peer(sender, &pid, &fd, &worker)) {
		reject(call, "Expected local supervisor and valid VT");
		return;
	}
	int queue = worker == required ? watch_worker(pid) : -1;
	k = kinfo_getproc(pid);
	gboolean ok = queue >= 0 && k && k->ki_uid == worker &&
	    k->ki_ruid == worker && k->ki_stat != SZOMB && !k->ki_jid &&
	    reaper(pid) && !member(pid) &&
	    (fd < 0 || bsd3_process_fd_still(fd, pid));
	if (fd >= 0)
		close(fd);
	if (!ok) {
		if (queue >= 0)
			close(queue);
		reject(call, "A distinct process reaper must own each login");
		return;
	}
	g_hash_table_iter_init(&it, sessions);
	while (g_hash_table_iter_next(&it, NULL, &value)) {
		s = value;
		if (s->leader == pid || s->vt == vt || !strcmp(s->owner, sender)) {
			close(queue);
			reject(call, "VT, worker or connection already registered");
			return;
		}
	}
	s = g_new0(struct native_session, 1);
	s->id = g_strdup_printf("Session%" G_GUINT64_FORMAT, ++serial);
	s->created = g_get_monotonic_time();
	s->leader = pid;
	s->exit_queue = queue;
	s->worker_uid = worker;
	s->uid = uid;
	s->greeter = greeter;
	s->active = vt == seatd_current_vt();
	s->jail = k->ki_jid;
	s->vt = vt;
	s->owner = g_strdup(sender);
	g_hash_table_insert(sessions, s->id, s);
	object = g_strconcat(SESSION, s->id, NULL);
	g_dbus_connection_emit_signal(bus, NULL, BSD3_LAB_ROOT, LOGIN ".Manager",
	    "SessionNew", g_variant_new("(so)", s->id, object), NULL);
	g_dbus_method_invocation_return_value(call,
	    g_variant_new("(so)", s->id, object));
}

gboolean
bsd3_native_export(GDBusConnection *connection, GError **error)
{
	static const GDBusInterfaceVTable vtable = { .method_call = registry_call };
	registry = g_dbus_node_info_new_for_xml(
	    "<node><interface name='" BSD3_LAB_IFACE "'>"
#ifdef BSD3_NATIVE_TRUSTED
	    "<method name='SessionForBusName'><arg type='s' direction='in'/>"
	    "<arg type='s' direction='out'/><arg type='u' direction='out'/></method>"
	    "<method name='ConfirmActive'><arg type='s' direction='in'/></method>"
	    "<method name='UnlockActive'><arg type='s' direction='in'/></method>"
	    "<method name='OpenDisplay'><arg type='u' direction='in'/>"
	    "<arg type='u' direction='in'/><arg type='b' direction='in'/>"
#else
	    "<method name='Register'><arg type='u' direction='in'/>"
#endif
	    "<arg type='s' direction='out'/><arg type='o' direction='out'/>"
	    "</method><method name='Snapshot'><arg type='u' direction='in'/>"
	    "<arg type='s' direction='out'/><arg type='a(suubtb)' direction='out'/>"
	    "</method></interface></node>", error);
	if (!registry)
		return (FALSE);
	registration = g_dbus_connection_register_object(connection,
	    BSD3_LAB_ROOT, registry->interfaces[0], &vtable, NULL, NULL, error);
	return (registration != 0);
}

void
bsd3_controls_start(GDBusConnection *connection)
{
	bus = g_object_ref(connection);
	sessions = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, destroy);
	subscription = g_dbus_connection_signal_subscribe(bus,
	    "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged",
	    "/org/freedesktop/DBus", NULL, G_DBUS_SIGNAL_FLAGS_NONE, vanished,
	    NULL, NULL);
	sweep = g_timeout_add(250, expire, NULL);
}

void
bsd3_controls_stop(void)
{
	if (!bus)
		return;
	g_source_remove(sweep);
	g_dbus_connection_signal_unsubscribe(bus, subscription);
	if (registration)
		g_dbus_connection_unregister_object(bus, registration);
	g_clear_pointer(&registry, g_dbus_node_info_unref);
	g_clear_pointer(&sessions, g_hash_table_unref);
	g_clear_object(&bus);
}

/* Internal discovery hooks for the lab daemon only. The installed SDK
 * still uses its original backend. String/vector results belong to caller. */
_Thread_local gint64 bsd3_discovery_deadline;

static struct native_session *
lookup(const char *id)
{
	struct native_session *s = g_hash_table_lookup(sessions, id);
	return (s && live(s) ? s : NULL);
}

#ifdef BSD3_NATIVE_POWER
/* The kernel can switch away and back entirely between VT polls. Make
 * Mutter suspend libinput before userspace freezes. Keep DRM leased. */
gboolean
native_sleep_prepare(const char *id)
{
	struct native_session *s = lookup(id);
	if (!s || !s->seat || !seatd_enabled(s->seat))
		return (FALSE);
	if (!s->sleeping) {
		s->sleeping = TRUE;
		update_activity(s, seatd_current_vt());
		g_printerr("native sleep: requested input release\n");
		return (FALSE);
	}
	return (!seatd_has_input(s->seat));
}

void
native_sleep_end(const char *id)
{
	struct native_session *s = sessions ? lookup(id) : NULL;
	if (s && s->sleeping) {
		s->sleeping = FALSE;
		update_activity(s, seatd_current_vt());
		g_printerr("native sleep: handoff ended, active=%d\n", s->active);
	}
}
#endif

int
sd_pid_get_session(pid_t pid, char **out)
{
	struct native_session *s = member(pid);
	if (!s)
		return (-ENODATA);
	*out = g_strdup(s->id);
	return (0);
}

int
sd_get_sessions(char ***out)
{
	GHashTableIter it;
	gpointer value;
	int count = 0;
	char **list = g_new0(char *, g_hash_table_size(sessions) + 1);
	g_hash_table_iter_init(&it, sessions);
	while (g_hash_table_iter_next(&it, NULL, &value)) {
		struct native_session *s = value;
		if (live(s))
			list[count++] = g_strdup(s->id);
	}
	*out = list;
	return (count);
}

int
sd_session_get_uid(const char *id, uid_t *uid)
{
	struct native_session *s = lookup(id);
	if (!s)
		return (-ENXIO);
	*uid = s->uid;
	return (0);
}

int
sd_session_is_active(const char *id)
{
	struct native_session *s = lookup(id);
	return (!s ? -ENXIO : session_active(s, seatd_current_vt()));
}

static int
field(const char *id, char **out, const char *value)
{
	if (!lookup(id))
		return (-ENXIO);
	*out = g_strdup(value);
	return (0);
}

int
sd_session_get_state(const char *id, char **out)
{
	return (field(id, out, sd_session_is_active(id) == 1 ? "active" : "online"));
}

int
sd_session_get_type(const char *id, char **out)
{
	return (field(id, out, "wayland"));
}

int
sd_session_get_class(const char *id, char **out)
{
	struct native_session *s = lookup(id);
	return (s ? field(id, out, s->greeter ? "greeter" : "user") : -ENXIO);
}

int
sd_session_get_seat(const char *id, char **out)
{
	return (field(id, out, "seat0"));
}

GPtrArray *
bsd3_seats_list(GDBusConnection *connection, GError **error)
{
	static struct bsd3_seat lab = { .name = "seat0", .component = "seat0" };
	GPtrArray *list = g_ptr_array_new();
	(void)connection;
	(void)error;
	g_ptr_array_add(list, &lab);
	return (list);
}

GVariant *
bsd3_session_seat(GDBusConnection *connection, const char *id, GError **error)
{
	(void)connection;
	if (lookup(id))
		return (g_variant_new("(so)", "seat0", SEAT));
	g_set_error_literal(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_OBJECT,
	    "Session no longer exists");
	return (NULL);
}

GVariant *
bsd3_seat_property(GDBusConnection *connection, const char *component,
    const char *name, GError **error)
{
	(void)connection;
	if (strcmp(component, "seat0")) {
		g_set_error_literal(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_OBJECT,
		    "Unknown seat");
		return (NULL);
	}
	if (!strcmp(name, "Id"))
		return (g_variant_new_string("seat0"));
#ifdef BSD3_NATIVE_TRUSTED
	if (!strcmp(name, "CanGraphical") || !strcmp(name, "CanTTY"))
		return (g_variant_new_boolean(seatd_current_vt() != 0));
#endif
	return (g_variant_new_boolean(FALSE));
}

static guint
authorized_vt(void *data)
{
	struct native_session *s = data;
	return (s->controller && caller(s->controller) == s ? s->vt : 0);
}

void
bsd3_control_call(const char *id, const char *method, GVariant *args,
    GDBusMethodInvocation *call)
{
	const char *sender = g_dbus_method_invocation_get_sender(call);
	struct native_session *s = lookup(id);
	if (!s || caller(sender) != s) {
		reject(call, "Caller is outside the login");
		return;
	}
#ifdef BSD3_NATIVE_TRUSTED
	if (!strcmp(method, "SetLockedHint")) {
		if (!controller_process(s, sender)) {
			reject(call, "Only the compositor may report locking");
			return;
		}
		g_variant_get(args, "(b)", &s->locked);
		g_free(s->lock_owner);
		s->lock_owner = s->locked ? g_strdup(sender) : NULL;
		g_dbus_method_invocation_return_value(call, NULL);
		return;
	}
#endif
	if (!strcmp(method, "TakeControl")) {
		gboolean force;
		g_variant_get(args, "(b)", &force);
		if (force || s->sleeping || s->vt != seatd_current_vt()) {
			reject(call, "Active controller required, no forced takeover");
			return;
		}
		if (s->controller && strcmp(sender, s->controller)) {
			g_dbus_method_invocation_return_dbus_error(call,
			    LOGIN ".SessionBusy", "Already controlled");
			return;
		}
		if (!s->controller) {
			GError *error = NULL;
			s->controller = g_strdup(sender);
			s->seat = seatd_start(bus, sender, id, authorized_vt,
			    drop_control, s, &error);
			if (!s->seat) {
				drop_control(s);
				g_dbus_method_invocation_return_gerror(call, error);
				g_error_free(error);
				return;
			}
		}
	} else if (g_strcmp0(sender, s->controller)) {
		reject(call, "Controller connection required");
		return;
	} else if (s->sleeping && !strcmp(method, "TakeDevice")) {
		reject(call, "Session preparing for sleep");
		return;
	} else if (!strcmp(method, "ReleaseControl")) {
		drop_control(s);
	} else {
		if (!seatd_device(s->seat, method, args, call))
			drop_control(s);
		return;
	}
	g_dbus_method_invocation_return_value(call, NULL);
}

void
bsd3_seat_call(const char *component, GVariant *args, GDBusMethodInvocation *call)
{
#ifdef BSD3_NATIVE_TRUSTED
	const char *sender = g_dbus_method_invocation_get_sender(call);
	struct native_session *s = caller(sender);
	guint vt;
	g_variant_get(args, "(u)", &vt);
	if (!strcmp(component, "seat0") && s && vt && vt <= MAX_SESSIONS &&
	    !g_strcmp0(sender, s->controller) && seatd_switch(s->seat, vt)) {
		g_dbus_method_invocation_return_value(call, NULL);
		return;
	}
	reject(call, "Active controller required for VT switch");
#else
	(void)component;
	(void)args;
	g_dbus_method_invocation_return_error_literal(call, G_DBUS_ERROR,
	    G_DBUS_ERROR_NOT_SUPPORTED, "Lab VT is fixed");
#endif
}
