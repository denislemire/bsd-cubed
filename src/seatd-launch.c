/* SPDX-License-Identifier: BSD-2-Clause */
/* Run by rc as root, never setuid. No client-controlled commands. */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/capsicum.h>
#include <sys/ioctl.h>
#include <sys/consio.h>
#include <err.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <ttyent.h>
#include <unistd.h>

/* A getty or login may revoke the inherited console vnode.
 * A reserved terminal still reports the global
 * active VT and consumes one VT_OPENQRY slot for the daemon lifetime. */
static int
open_reserved_vt(const char *name, int number)
{
	char path[sizeof("/dev/ttyv0")];
	struct stat st;
	struct vt_mode mode;
	int index, active, fd;

	if (!setttyent())
		errx(1, "Cannot check /etc/ttys");
	if (getttynam(name) != NULL)
		errx(1, "%s is configured in /etc/ttys", name);
	endttyent();
	snprintf(path, sizeof(path), "/dev/%s", name);
	fd = open(path, O_RDONLY | O_NOCTTY | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0)
		err(1, "Opening reserved VT");
	if (fstat(fd, &st) || !S_ISCHR(st.st_mode) || st.st_uid != 0 ||
	    ioctl(fd, VT_GETINDEX, &index) || index != number ||
	    ioctl(fd, VT_GETMODE, &mode) || mode.mode != VT_AUTO ||
	    ioctl(fd, VT_GETACTIVE, &active) || active <= 0 || active == index)
		errx(1, "Reserved terminal is not an inactive root-owned automatic VT");
	return (fd);
}

int
main(int argc, char **argv)
{
	const cap_ioctl_t query = VT_GETACTIVE;
	cap_rights_t rights;
	struct passwd *pw;
	gid_t group;
	int fd, vt;
	static const char digits[] = "0123456789abcdefghijklmnopqrstuv";
	const char *name, *digit;

	if (argc < 4 || strcmp(argv[1], "--reserve-vt") ||
	    strlen(argv[2]) != 5 || strncmp(argv[2], "ttyv", 4) ||
	    !(digit = strchr(digits, argv[2][4])))
		return (64);
	name = argv[2];
	argc -= 2;
	argv += 2;
	int check = argc == 2 && strcmp(argv[1], "--check-vt") == 0;

	if (!check && !(argc == 4 && !strcmp(argv[1], "--foreground") &&
	    !strcmp(argv[2], "--power-group")))
		return (64);
	if (getuid() != 0 || geteuid() != 0)
		errx(1, "Requires root startup, never setuid");
	pw = getpwnam("_bsddd");
	if (!pw || !pw->pw_uid || !pw->pw_gid ||
	    pw->pw_uid != BSD3_UID || pw->pw_gid != BSD3_GID)
		errx(1, "Unexpected _bsddd account");
	group = pw->pw_gid;
	closefrom(3);
	fd = open_reserved_vt(name, (int)(digit - digits) + 1);
	if (fd != 3)
		err(1, "Opening console as fd 3");
	cap_rights_init(&rights, CAP_IOCTL);
	if (cap_ioctls_limit(fd, &query, 1) || cap_rights_limit(fd, &rights))
		err(1, "Limiting console to VT_GETACTIVE");
	if (setgroups(1, &group) || setgid(group) || setuid(BSD3_UID) ||
	    getuid() != BSD3_UID || geteuid() != BSD3_UID || getgid() != group ||
	    getegid() != group || getgroups(0, NULL) != 1)
		errx(1, "Could not drop privileges");
	if (ioctl(fd, VT_GETACTIVE, &vt) || vt <= 0)
		err(1, "Reading active VT after dropping privileges");
	if (check) {
		execl(BSD3_SEATD_DAEMON, BSD3_SEATD_DAEMON, "--check-vt",
		    (char *)NULL);
		err(1, "Checking inherited VT capability");
	}
	execl(BSD3_SEATD_DAEMON, BSD3_SEATD_DAEMON, argv[1], argv[2], argv[3],
	    (char *)NULL);
	err(1, "Starting seatd backend");
}
