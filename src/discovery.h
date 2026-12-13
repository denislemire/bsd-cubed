/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_DISCOVERY_H
#define BSD3_DISCOVERY_H

#include <gio/gio.h>

/* Only discovery workers set this. Ordinary SDK calls keep their own budget. */
extern _Thread_local gint64 bsd3_discovery_deadline;

static inline int
bsd3_discovery_timeout(void)
{
	gint64 left;

	if (bsd3_discovery_deadline == 0)
		return (3000);
	left = bsd3_discovery_deadline - g_get_monotonic_time();
	return (left <= 0 ? 0 : (int)((left + 999) / 1000));
}

#endif
