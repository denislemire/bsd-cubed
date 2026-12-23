/* SPDX-License-Identifier: BSD-2-Clause */
/* Unprivileged polkit rule helper. Never consume caller-supplied D-Bus
 * addresses or accept an environment session ID as proof of membership. */
#include <sys/types.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "native-registry.h"

#if !defined(BSD3_NATIVE_TRUSTED) || defined(BSD3_NATIVE_TEST)
#error Active subject checks require the system display registry
#endif

int
main(int argc, char **argv)
{
	guint64 pid;
	if (argc != 3 || !g_ascii_string_to_unsigned(argv[1], 10, 2, G_MAXINT32,
	    &pid, NULL) || !*argv[2])
		return (1);
	alarm(2);
	unsetenv("DBUS_SYSTEM_BUS_ADDRESS");
	struct passwd *pw = getpwnam(argv[2]);
	if (!pw || !bsd3_native_active_user((pid_t)pid, pw->pw_uid))
		return (1);
	puts("active");
	return (0);
}
