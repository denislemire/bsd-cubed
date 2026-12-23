/* SPDX-License-Identifier: BSD-2-Clause */
/* All state belongs to the bsddd main context. Calls retain their original
 * unique sender across PolicyKit and the preparation interval. */
#include <sys/socket.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>
#include <glib-unix.h>
#include <gio/gunixfdlist.h>
#include "native-power.h"
#include "native-wake.h"
#include "native-registry.h"

#if !defined(BSD3_NATIVE_TRUSTED) || defined(BSD3_NATIVE_LAB)
#error Power requires trusted display enrollment
#endif

#define MANAGER "org.freedesktop.login1.Manager"
#define IDLE 8
#define SHUTDOWN (BSD3_OFF | BSD3_REBOOT)
#define PK "org.freedesktop.PolicyKit1"
#define PK_IFACE PK ".Authority"

struct lease {
	char *owner, *session;
	int fd;
	unsigned mask;
	gboolean delay;
};

struct request {
	GDBusMethodInvocation *call;
	char *session;
	const char *sender;
	guint8 action;
	gboolean query, automatic;
};

static GDBusConnection *bus;
static GPtrArray *leases;
static struct request *pending;
static gint64 deadline;
static struct native_wake_wait wake_wait;
static guint outstanding, timer;
static guint8 available;
static gboolean dispatched;
static int channel = -1;

static void
free_lease(gpointer data)
{
	struct lease *l = data;
	close(l->fd);
	g_free(l->owner);
	g_free(l->session);
	g_free(l);
}

void
native_power_forget(const char *owner, const char *session)
{
	if (!leases)
		return;
	for (guint i = leases->len; i > 0; i--) {
		struct lease *l = leases->pdata[i - 1];
		if (!g_strcmp0(owner, l->owner) || !g_strcmp0(session, l->session))
			g_ptr_array_remove_index_fast(leases, i - 1);
	}
}

/* The client holds the write end. Data cannot release a block. */
static gboolean
held(guint mask, gboolean delay)
{
	gboolean found = FALSE;
	for (guint i = leases->len; i > 0; i--) {
		struct lease *l = leases->pdata[i - 1];
		struct pollfd p = { .fd = l->fd, .events = 0 };
		if (poll(&p, 1, 0) > 0 && (p.revents & POLLHUP)) {
			g_ptr_array_remove_index_fast(leases, i - 1);
			continue;
		}
		if ((l->mask & mask) && l->delay == delay)
			found = TRUE;
	}
	return (found);
}

static void
fail(GDBusMethodInvocation *call, GDBusError code, const char *reason)
{
	g_dbus_method_invocation_return_error_literal(call, G_DBUS_ERROR, code, reason);
}

static void
inhibit(struct request *r)
{
	const char *what, *who, *why, *mode;
	int pair[2];
	g_variant_get(g_dbus_method_invocation_get_parameters(r->call),
	    "(&s&s&s&s)", &what, &who, &why, &mode);
	gboolean delay = !strcmp(mode, "delay");
	if ((!delay && strcmp(mode, "block")) || strlen(what) > 64 ||
	    !*who || !*why || strlen(who) > 256 || strlen(why) > 512) {
		fail(r->call, G_DBUS_ERROR_INVALID_ARGS, "Invalid inhibitor");
		return;
	}
	g_auto(GStrv) parts = g_strsplit(what, ":", -1);
	unsigned mask = 0;
	for (char **p = parts; *p; p++) {
		unsigned bit = !strcmp(*p, "sleep") ? BSD3_SLEEP :
		    !strcmp(*p, "shutdown") ? SHUTDOWN :
		    !strcmp(*p, "idle") && !delay ? IDLE : 0;
		if (!bit || (mask & bit)) {
			fail(r->call, G_DBUS_ERROR_NOT_SUPPORTED, "Unsupported inhibitor");
			return;
		}
		mask |= bit;
	}
	if (!mask || (pending && ((mask & pending->action) ||
	    (pending->automatic && (mask & IDLE)))) || leases->len >= 64 ||
	    pipe2(pair, O_CLOEXEC | O_NONBLOCK)) {
		fail(r->call, G_DBUS_ERROR_FAILED, "Inhibitor unavailable");
		return;
	}
	struct lease *l = g_new0(struct lease, 1);
	l->owner = g_strdup(r->sender);
	l->session = g_strdup(r->session);
	l->fd = pair[0];
	l->mask = mask;
	l->delay = delay;
	g_ptr_array_add(leases, l);
	g_autoptr(GUnixFDList) list = g_unix_fd_list_new_from_array(&pair[1], 1);
	g_dbus_method_invocation_return_value_with_unix_fd_list(r->call,
	    g_variant_new("(h)", 0), list);
}

