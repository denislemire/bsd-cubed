/* SPDX-License-Identifier: BSD-2-Clause */
/* Exercise the launcher protocol without linking any power actuator. */
#include <sys/socket.h>
#include <sys/wait.h>
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include "native-power.h"
#include "native-wake.h"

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

static void
test_wake_wait(int budget)
{
	struct native_wake_wait wait = native_wake_start(0, budget);
	for (int t = 1000; t <= 3000; t += 1000)
		assert(native_wake_remaining(&wait, t) == budget - t);
	/* Reproduce the 104-second lid sleep before devd delivers Resume. */
	assert(native_wake_remaining(&wait, 107000) == budget - 4000);
	assert(native_wake_remaining(&wait, 107050) == budget - 4050);
	assert(native_wake_remaining(&wait, 211050) == 0);

	/* Hours through a gap beyond the signed 32-bit millisecond range.
	 * If devd never replies, runnable time must still exhaust the wait. */
	const int64_t hour = 3600000;
	const int64_t sleeps[] = { 8 * hour, 72 * hour, 30 * 24 * hour };
	for (size_t i = 0; i < sizeof(sleeps) / sizeof(sleeps[0]); i++) {
		wait = native_wake_start(0, budget);
		assert(native_wake_remaining(&wait, sleeps[i]) == budget - 1000);
		for (int t = 50; t <= budget - 1000; t += 50)
			assert(native_wake_remaining(&wait, sleeps[i] + t) == budget - 1000 - t);
	}

	wait = native_wake_start(0, budget);
	for (int t = 1000; t <= budget; t += 1000)
		assert(native_wake_remaining(&wait, t) == budget - t);
}

int
main(void)
{
	alarm(5);
	test_wake_wait(60000);
	test_wake_wait(90000);
	exercise((unsigned char[]){ BSD3_OFF }, 1);
	exercise((unsigned char[]){ BSD3_SLEEP | BSD3_REBOOT }, 1);
	exercise((unsigned char[]){ BSD3_SLEEP, BSD3_SLEEP }, 2);
	puts("PASS power channel recovery, long sleep, wake timeout and invalid commands");
	return (0);
}
