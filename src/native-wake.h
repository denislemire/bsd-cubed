/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_NATIVE_WAKE_H
#define BSD3_NATIVE_WAKE_H

#include <stdint.h>

/* Monotonic milliseconds. Sample at least once per second while runnable.
 * On HP S0, userspace can resume after both poll and the watchdog expire.
 * Exclude the excess of just the longest scheduling gap, charging at least
 * one second for it. Repeated delays cannot keep resetting the budget.
 * Only used after sleep dispatch. A gap never constitutes a wake event. */
struct native_wake_wait {
	int64_t last, remaining, longest;
};

static inline struct native_wake_wait
native_wake_start(int64_t now, int budget)
{
	return ((struct native_wake_wait){ now, budget, 1000 });
}

static inline int
native_wake_remaining(struct native_wake_wait *wait, int64_t now)
{
	int64_t gap = now - wait->last;
	wait->last = now;
	if (gap > wait->longest) {
		wait->remaining -= wait->longest;
		wait->longest = gap;
	} else
		wait->remaining -= gap;
	return (wait->remaining > 0 ? (int)wait->remaining : 0);
}
#endif