static gboolean
notify(gboolean preparing)
{
	return (g_dbus_connection_emit_signal(bus, NULL, BSD3_LAB_ROOT, MANAGER,
	    pending->action == BSD3_SLEEP ? "PrepareForSleep" : "PrepareForShutdown",
	    g_variant_new("(b)", preparing), NULL));
}

static void
discard(struct request *r)
{
	g_free(r->session);
	g_free(r);
}

static void
finish(gboolean ok)
{
	if (pending->action == BSD3_SLEEP)
		native_sleep_end(pending->session);
	if (!ok || pending->action == BSD3_SLEEP)
		notify(FALSE);
	if (ok)
		g_dbus_method_invocation_return_value(pending->call, NULL);
	else
		fail(pending->call, G_DBUS_ERROR_FAILED, "Power transition cancelled");
	discard(pending);
	pending = NULL;
	dispatched = FALSE;
}

static void
disconnect_helper(void)
{
	if (channel >= 0)
		close(channel);
	channel = -1;
	available = 0;
	if (pending)
		finish(FALSE);
}

static gboolean
tick(gpointer unused)
{
	(void)unused;
	gboolean delayed = held(pending ? pending->action : 0, TRUE);
	if (channel < 0)
		return (G_SOURCE_CONTINUE);
	struct pollfd p = { .fd = channel, .events = POLLIN };
	if (poll(&p, 1, 0) > 0) {
		guint8 result[2];
		ssize_t n = recv(channel, result, sizeof(result), MSG_DONTWAIT);
		if (n < 0 && errno == EINTR)
			return (G_SOURCE_CONTINUE);
		if (!dispatched || n != 1 || result[0] > 1 ||
		    (!result[0] && pending->action != BSD3_SLEEP)) {
			g_printerr("native power: invalid reply or helper disconnected\n");
			disconnect_helper();
		} else {
			if (!result[0])
				g_printerr("native sleep: unconfirmed, retaining power channel\n");
			finish(result[0] == 1);
		}
		return (G_SOURCE_CONTINUE);
	}
	if (!pending)
		return (G_SOURCE_CONTINUE);
	gint64 now = g_get_monotonic_time();
	gboolean expired = dispatched && pending->action == BSD3_SLEEP ?
	    native_wake_remaining(&wake_wait, now / 1000) == 0 : now >= deadline;
	if (expired) {
		if (dispatched)
			disconnect_helper();
		else
			finish(FALSE);
		return (G_SOURCE_CONTINUE);
	}
	if (dispatched || delayed)
		return (G_SOURCE_CONTINUE);
	gboolean locked = FALSE;
	g_autofree char *id = native_power_session(pending->sender, &locked);
	if (g_strcmp0(id, pending->session) || held(pending->action, FALSE) ||
	    (pending->automatic && held(IDLE, FALSE))) {
		finish(FALSE);
		return (G_SOURCE_CONTINUE);
	}
	if (pending->action == BSD3_SLEEP) {
		if (!locked || !native_sleep_prepare(id))
			return (G_SOURCE_CONTINUE);
		g_printerr("native sleep: input released, dispatching suspend\n");
	}
	ssize_t sent = send(channel, &pending->action, 1, MSG_DONTWAIT | MSG_NOSIGNAL);
	if (sent < 0 && errno == EINTR)
		return (G_SOURCE_CONTINUE);
	if (sent != 1)
		disconnect_helper();
	else {
		dispatched = TRUE;
		now = g_get_monotonic_time();
		if (pending->action == BSD3_SLEEP)
			wake_wait = native_wake_start(now / 1000, 90000);
		else
			deadline = now + 90 * G_USEC_PER_SEC;
	}
	return (G_SOURCE_CONTINUE);
}

