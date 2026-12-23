/* SPDX-License-Identifier: BSD-2-Clause */
/* Exercise the launcher protocol without linking any power actuator. */
#include <sys/socket.h>
#include <sys/wait.h>
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include "native-power.h"

static unsigned calls;

static bool
simulate(unsigned char action)
{
	assert(action == BSD3_SLEEP);
	return (++calls != 1);
}

static void
exercise(const unsigned char *invalid, size_t len)
{
	int pair[2], status;
	unsigned char buf[2], sleep_cmd = BSD3_SLEEP;
	assert(socketpair(AF_UNIX, SOCK_SEQPACKET, 0, pair) == 0);
	pid_t child = fork();
	assert(child >= 0);
	if (!child) {
		close(pair[0]);
		bsd3_power_serve(pair[1], BSD3_SLEEP, simulate);
		_exit(calls == 3 ? 0 : 1);
	}
	close(pair[1]);
	assert(recv(pair[0], buf, sizeof(buf), 0) == 1 && buf[0] == BSD3_SLEEP);
	for (int i = 0; i < 3; i++) {
		assert(send(pair[0], &sleep_cmd, 1, 0) == 1);
		assert(recv(pair[0], buf, sizeof(buf), 0) == 1 && buf[0] == (i != 0));
	}
	assert(send(pair[0], invalid, len, 0) == (ssize_t)len);
	assert(recv(pair[0], buf, sizeof(buf), 0) == 0);
	close(pair[0]);
	assert(waitpid(child, &status, 0) == child);
	assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

int
main(void)
{
	alarm(5);
	exercise((unsigned char[]){ BSD3_OFF }, 1);
	exercise((unsigned char[]){ BSD3_SLEEP | BSD3_REBOOT }, 1);
	exercise((unsigned char[]){ BSD3_SLEEP, BSD3_SLEEP }, 2);
	puts("PASS power channel recovery, repeated sleep and invalid commands");
	return (0);
}
