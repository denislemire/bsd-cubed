/* SPDX-License-Identifier: BSD-2-Clause */
#include <sys/socket.h>
#include <errno.h>
#include "native-power.h"

static int
reply(int fd, unsigned char value)
{
	ssize_t n;
	do {
		n = send(fd, &value, 1, MSG_NOSIGNAL);
	} while (n < 0 && errno == EINTR);
	return (n == 1);
}

/* The launcher owns fd. Only a single advertised action can reach run.
 * A failed suspend is an operation result, not a framing error. */
void
bsd3_power_serve(int fd, unsigned char mask, bool (*run)(unsigned char))
{
	if (!reply(fd, mask))
		return;
	for (;;) {
		unsigned char cmd[2];
		ssize_t n;
		do {
			n = recv(fd, cmd, sizeof(cmd), 0);
		} while (n < 0 && errno == EINTR);
		if (n != 1 || !(mask & cmd[0]) ||
		    (cmd[0] != BSD3_SLEEP && cmd[0] != BSD3_OFF && cmd[0] != BSD3_REBOOT))
			return;
		if (!reply(fd, run(cmd[0])) || cmd[0] != BSD3_SLEEP)
			return;
	}
}