static void
authorized(GObject *source, GAsyncResult *result, gpointer data)
{
	struct request *r = data;
	g_autoptr(GVariant) answer = g_dbus_connection_call_finish(
	    G_DBUS_CONNECTION(source), result, NULL);
	gboolean allow = FALSE, challenge = TRUE, locked = FALSE;
	outstanding--;
	if (answer)
		g_variant_get(answer, "((bba{ss}))", &allow, &challenge, NULL);
	g_autofree char *id = bus && allow && !challenge ?
	    native_power_session(r->sender, &locked) : NULL;
	gboolean valid = id && !strcmp(id, r->session) && available &&
	    (!r->action || (available & r->action));
	if (r->query)
		g_dbus_method_invocation_return_value(r->call,
		    g_variant_new("(s)", valid ? "yes" : "no"));
	else if (!valid)
		fail(r->call, G_DBUS_ERROR_ACCESS_DENIED, "Power authorization denied");
	else if (!r->action)
		inhibit(r);
	else if (pending || held(r->action, FALSE) || (r->automatic && held(IDLE, FALSE)))
		fail(r->call, G_DBUS_ERROR_FAILED, "Power transition busy or inhibited");
	else {
		pending = r;
		deadline = g_get_monotonic_time() + 5 * G_USEC_PER_SEC;
		if (!notify(TRUE))
			finish(FALSE);
		return;
	}
	discard(r);
}

void
native_power_call(GDBusMethodInvocation *call)
{
	const char *sender = g_dbus_method_invocation_get_sender(call);
	const char *method = g_dbus_method_invocation_get_method_name(call);
	gboolean query = g_str_has_prefix(method, "Can"), locked = FALSE;
	if (query)
		method += 3;
	guint8 action = !strcmp(method, "Suspend") ? BSD3_SLEEP :
	    !strcmp(method, "Reboot") ? BSD3_REBOOT :
	    !strcmp(method, "PowerOff") ? BSD3_OFF : 0;
	if (!available || (action ? !(available & action) : strcmp(method, "Inhibit"))) {
		if (query)
			g_dbus_method_invocation_return_value(call, g_variant_new("(s)", "na"));
		else
			fail(call, G_DBUS_ERROR_NOT_SUPPORTED, "Unsupported power operation");
		return;
	}
	char *id = outstanding < 32 ? native_power_session(sender, &locked) : NULL;
	if (!id) {
		if (query)
			g_dbus_method_invocation_return_value(call, g_variant_new("(s)", "no"));
		else
			fail(call, G_DBUS_ERROR_ACCESS_DENIED, "Active local operator required");
		return;
	}
	struct request *r = g_new0(struct request, 1);
	r->sender = sender;
	r->session = id;
	r->call = call;
	r->action = action;
	r->query = query;
	if (!query && action == BSD3_SLEEP) {
		gboolean interactive;
		g_variant_get(g_dbus_method_invocation_get_parameters(call),
		    "(b)", &interactive);
		r->automatic = !interactive;
	}
	GVariantBuilder subject, details;
	g_variant_builder_init(&subject, G_VARIANT_TYPE_VARDICT);
	g_variant_builder_add(&subject, "{sv}", "name", g_variant_new_string(sender));
	g_variant_builder_init(&details, G_VARIANT_TYPE("a{ss}"));
	outstanding++;
	g_dbus_connection_call(bus, PK, "/org/freedesktop/PolicyKit1/Authority",
	    PK_IFACE, "CheckAuthorization",
	    g_variant_new("((sa{sv})sa{ss}us)", "system-bus-name", &subject,
	    action ? "org.bsd3.native.power" : "org.bsd3.native.inhibit",
	    &details, 0U, ""), G_VARIANT_TYPE("((bba{ss}))"),
	    G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, authorized, r);
}

gboolean
native_power_start(GDBusConnection *connection)
{
	uid_t uid;
	gid_t gid;
	struct pollfd p = { .fd = BSD3_POWER_FD, .events = POLLIN };
	if (getpeereid(p.fd, &uid, &gid) || uid != 0 ||
	    fcntl(p.fd, F_SETFD, FD_CLOEXEC) || poll(&p, 1, 1500) != 1 ||
	    recv(p.fd, &available, 1, MSG_DONTWAIT) != 1 || !available ||
	    (available & ~(SHUTDOWN | BSD3_SLEEP)))
		return (FALSE);
	channel = p.fd;
	bus = connection;
	leases = g_ptr_array_new_with_free_func(free_lease);
	timer = g_timeout_add(50, tick, NULL);
	return (TRUE);
}

void
native_power_stop(void)
{
	if (timer)
		g_source_remove(timer);
	disconnect_helper();
	g_clear_pointer(&leases, g_ptr_array_unref);
	bus = NULL;
}
