/* SPDX-License-Identifier: BSD-2-Clause */
/* Experimental single-seat controller. Only the main context touches libseat. */
#include <glib-unix.h>
#include <libseat.h>
#include <string.h>
#include <unistd.h>
#include "seatd.h"
#include "hardening.h"

struct lease {
	guint maj, min;
	int id;
	gboolean paused;
	/* One owned reference to the original DRM file description. */
	GUnixFDList *drm;
};

static void
clear_lease(gpointer data)
{
	struct lease *l = data;
	g_clear_object(&l->drm);
}

struct seatd_session {
	struct libseat *handle;
	GDBusConnection *bus;
	char *sender, *path;
	guint (*authorize)(void *);
	void (*lost)(void *);
	void *owner;
	guint vt, watch, drain;
	gboolean enabled, disable, invalid;
	GArray *leases;
};

/* libseat can queue events during a synchronous request. Defer all device
 * calls and destruction until dispatch has unwound. */
static void
enable(struct libseat *seat, void *data)
{
	struct seatd_session *s = data;
	(void)seat;
	if (s->enabled || s->disable)
		s->invalid = TRUE;
	g_printerr("seatd trial: enable, %u leases\n", s->leases->len);
	s->enabled = TRUE;
}

static void
disable(struct libseat *seat, void *data)
{
	struct seatd_session *s = data;
	(void)seat;
	if (!s->enabled || s->disable)
		s->invalid = TRUE;
	g_printerr("seatd trial: disable, %u leases\n", s->leases->len);
	s->enabled = FALSE;
	s->disable = TRUE;
}

static const struct libseat_seat_listener listener = { enable, disable };

gboolean
seatd_enabled(struct seatd_session *s)
{
	return (s->enabled && !s->invalid && !s->disable);
}

gboolean
seatd_has_input(struct seatd_session *s)
{
	for (guint i = 0; i < s->leases->len; i++)
		if (!g_array_index(s->leases, struct lease, i).drm)
			return (TRUE);
	return (FALSE);
}

static gboolean
seatd_active(struct seatd_session *s)
{
	return (seatd_enabled(s) &&
	    s->authorize(s->owner) == s->vt && seatd_current_vt() == s->vt);
}

static gboolean process(void *);

static gboolean
drain(void *data)
{
	struct seatd_session *s = data;
	s->drain = 0;
	process(s);
	return (G_SOURCE_REMOVE);
}

static void
schedule(struct seatd_session *s)
{
	if (!s->drain)
		s->drain = g_idle_add_full(G_PRIORITY_DEFAULT, drain, s, NULL);
}

/* libseat owns the lease ID. The fd list takes ownership of the local fd. */
static GUnixFDList *
acquire(struct seatd_session *s, struct lease *l)
{
	g_autofree char *path = seatd_path(l->maj, l->min);
	int fd = -1;
	gboolean drm;
	if (!path || !seatd_active(s))
		return (NULL);
	drm = g_str_has_prefix(path, "/dev/drm/") ||
	    g_str_has_prefix(path, "/dev/dri/");
	if (l->drm) {
		/* seatd restores master on its original open. GDBus passes a
		 * duplicate of that same file description in ResumeDevice. */
		const gint *fds = g_unix_fd_list_peek_fds(l->drm, NULL);
		if (!drm || !seatd_matches(fds[0], l->maj, l->min))
			return (NULL);
		g_printerr("seatd trial: resuming retained DRM %u:%u on VT %u\n",
		    l->maj, l->min, s->vt);
		return (g_object_ref(l->drm));
	}
	if (l->paused && drm)
		return (NULL);
	l->id = libseat_open_device(s->handle, path, &fd);
	schedule(s);
	if (l->id < 0 || fd < 0 || !seatd_matches(fd, l->maj, l->min) ||
	    !seatd_active(s)) {
		g_printerr("seatd trial: device %u:%u rejected after open (id %d)\n",
		    l->maj, l->min, l->id);
		if (fd >= 0)
			close(fd);
		return (NULL);
	}
	g_printerr("seatd trial: acquired %u:%u on VT %u\n", l->maj, l->min, s->vt);
	GUnixFDList *list = g_unix_fd_list_new_from_array(&fd, 1);
	if (drm)
		l->drm = g_object_ref(list);
	return (list);
}

static gboolean
notify(struct seatd_session *s, struct lease *l, GUnixFDList *fds)
{
	g_autoptr(GDBusMessage) msg = g_dbus_message_new_signal(s->path,
	    "org.freedesktop.login1.Session", fds ? "ResumeDevice" : "PauseDevice");
	g_dbus_message_set_destination(msg, s->sender);
	if (fds)
		g_dbus_message_set_unix_fd_list(msg, fds);
	g_dbus_message_set_body(msg, fds ?
	    g_variant_new("(uuh)", l->maj, l->min, 0) :
	    g_variant_new("(uus)", l->maj, l->min, "force"));
	return (g_dbus_connection_send_message(s->bus, msg,
	    G_DBUS_SEND_MESSAGE_FLAGS_NONE, NULL, NULL));
}

