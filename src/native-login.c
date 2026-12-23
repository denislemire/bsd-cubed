/* SPDX-License-Identifier: BSD-2-Clause */
/* Uninstalled native client SDK.
 * Read one bounded registry snapshot per operation, without a second
 * lookup that could accidentally combine records from different owners. */

#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include "bsd3/sd-login.h"
#include "native-registry.h"

struct record {
	const char *id;
	guint uid, vt;
	gboolean active, greeter;
	guint64 created;
};

struct snapshot {
	GVariant *reply;
	struct record rows[32];
	guint count;
	const char *member;
};

static void
clear_snapshot(struct snapshot *snap)
{
	g_clear_pointer(&snap->reply, g_variant_unref);
}
typedef struct snapshot Snapshot;
G_DEFINE_AUTO_CLEANUP_CLEAR_FUNC(Snapshot, clear_snapshot)

static int
read_snapshot(pid_t pid, struct snapshot *snap)
{
	g_autoptr(GDBusConnection) bus = NULL;
	g_autoptr(GVariant) rows = NULL;
	gboolean found = FALSE;
	guint64 seen = 0;
	if (pid < 0 || (BSD3_NATIVE_BUS == G_BUS_TYPE_SESSION &&
	    !g_getenv("DBUS_SESSION_BUS_ADDRESS")))
		return (-EINVAL);
	bus = g_bus_get_sync(BSD3_NATIVE_BUS, NULL, NULL);
	if (!bus)
		return (-ENOTCONN);
	snap->reply = g_dbus_connection_call_sync(bus, BSD3_LAB_NAME,
	    BSD3_LAB_ROOT, BSD3_LAB_IFACE, "Snapshot",
	    g_variant_new("(u)", (guint)(pid ? pid : getpid())),
	    G_VARIANT_TYPE("(sa(suubtb))"), G_DBUS_CALL_FLAGS_NO_AUTO_START,
	    3000, NULL, NULL);
	if (!snap->reply)
		return (-EIO);
	g_variant_get(snap->reply, "(&s@a(suubtb))", &snap->member, &rows);
	if (g_variant_n_children(rows) > G_N_ELEMENTS(snap->rows))
		return (-EOVERFLOW);
	snap->count = (guint)g_variant_n_children(rows);
	for (guint i = 0; i < snap->count; i++) {
		struct record *r = &snap->rows[i];
		g_variant_get_child(rows, i, "(&suubtb)", &r->id, &r->uid,
		    &r->vt, &r->active, &r->created, &r->greeter);
		if (!g_str_has_prefix(r->id, "Session") || !r->id[7] ||
		    strspn(r->id + 7, "0123456789") != strlen(r->id + 7) ||
		    r->vt < 1 || r->vt > 32 || (seen & (1ULL << r->vt)) ||
		    !r->uid || r->uid == (uid_t)-1)
			return (-EPROTO);
#ifdef BSD3_NATIVE_LAB
		if (r->uid != getuid())
			return (-EPROTO);
#endif
		for (guint j = 0; j < i; j++)
			if (!strcmp(r->id, snap->rows[j].id) ||
			    (r->active && snap->rows[j].active))
				return (-EPROTO);
		seen |= 1ULL << r->vt;
		if (!strcmp(r->id, snap->member))
			found = TRUE;
	}
	return (*snap->member && !found ? -EPROTO : 0);
}

int
bsd3_native_greeter_at(unsigned vt)
{
	g_auto(Snapshot) snap = { 0 };
	int rc;

	if (!vt || vt > 32)
		return (-EINVAL);
	rc = read_snapshot(0, &snap);
	if (rc < 0)
		return (rc);
	for (guint i = 0; i < snap.count; i++)
		if (snap.rows[i].vt == vt)
			return (snap.rows[i].greeter ? 1 : -EBUSY);
	return (0);
}

/* Bind the subject to the active user row in one validated snapshot. */
gboolean
bsd3_native_active_user(pid_t pid, uid_t uid)
{
	g_auto(Snapshot) snap = { 0 };
	if (pid <= 1 || !uid || read_snapshot(pid, &snap) < 0)
		return (FALSE);
	for (guint i = 0; i < snap.count; i++) {
		const struct record *r = &snap.rows[i];
		if (!strcmp(r->id, snap.member))
			return (r->uid == uid && r->active && !r->greeter);
	}
	return (FALSE);
}

static int
copy(const char *text, char **out)
{
	if (!out)
		return (-EINVAL);
	char *result = strdup(text);
	if (!result)
		return (-ENOMEM);
	*out = result;
	return (0);
}

int
sd_pid_get_session(pid_t pid, char **out)
{
	g_auto(Snapshot) snap = { 0 };
	int rc = read_snapshot(pid, &snap);
	if (rc < 0)
		return (rc);
	return (*snap.member ? copy(snap.member, out) : -ENODATA);
}

