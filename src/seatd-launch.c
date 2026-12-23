/* SPDX-License-Identifier: BSD-2-Clause */
/* Lab only. Run by rc as root, never setuid. No client-controlled commands. */
#include <sys/types.h>
#include <sys/capsicum.h>
#include <sys/ioctl.h>
#include <sys/consio.h>
#include <err.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int
main(int argc, char **argv)
{
	const cap_ioctl_t query = VT_GETACTIVE;
	cap_rights_t rights;
	struct passwd *pw;
	gid_t group;
	int fd, vt;
	int check = argc == 2 && strcmp(argv[1], "--check-vt") == 0;

	if (!check && !(argc == 4 && !strcmp(argv[1], "--foreground") &&
	    !strcmp(argv[2], "--power-group")))
		return (64);
	if (getuid() != 0 || geteuid() != 0)
		errx(1, "Requires root startup, never setuid");
	pw = getpwnam("_bsddd");
	if (!pw || pw->pw_uid != 829 || pw->pw_gid != 829)
		errx(1, "Unexpected _bsddd account");
	group = pw->pw_gid;
	closefrom(3);
	fd = open("/dev/console", O_RDONLY | O_NOCTTY);
	if (fd != 3)
		err(1, "Opening console as fd 3");
	cap_rights_init(&rights, CAP_IOCTL);
	if (cap_ioctls_limit(fd, &query, 1) || cap_rights_limit(fd, &rights))
		err(1, "Limiting console to VT_GETACTIVE");
	if (setgroups(1, &group) || setgid(group) || setuid(829) ||
	    getuid() != 829 || geteuid() != 829 || getgid() != group ||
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
	err(1, "Starting trial daemon");
}