static gboolean
process(void *data)
{
	struct seatd_session *s = data;
	if (libseat_dispatch(s->handle, 0) < 0 || s->invalid)
		goto fail;
	for (guint i = 0; i < s->leases->len; i++) {
		struct lease *l = &g_array_index(s->leases, struct lease, i);
		if (s->disable) {
			if (l->paused || l->id < 0)
				goto fail;
			/* Only revoked input devices need a new open on resume. */
			if (!l->drm) {
				if (libseat_close_device(s->handle, l->id) < 0)
					goto fail;
				l->id = -1;
			}
			l->paused = TRUE;
			if (!notify(s, l, NULL))
				goto fail;
		} else if (s->enabled && l->paused) {
			g_autoptr(GUnixFDList) fds = acquire(s, l);
			if (!fds || !notify(s, l, fds))
				goto fail;
			l->paused = FALSE;
		}
	}
	if (s->disable) {
		s->disable = FALSE;
		if (libseat_disable_seat(s->handle) < 0)
			goto fail;
		schedule(s);
	}
	return (G_SOURCE_CONTINUE);
fail:
	g_printerr("seatd trial: event or lease transition failed\n");
	s->lost(s->owner);
	return (G_SOURCE_REMOVE);
}

static gboolean
ready(gint fd, GIOCondition cond, gpointer data)
{
	struct seatd_session *s = data;
	(void)fd;
	if (cond & (G_IO_ERR | G_IO_HUP | G_IO_NVAL)) {
		s->lost(s->owner);
		return (G_SOURCE_REMOVE);
	}
	return (process(s));
}

struct seatd_session *
seatd_start(GDBusConnection *bus, const char *sender, const char *id,
    guint (*authorize)(void *), void (*lost)(void *), void *owner, GError **error)
{
	struct seatd_session *s = g_new0(struct seatd_session, 1);
	int fd;
	guint current;
	s->authorize = authorize;
	s->lost = lost;
	s->owner = owner;
	s->bus = bus;
	s->sender = g_strdup(sender);
	s->path = g_strconcat("/org/freedesktop/login1/session/", id, NULL);
	s->leases = g_array_new(FALSE, FALSE, sizeof(struct lease));
	g_array_set_clear_func(s->leases, clear_lease);
	s->vt = authorize(owner);
	current = seatd_current_vt();
	g_printerr("seatd trial: requested VT %u, kernel VT %u\n",
	    s->vt, current);
	if (!s->vt || s->vt != current)
		goto fail;
	s->handle = libseat_open_seat(&listener, s);
	if (!s->handle || g_strcmp0(libseat_seat_name(s->handle), "seat0") ||
	    (fd = libseat_get_fd(s->handle)) < 0 ||
	    libseat_dispatch(s->handle, 0) < 0 || !seatd_active(s))
		goto fail;
	s->watch = g_unix_fd_add(fd, G_IO_IN | G_IO_ERR | G_IO_HUP | G_IO_NVAL,
	    ready, s);
	return (s);
fail:
	g_printerr("seatd trial: controller binding failed\n");
	seatd_stop(s);
	g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
	    "Cannot bind seatd to the active local session VT");
	return (NULL);
}

void
seatd_stop(struct seatd_session *s)
{
	if (!s)
		return;
	if (s->watch)
		g_source_remove(s->watch);
	if (s->drain)
		g_source_remove(s->drain);
	if (s->handle)
		libseat_close_seat(s->handle);
	g_array_unref(s->leases);
	g_free(s->sender);
	g_free(s->path);
	g_free(s);
}

gboolean
seatd_switch(struct seatd_session *s, guint vt)
{
	if (!vt || vt > G_MAXINT || !seatd_active(s))
		return (FALSE);
	schedule(s);
	return (libseat_switch_session(s->handle, (int)vt) == 0);
}

gboolean
seatd_device(struct seatd_session *s, const char *method, GVariant *args,
    GDBusMethodInvocation *call)
{
	struct lease l = { .id = -1 };
	guint i;
	g_variant_get(args, "(uu)", &l.maj, &l.min);
	for (i = 0; i < s->leases->len; i++) {
		struct lease *item = &g_array_index(s->leases, struct lease, i);
		if (item->maj == l.maj && item->min == l.min) {
			l.id = item->id;
			break;
		}
	}
	if (!strcmp(method, "TakeDevice") && i == s->leases->len) {
		g_autoptr(GUnixFDList) fds = NULL;
		if (i >= 256 || !s->enabled || !bsd3_cdev_allowed(l.maj, l.min)) {
			g_dbus_method_invocation_return_error_literal(call, G_DBUS_ERROR,
			    G_DBUS_ERROR_ACCESS_DENIED, "Device unavailable");
			return (TRUE);
		}
		fds = acquire(s, &l);
		if (!fds)
			goto fail;
		g_array_append_val(s->leases, l);
		g_dbus_method_invocation_return_value_with_unix_fd_list(call,
		    g_variant_new("(hb)", 0, FALSE), fds);
	} else if (!strcmp(method, "ReleaseDevice") && i < s->leases->len) {
		if (l.id >= 0 && libseat_close_device(s->handle, l.id) < 0)
			goto fail;
		schedule(s);
		g_array_remove_index_fast(s->leases, i);
		g_dbus_method_invocation_return_value(call, NULL);
	} else
		g_dbus_method_invocation_return_error_literal(call, G_DBUS_ERROR,
		    G_DBUS_ERROR_INVALID_ARGS, "No matching device transition");
	return (TRUE);
fail:
	g_dbus_method_invocation_return_error_literal(call, G_DBUS_ERROR,
	    G_DBUS_ERROR_FAILED, "Lost seatd device authority");
	return (FALSE);
}
