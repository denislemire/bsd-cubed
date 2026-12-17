/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_SEAT_NAME_H
#define BSD3_SEAT_NAME_H

#include <string.h>
#include <glib.h>

static inline gboolean
bsd3_valid_seat_name(const char *name)
{
	const unsigned char *p;

	if (*name == '\0' || strlen(name) > 255)
		return (FALSE);
	for (p = (const unsigned char *)name; *p != '\0'; p++) {
		if (!g_ascii_isalnum(*p) && *p != '_' && *p != '-')
			return (FALSE);
	}
	return (TRUE);
}

#endif
