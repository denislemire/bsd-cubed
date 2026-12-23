/* SPDX-License-Identifier: BSD-2-Clause */
/* Only the local GDM worker may return from its departing user VT. */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/consio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include "bsd3/vt.h"
#include "native-display.h"
#include "native-registry.h"

int
bsd3_return_to_greeter(unsigned initial, unsigned departing)
{
	static const char terminals[] = "0123456789abcdefghijklmnopqrstuv";
	struct vt_mode mode;
	struct stat st;
	char path[32];
	int active, fd, index, registered, rc = -1;

	if (getuid() || geteuid() || g_getenv("DBUS_SYSTEM_BUS_ADDRESS"))
		return (-EPERM);
	if (!initial || initial >= sizeof(terminals) || !departing ||
	    departing >= sizeof(terminals) || initial == departing)
		return (-EINVAL);
	snprintf(path, sizeof(path), "/dev/ttyv%c", terminals[initial - 1]);
	fd = open(path, O_RDWR | O_NOCTTY | O_CLOEXEC | O_NOFOLLOW);
	if (fd < 0)
		return (-errno);
	if (fstat(fd, &st) || ioctl(fd, VT_GETINDEX, &index) ||
	    ioctl(fd, VT_GETMODE, &mode)) {
		rc = -errno;
		goto out;
	}
	if (!S_ISCHR(st.st_mode) || index != (int)initial) {
		rc = -ENOTTY;
		goto out;
	}
	/* An existing seatd greeter retains VT_PROCESS. Never reset its
	 * mode or treat an arbitrary process-controlled VT as a greeter. */
	registered = bsd3_native_greeter_at(initial);
	if (registered < 0) {
		rc = registered;
		goto out;
	}
	if (mode.mode != VT_AUTO && !(mode.mode == VT_PROCESS && registered)) {
		rc = -EBUSY;
		goto out;
	}
	/* Check after the registry round trip. Leave a console switch alone. */
	if (ioctl(fd, VT_GETACTIVE, &active))
		rc = -errno;
	else if (active != (int)departing)
		rc = 0;
	else
		rc = bsd3_vt_activate(fd, index) ? -errno : 0;
out:
	close(fd);
	return (rc);
}
