/* SPDX-License-Identifier: BSD-2-Clause */
/* Linked instead of both libseat and the kernel adapter. No device opens. */
#include <glib-unix.h>
#include <libseat.h>
#include <unistd.h>
#include "seatd.h"

#if defined(BSD3_NATIVE_LAB) || defined(BSD3_NATIVE_TEST)
#include "hardening.h"

/* Only the two pipe-backed fixtures have identities in the private lab. */
bool
bsd3_cdev_allowed(unsigned int maj, unsigned int min)
{
	return ((maj == 0 || maj == 2) && min == 1);
}
#endif

struct libseat {
	int events[2];
	const struct libseat_seat_listener *listener;
	void *data;
	gboolean resumed, opened, drm;
#ifdef BSD3_NATIVE_TEST
	guint restore;
#endif
};

static guint current = 10;

guint
seatd_current_vt(void)
{
	return (current);
}

char *
seatd_path(guint maj, guint min)
{
	if (maj == 2 && min == 1)
		return (g_strdup("/dev/drm/0"));
	g_assert_cmpuint(maj, ==, 0);
	return (g_strdup_printf("/dev/input/event%u", min));
}

gboolean
seatd_matches(int fd, guint maj, guint min)
{
	return (fd >= 0 && (maj == 0 || maj == 2) && min == 1);
}

struct libseat *
libseat_open_seat(const struct libseat_seat_listener *listener, void *data)
{
	struct libseat *s = g_new0(struct libseat, 1);
	g_assert_cmpstr(g_getenv("LIBSEAT_BACKEND"), ==, "seatd");
	g_assert_null(g_getenv("SEATD_SOCK"));
	s->listener = listener;
	s->data = data;
	g_assert_cmpint(pipe(s->events), ==, 0);
	g_assert_true(g_unix_set_fd_nonblocking(s->events[0], TRUE, NULL));
	listener->enable_seat(s, data);
	return (s);
}

int
libseat_get_fd(struct libseat *s)
{
	return (s->events[0]);
}

const char *
libseat_seat_name(struct libseat *s)
{
	(void)s;
	return ("seat0");
}

int
libseat_open_device(struct libseat *s, const char *path, int *fd)
{
	int ends[2];
	if (g_str_equal(path, "/dev/drm/0")) {
		g_assert_false(s->drm);
		s->drm = TRUE;
		g_assert_cmpint(pipe(ends), ==, 0);
		/* Shared read position distinguishes a duplicate from a reopen. */
		g_assert_cmpint(write(ends[1], "TRR", 3), ==, 3);
		close(ends[1]);
		*fd = ends[0];
		return (43);
	}
	g_assert_true(g_str_has_prefix(path, "/dev/input/event"));
	g_assert_false(s->opened);
	s->opened = TRUE;
	g_assert_cmpint(pipe(ends), ==, 0);
	g_assert_cmpint(write(ends[1], s->resumed ? "R" : "T", 1), ==, 1);
	close(ends[1]);
	*fd = ends[0];
	return (42);
}

int
libseat_close_device(struct libseat *s, int id)
{
	if (id == 43) {
		g_assert_true(s->drm);
		s->drm = FALSE;
		return (0);
	}
	g_assert_true(s->opened);
	g_assert_cmpint(id, ==, 42);
	s->opened = FALSE;
	return (0);
}

#ifdef BSD3_NATIVE_TEST
static gboolean
restore_vt(gpointer data)
{
	struct libseat *s = data;
	s->restore = 0;
	current = 10;
	g_assert_cmpint(write(s->events[1], "E", 1), ==, 1);
	return (G_SOURCE_REMOVE);
}
#endif

int
libseat_switch_session(struct libseat *s, int vt)
{
#ifdef BSD3_NATIVE_TEST
	if (vt == 2)
		current = 2;
#endif
	return (write(s->events[1], vt == 2 ? "D" : "X", 1) == 1 ? 0 : -1);
}

int
libseat_disable_seat(struct libseat *s)
{
	g_assert_false(s->opened);
#ifdef BSD3_NATIVE_TEST
	s->restore = g_timeout_add(800, restore_vt, s);
	return (0);
#else
	return (write(s->events[1], "E", 1) == 1 ? 0 : -1);
#endif
}

int
libseat_dispatch(struct libseat *s, int timeout)
{
	char event;
	g_assert_cmpint(timeout, ==, 0);
	if (read(s->events[0], &event, 1) != 1)
		return (0);
	if (event == 'D')
		s->listener->disable_seat(s, s->data);
	else if (event == 'E') {
		s->resumed = TRUE;
		s->listener->enable_seat(s, s->data);
	} else
		return (-1);
	return (1);
}

int
libseat_close_seat(struct libseat *s)
{
#ifdef BSD3_NATIVE_TEST
	if (s->restore)
		g_source_remove(s->restore);
	current = 10;
#endif
	close(s->events[0]);
	close(s->events[1]);
	g_free(s);
	return (0);
}
