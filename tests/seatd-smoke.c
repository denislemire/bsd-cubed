/* SPDX-License-Identifier: BSD-2-Clause */
/* Connect only to an explicitly supplied private, VT-unbound seatd.
 * Exercise real libseat setup/teardown without touching devices. */
#include <sys/stat.h>
#include <unistd.h>
#include "seatd.h"

guint
seatd_current_vt(void)
{
	return (10);
}

static guint
authorize(void *data)
{
	(void)data;
	return (10);
}

static void
lost(void *data)
{
	(void)data;
	g_error("Unexpected loss of test seat");
}

char *
seatd_path(guint maj, guint min)
{
	(void)maj;
	(void)min;
	g_assert_not_reached();
}

gboolean
seatd_matches(int fd, guint maj, guint min)
{
	(void)fd;
	(void)maj;
	(void)min;
	g_assert_not_reached();
}

int
main(int argc, char **argv)
{
	struct stat st, system_socket;
	if (argc != 2 || !g_path_is_absolute(argv[1]) ||
	    stat(argv[1], &st) || !S_ISSOCK(st.st_mode) || st.st_uid != getuid() ||
	    (stat("/var/run/seatd.sock", &system_socket) == 0 &&
	    st.st_dev == system_socket.st_dev && st.st_ino == system_socket.st_ino))
		return (64);
	if (!g_setenv("SEATD_SOCK", argv[1], TRUE) ||
	    !g_setenv("LIBSEAT_BACKEND", "seatd", TRUE))
		return (1);
	for (int i = 0; i < 10; i++) {
		GError *error = NULL;
		struct seatd_session *s = seatd_start(NULL, ":1.1", "Session6",
		    authorize, lost, NULL, &error);
		g_assert_no_error(error);
		g_assert_nonnull(s);
		seatd_stop(s);
	}
	g_print("PASS: 10 private libseat/seatd open and close cycles\n");
	return (0);
}
