/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_SUPERVISOR_H
#define BSD3_SUPERVISOR_H

#include <sys/types.h>
#include <sys/wait.h>

#include <errno.h>
#include <time.h>

/* The caller owns the reaper and has signalled its remaining descendants. */
static inline int
bsd3_drain_children(unsigned seconds)
{
	const struct timespec delay = { 0, 10000000 };
	struct timespec deadline, now;
	pid_t pid;

	if (clock_gettime(CLOCK_MONOTONIC, &deadline) != 0)
		return (-1);
	deadline.tv_sec += seconds;
	for (;;) {
		pid = waitpid(-1, NULL, WNOHANG);
		if (pid < 0 && errno != EINTR)
			return (errno == ECHILD ? 0 : -1);
		if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
			return (-1);
		if (now.tv_sec > deadline.tv_sec ||
		    (now.tv_sec == deadline.tv_sec &&
		        now.tv_nsec >= deadline.tv_nsec)) {
			errno = ETIMEDOUT;
			return (-1);
		}
		if (pid == 0)
			(void)nanosleep(&delay, NULL);
	}
}

#endif