static int
record_for(const char *id, struct record *out)
{
	g_auto(Snapshot) snap = { 0 };
	int rc = read_snapshot(0, &snap);
	if (rc < 0)
		return (rc);
	if (!id)
		id = snap.member;
	for (guint i = 0; i < snap.count; i++) {
		if (!strcmp(snap.rows[i].id, id)) {
			*out = snap.rows[i];
			out->id = NULL; /* String storage belongs to the snapshot. */
			return (0);
		}
	}
	return (*id ? -ENXIO : -ENODATA);
}

static int
list(uid_t uid, int active, char ***out)
{
	g_auto(Snapshot) snap = { 0 };
	int rc = read_snapshot(0, &snap);
	if (rc < 0)
		return (rc);
	char **rows = out ? calloc(snap.count + 1, sizeof(char *)) : NULL;
	if (out && !rows)
		return (-ENOMEM);
	int n = 0;
	for (guint i = 0; i < snap.count; i++) {
		struct record *r = &snap.rows[i];
		if ((uid != (uid_t)-1 && uid != r->uid) || (active > 0 && !r->active))
			continue;
		if (rows && copy(r->id, &rows[n]) < 0) {
			while (n)
				free(rows[--n]);
			free(rows);
			return (-ENOMEM);
		}
		n++;
	}
	if (out)
		*out = rows;
	return (n);
}

int
sd_get_sessions(char ***out)
{
	return (list((uid_t)-1, 0, out));
}

int
sd_uid_get_sessions(uid_t uid, int active, char ***out)
{
	return (uid == (uid_t)-1 ? -EINVAL : list(uid, active, out));
}

static int
select_session(uid_t uid, gboolean active, char **out)
{
	g_auto(Snapshot) snap = { 0 };
	struct record *first = NULL;
	int rc = read_snapshot(0, &snap);
	if (rc < 0)
		return (rc);
	for (guint i = 0; i < snap.count; i++) {
		struct record *r = &snap.rows[i];
		if ((active ? r->active : (r->uid == uid && !r->greeter)) &&
		    (!first || r->created < first->created))
			first = r;
	}
	return (first ? copy(first->id, out) : -ENODATA);
}

int
sd_uid_get_display(uid_t uid, char **out)
{
	return (uid == (uid_t)-1 ? -EINVAL : select_session(uid, FALSE, out));
}

int
bsd3_seat_get_active_session(const char *seat, char **out)
{
	if (!seat || !*seat || !out)
		return (-EINVAL);
	return (strcmp(seat, "seat0") ? -ENXIO : select_session(getuid(), TRUE, out));
}

int
bsd3_seat_can_graphical(const char *seat)
{
	if (!seat || !*seat)
		return (-EINVAL);
	g_auto(Snapshot) snap = { 0 };
	int rc = read_snapshot(0, &snap);
	if (rc < 0)
		return (rc);
	if (strcmp(seat, "seat0"))
		return (-ENXIO);
#ifdef BSD3_NATIVE_TRUSTED
	return (1);
#else
	return (0);
#endif
}

int
sd_session_get_uid(const char *id, uid_t *out)
{
	struct record r;
	int rc = record_for(id, &r);
	if (!out)
		return (-EINVAL);
	if (!rc)
		*out = r.uid;
	return (rc);
}

int
sd_session_get_vt(const char *id, unsigned *out)
{
	struct record r;
	int rc = record_for(id, &r);
	if (!out)
		return (-EINVAL);
	if (!rc)
		*out = r.vt;
	return (rc);
}

int
sd_session_is_active(const char *id)
{
	struct record r;
	int rc = record_for(id, &r);
	return (rc < 0 ? rc : r.active);
}

int
sd_session_is_remote(const char *id)
{
	struct record r;
	return (record_for(id, &r));
}

int
sd_session_get_state(const char *id, char **out)
{
	int rc = sd_session_is_active(id);
	return (rc < 0 ? rc : copy(rc ? "active" : "online", out));
}

int
sd_session_get_tty(const char *id, char **out)
{
	struct record r;
	int rc = record_for(id, &r);
	if (rc < 0)
		return (rc);
	char tty[] = "ttyv0";
	tty[4] = "0123456789abcdefghijklmnopqrstuv"[r.vt - 1];
	return (copy(tty, out));
}

/* Local Wayland logins on seat0. */
static int
label(const char *id, const char *value, char **out)
{
	struct record r;
	int rc = record_for(id, &r);
	return (rc < 0 ? rc : copy(value, out));
}

int
sd_session_get_type(const char *id, char **out)
{
	return (label(id, "wayland", out));
}

int
sd_session_get_class(const char *id, char **out)
{
	struct record r;
	int rc = record_for(id, &r);
	return (rc < 0 ? rc : copy(r.greeter ? "greeter" : "user", out));
}

int
sd_session_get_seat(const char *id, char **out)
{
	return (label(id, "seat0", out));
}

int
sd_session_get_service(const char *id, char **out)
{
#ifdef BSD3_NATIVE_TRUSTED
	struct record r;
	int rc = record_for(id, &r);
	return (rc < 0 ? rc : copy(r.greeter ? "gdm-launch-environment" :
	    "gdm-password", out));
#else
	return (label(id, "bsd3-native-lab", out));
#endif
}
