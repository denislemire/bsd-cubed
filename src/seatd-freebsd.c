/* SPDX-License-Identifier: BSD-2-Clause */
#if defined(BSD3_NATIVE_LAB) || defined(BSD3_NATIVE_TEST)
#error The private registry lab must never open hardware
#endif
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/capsicum.h>
#include <sys/ioctl.h>
#include <sys/consio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include "hardening.h"
#include "seatd.h"

guint
seatd_current_vt(void)
{
	/* The rc launcher passes only a VT_GETACTIVE capability. Never accept
	 * a raw console handle or retain this capability across another exec. */
	cap_ioctl_t query;
	cap_rights_t actual, allowed;
	int vt = 0;
	cap_rights_init(&allowed, CAP_IOCTL);
	if (getuid() != BSD3_UID || geteuid() != BSD3_UID ||
	    cap_rights_get(3, &actual) || !cap_rights_contains(&allowed, &actual) ||
	    cap_ioctls_get(3, &query, 1) != 1 || query != VT_GETACTIVE ||
	    fcntl(3, F_SETFD, FD_CLOEXEC) < 0) {
		g_printerr("seatd backend: invalid VT query capability\n");
		return (0);
	}
	if (ioctl(3, VT_GETACTIVE, &vt)) {
		g_printerr("seatd backend: VT_GETACTIVE failed: %s\n", g_strerror(errno));
		return (0);
	}
	return (vt > 0 ? (guint)vt : 0);
}

char *
seatd_path(guint maj, guint min)
{
	char name[256];
	if (devname_r(makedev(maj, min), S_IFCHR, name, sizeof(name)) == NULL ||
	    !bsd3_device_name_allowed(name))
		return (NULL);
	return (g_strconcat("/dev/", name, NULL));
}

gboolean
seatd_matches(int fd, guint maj, guint min)
{
	struct stat st;
	return (fstat(fd, &st) == 0 && S_ISCHR(st.st_mode) &&
	    (guint)major(st.st_rdev) == maj && (guint)minor(st.st_rdev) == min);
}
